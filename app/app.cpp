/**
 * 应用层：路由注册与具体业务处理
 * 与框架（connection / server / router）分离；通用处理在 helper 层
 * 复制/移动/重命名在独立工作线程执行，避免阻塞网络线程导致整机卡死。
 */
#define CONFIG_DIR  "3ds/FileBrowser"
#define CONFIG_FILE "3ds/FileBrowser/config.json"

#include "app.hpp"
#include "helper.hpp"
#include "connection.hpp"
#include "request.hpp"
#include "response.hpp"
#include "router.hpp"
#include "server.hpp"
#include "utils.hpp"
#include "log.hpp"
#include "cJSON.h"
#include <3ds.h>

#include <cstring>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include <algorithm>
#include <string>

/* 文件操作工作队列：复制/移动/重命名在 worker 线程执行，不阻塞网络线程 */
enum FileOpType { FILE_OP_COPY = 1, FILE_OP_MOVE, FILE_OP_RENAME };
struct FileOpJob {
    HttpConnection* c;
    int op;
    char from_path[helper::PATH_MAX];
    char to_path[helper::PATH_MAX];
};
#define FILE_OP_QUEUE_SIZE 8
static FileOpJob s_file_op_queue[FILE_OP_QUEUE_SIZE];
static int s_file_op_head = 0;
static int s_file_op_tail = 0;
static int s_file_op_count = 0;
static LightLock s_file_op_lock;
static CondVar s_file_op_cond;
static Thread s_file_op_thread = nullptr;
static volatile bool s_file_op_running = true;

static void file_op_worker(void* arg) {
    (void)arg;
    while (s_file_op_running) {
        FileOpJob job;
        bool have_job = false;
        LightLock_Lock(&s_file_op_lock);
        while (s_file_op_count == 0 && s_file_op_running) {
            CondVar_Wait(&s_file_op_cond, &s_file_op_lock);
        }
        if (!s_file_op_running) {
            LightLock_Unlock(&s_file_op_lock);
            break;
        }
        if (s_file_op_count > 0) {
            job = s_file_op_queue[s_file_op_head];
            s_file_op_head = (s_file_op_head + 1) % FILE_OP_QUEUE_SIZE;
            s_file_op_count--;
            have_job = true;
        }
        LightLock_Unlock(&s_file_op_lock);
        if (!have_job) continue;

        HttpConnection* c = job.c;
        const char* op_name = (job.op == FILE_OP_COPY) ? "copy" : (job.op == FILE_OP_MOVE ? "move" : "rename");
        LOG_APP_ALWAYS("file_op worker start: op=%s from=%s to=%s", op_name, job.from_path, job.to_path);
        int ret = -2;
        if (job.op == FILE_OP_COPY) {
            ret = helper::copy_path(job.from_path, job.to_path);
        } else {
            ret = helper::rename_path(job.from_path, job.to_path);
        }
        LOG_APP_ALWAYS("file_op worker done: op=%s ret=%d", op_name, ret);

        /* 挂起恢复时 teardown 会 connection_close(c)，fd=-1、resp_buf 已释放；若仍写入会 use-after-free */
        if (c->fd < 0 || c->state != CONN_STATE_WAITING_WORKER || !c->resp_buf)
            continue;

        cJSON* root = nullptr;
        int status = 200;
        if (ret == 0) {
            root = cJSON_CreateObject();
            if (root) cJSON_AddBoolToObject(root, "ok", 1);
        } else if (ret == -1) {
            status = 403;
            root = cJSON_CreateString(job.op == FILE_OP_COPY ? "Forbidden" : "Forbidden or not found");
        } else {
            status = 500;
            root = cJSON_CreateString(
                job.op == FILE_OP_COPY ? "Copy failed" :
                (job.op == FILE_OP_MOVE ? "Move failed" : "Rename failed"));
        }
        if (root) {
            size_t len = helper::build_json_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE, status, root);
            cJSON_Delete(root);
            c->resp_len = len;
        } else {
            cJSON* err = cJSON_CreateString("internal");
            c->resp_len = helper::build_json_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE, 500, err);
            cJSON_Delete(err);
        }
        c->resp_header_len = 0;
        c->resp_sent = 0;
        c->state = CONN_STATE_SENDING;
    }
}

/** 将复制/移动/重命名入队，成功时已设置 c->state = CONN_STATE_WAITING_WORKER。队列满返回 false。 */
static bool enqueue_file_op(HttpConnection* c, int op, const char* from, const char* to) {
    LightLock_Lock(&s_file_op_lock);
    if (s_file_op_count >= FILE_OP_QUEUE_SIZE) {
        LightLock_Unlock(&s_file_op_lock);
        return false;
    }
    FileOpJob* j = &s_file_op_queue[s_file_op_tail];
    s_file_op_tail = (s_file_op_tail + 1) % FILE_OP_QUEUE_SIZE;
    s_file_op_count++;
    j->c = c;
    j->op = op;
    (void)snprintf(j->from_path, sizeof(j->from_path), "%.*s", (int)(sizeof(j->from_path) - 1), from);
    (void)snprintf(j->to_path, sizeof(j->to_path), "%.*s", (int)(sizeof(j->to_path) - 1), to);
    CondVar_WakeUp(&s_file_op_cond, 1);
    LightLock_Unlock(&s_file_op_lock);
    c->state = CONN_STATE_WAITING_WORKER;
    const char* op_name = (op == FILE_OP_COPY) ? "copy" : (op == FILE_OP_MOVE ? "move" : "rename");
    LOG_APP_ALWAYS("file_op enqueue: op=%s from=%s to=%s", op_name, from, to);
    return true;
}

/* 3DS 网络 IO 串行：同一时刻只允许一个上传或下载，其他请求返回 503 */
static volatile bool s_transfer_in_progress = false;
static void transfer_done_clear(void*) {
    s_transfer_in_progress = false;
}

#define LARGE_BODY_MAX (64 * 1024 * 1024)
#define LARGE_BODY_DEFAULT (64 * 1024)

/** FILE 全缓冲：对齐 ftpd(3DS) FILE_BUFFERSIZE=256KB */
#define FILE_STREAM_BUF_SIZE (256 * 1024)

typedef struct { FILE* fp; char* buf; size_t file_pos; } file_stream_ctx_t;  /* file_pos: 上次读后位置，用于顺序读时跳过 fseek */

static file_stream_ctx_t* open_file_stream(const char* path) {
    FILE* fp = fopen(path, "rb");
    if (!fp) return nullptr;
    char* buf = (char*)malloc(FILE_STREAM_BUF_SIZE);
    if (!buf) { fclose(fp); return nullptr; }
    if (setvbuf(fp, buf, _IOFBF, FILE_STREAM_BUF_SIZE) != 0) {
        free(buf);
        fclose(fp);
        return nullptr;
    }
    file_stream_ctx_t* ctx = (file_stream_ctx_t*)malloc(sizeof(file_stream_ctx_t));
    if (!ctx) {
        free(buf);
        fclose(fp);
        return nullptr;
    }
    ctx->fp = fp;
    ctx->buf = buf;
    ctx->file_pos = (size_t)-1;  /* 首次 stream_cb 会 fseek(0) */
    return ctx;
}

/* 流式文件发送回调，在多个 handler 中复用（静态资源 / 下载） */
static void stream_cb_file(HttpConnection* c, size_t body_offset, char* buf, size_t buf_size, size_t* out_len);

static size_t parse_size_param(const char* path, size_t path_len) {
    if (!path || path_len < 8) return LARGE_BODY_DEFAULT;
    const char* q = (const char*)memchr(path, '?', path_len);
    if (!q || q - path + 5 >= (long)path_len) return LARGE_BODY_DEFAULT;
    const char* p = q + 1;
    if (memcmp(p, "size=", 5) != 0) return LARGE_BODY_DEFAULT;
    p += 5;
    size_t n = 0;
    while (p - path < (long)path_len && *p >= '0' && *p <= '9') {
        n = n * 10 + (*p - '0');
        p++;
    }
    if (n == 0) return LARGE_BODY_DEFAULT;
    if (n > 64) n = 64;
    size_t bytes = n * 1024 * 1024;
    return bytes > LARGE_BODY_MAX ? LARGE_BODY_MAX : bytes;
}

/** GET /：直接返回 index.html 内容，URL 保持为 /，不出现 assets/index.html */
static void handler_hello(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    (void)params;
    const char* rel = "romfs:/assets/index.html";
    char full[helper::PATH_MAX];
    if (helper::resolve_full_path(rel, full, sizeof(full)) != 0) {
        helper::send_json_status(c, 400, cJSON_CreateString("Invalid path"));
        return;
    }
    struct stat st;
    if (stat(full, &st) != 0 || S_ISDIR(st.st_mode)) {
        helper::send_json_status(c, 404, cJSON_CreateString("Not found"));
        return;
    }
    file_stream_ctx_t* fctx = open_file_stream(full);
    if (!fctx) {
        helper::send_json_status(c, 500, cJSON_CreateString("Open failed"));
        return;
    }
    size_t body_len = (size_t)st.st_size;
    const char* ct = mime_type(full);
    size_t header_reserved = 256;
    size_t header_len = build_response_header(c->resp_buf, header_reserved, 200, ct, body_len);
    if (header_len == 0) {
        fclose(fctx->fp);
        free(fctx->buf);
        free(fctx);
        return;
    }
    c->resp_header_len = header_len;
    c->resp_len = header_len + body_len;
    c->stream_body_cb = stream_cb_file;
    c->user_ctx = fctx;
}

static void stream_cb_large(HttpConnection* c, size_t body_offset, char* buf, size_t buf_size, size_t* out_len) {
    size_t body_total = c->resp_len - c->resp_header_len;
    size_t remain = body_total - body_offset;
    if (remain > buf_size) remain = buf_size;
    *out_len = remain;
    for (size_t i = 0; i < remain; i++)
        buf[i] = (char)('A' + ((body_offset + i) % 26));
}

static void handler_large(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    size_t body_len = parse_size_param(req->path, req->path_len);
    size_t header_reserved = 256;
    size_t max_buffered = CONN_RESP_BUF_SIZE - header_reserved;

    size_t header_len = build_response_header(c->resp_buf, header_reserved,
        200, "application/octet-stream", body_len);
    if (header_len == 0) return;
    c->resp_header_len = header_len;
    c->resp_len = header_len + body_len;
    if (body_len <= max_buffered) {
        for (size_t i = 0; i < body_len; i++)
            c->resp_buf[header_len + i] = (char)('A' + (i % 26));
        c->resp_header_len = 0;
    } else {
        c->stream_body_cb = stream_cb_large;
    }
}

static void handler_api_status(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    (void)params;
    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddStringToObject(root, "status", "ok");
    helper::send_json(c, root);
}

/** GET /api/storage：SD 卡总空间与剩余空间（字节） */
static void handler_api_storage(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    (void)params;
    uint64_t total = 0, free_bytes = 0;
    int ret = helper::get_sdmc_storage(&total, &free_bytes);
    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    if (ret != 0) {
        cJSON_AddBoolToObject(root, "ok", 0);
        cJSON_AddStringToObject(root, "error", "get storage failed");
        helper::send_json(c, root);
        return;
    }
    cJSON_AddBoolToObject(root, "ok", 1);
    cJSON_AddNumberToObject(root, "total", (double)total);
    cJSON_AddNumberToObject(root, "free", (double)free_bytes);
    helper::send_json(c, root);
}

/** GET /api/romfs：列出 romfs 根目录内容（测试用） */
static void handler_api_romfs_root(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    (void)params;
    cJSON* root = cJSON_CreateArray();
    if (!root) return;
    int ret = helper::list_directory("romfs:/", root);
    if (ret == -1) {
        cJSON_Delete(root);
        helper::send_json_status(c, 404, cJSON_CreateString("RomFS not found"));
        return;
    }
    if (ret == -2) {
        cJSON_Delete(root);
        helper::send_json_status(c, 500, cJSON_CreateString("RomFS list error"));
        return;
    }
    helper::send_json(c, root);
}

/** GET /assets/:name：从 romfs:/assets/ 读取静态资源 */
static void handler_static_asset(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    if (!params) {
        helper::send_json_status(c, 404, cJSON_CreateString("Not found"));
        return;
    }
    char name_buf[helper::PATH_MAX];
    helper::param_str(params, "name", name_buf, sizeof(name_buf));
    if (name_buf[0] == '\0') {
        helper::send_json_status(c, 404, cJSON_CreateString("Not found"));
        return;
    }
    /* 简单防御：不允许路径分隔符，避免跳目录 */
    for (char* p = name_buf; *p; ++p) {
        if (*p == '/' || *p == '\\') {
            helper::send_json_status(c, 400, cJSON_CreateString("Invalid asset name"));
            return;
        }
    }

    char rel[helper::PATH_MAX];
    /* 前缀 "romfs:/assets/" 占 15 字节，剩余留给 name 且含 \0 */
    snprintf(rel, sizeof(rel), "romfs:/assets/%.*s", (int)(sizeof(rel) - 16), name_buf);

    char full[helper::PATH_MAX];
    if (helper::resolve_full_path(rel, full, sizeof(full)) != 0) {
        helper::send_json_status(c, 400, cJSON_CreateString("Invalid path"));
        return;
    }

    struct stat st;
    if (stat(full, &st) != 0 || S_ISDIR(st.st_mode)) {
        helper::send_json_status(c, 404, cJSON_CreateString("Asset not found"));
        return;
    }

    file_stream_ctx_t* fctx = open_file_stream(full);
    if (!fctx) {
        helper::send_json_status(c, 500, cJSON_CreateString("Open failed"));
        return;
    }

    size_t body_len = (size_t)st.st_size;
    const char* ct = mime_type(full);
    size_t header_reserved = 256;
    size_t header_len = build_response_header(c->resp_buf, header_reserved, 200, ct, body_len);
    if (header_len == 0) {
        fclose(fctx->fp);
        free(fctx->buf);
        free(fctx);
        return;
    }
    c->resp_header_len = header_len;
    c->resp_len = header_len + body_len;
    c->stream_body_cb = stream_cb_file;
    c->user_ctx = fctx;
}

/** GET /favicon.ico：从 romfs:/assets/favicon.ico 读取（浏览器常直接请求根路径） */
static void handler_favicon(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    (void)params;
    const char* rel = "romfs:/assets/favicon.ico";
    char full[helper::PATH_MAX];
    if (helper::resolve_full_path(rel, full, sizeof(full)) != 0) {
        helper::send_json_status(c, 404, cJSON_CreateString("Not found"));
        return;
    }
    struct stat st;
    if (stat(full, &st) != 0 || S_ISDIR(st.st_mode)) {
        helper::send_json_status(c, 404, cJSON_CreateString("Not found"));
        return;
    }
    file_stream_ctx_t* fctx = open_file_stream(full);
    if (!fctx) {
        helper::send_json_status(c, 500, cJSON_CreateString("Open failed"));
        return;
    }
    size_t body_len = (size_t)st.st_size;
    const char* ct = mime_type(full);
    size_t header_reserved = 256;
    size_t header_len = build_response_header(c->resp_buf, header_reserved, 200, ct, body_len);
    if (header_len == 0) {
        fclose(fctx->fp);
        free(fctx->buf);
        free(fctx);
        return;
    }
    c->resp_header_len = header_len;
    c->resp_len = header_len + body_len;
    c->stream_body_cb = stream_cb_file;
    c->user_ctx = fctx;
}

/** 从 query 中取字符串参数，解码写入 out，返回 0 成功，-1 未找到 */
static int get_query_param(const Request* req, const char* key, size_t key_len, char* out, size_t out_size) {
    QueryParam qp[8];
    int nq = parse_query(req->query, req->query_len, qp, 8);
    for (int i = 0; i < nq; i++) {
        if (qp[i].key_len == key_len && memcmp(qp[i].key, key, key_len) == 0) {
            size_t dec_len = url_decode(qp[i].value, qp[i].value_len, out, out_size);
            out[dec_len < out_size ? dec_len : out_size - 1] = '\0';
            return 0;
        }
    }
    out[0] = '\0';
    return -1;
}

struct FileEntry {
    std::string name;
    int dir;
    double size;
    double mtime;
    cJSON* raw;  /* 原 cJSON 对象，排序后用于重建数组 */
};

/** GET /api/files：目录列表；query path 可选，sort=name|size|mtime，order=asc|desc，q= 搜索过滤 */
static void handler_api_files_list(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    char path_buf[helper::PATH_MAX];
    path_buf[0] = '\0';
    get_query_param(req, "path", 4, path_buf, sizeof(path_buf));

    char sort_buf[16], order_buf[8], q_buf[helper::PATH_MAX];
    int has_sort = (get_query_param(req, "sort", 4, sort_buf, sizeof(sort_buf)) == 0 && sort_buf[0] != '\0');
    int has_order = (get_query_param(req, "order", 5, order_buf, sizeof(order_buf)) == 0 && order_buf[0] != '\0');
    int has_q = (get_query_param(req, "q", 1, q_buf, sizeof(q_buf)) == 0 && q_buf[0] != '\0');

    cJSON* root = cJSON_CreateArray();
    if (!root) return;
    int ret = helper::list_directory(path_buf, root);
    if (ret == -1) {
        cJSON_Delete(root);
        helper::send_json_status(c, 404, cJSON_CreateString("Directory not found"));
        return;
    }
    if (ret == -2) {
        cJSON_Delete(root);
        helper::send_json_status(c, 500, cJSON_CreateString("List error"));
        return;
    }

    int desc = (has_order && (order_buf[0] == 'd' || order_buf[0] == 'D')) ? 1 : 0;
    int sort_by = 0; /* 0=name, 1=size, 2=mtime */
    if (has_sort) {
        if (sort_buf[0] == 's' || sort_buf[0] == 'S') sort_by = 1;
        else if (sort_buf[0] == 'm' || sort_buf[0] == 'M') sort_by = 2;
    }

    std::vector<FileEntry> entries;
    int n = cJSON_GetArraySize(root);
    for (int i = 0; i < n; i++) {
        cJSON* item = cJSON_GetArrayItem(root, i);
        if (!item || !cJSON_IsObject(item)) continue;
        cJSON* jname = cJSON_GetObjectItem(item, "name");
        const char* name = jname && cJSON_IsString(jname) ? jname->valuestring : "";
        if (has_q && name && strstr(name, q_buf) == nullptr) continue;

        FileEntry e;
        e.name = name ? name : "";
        e.dir = cJSON_IsTrue(cJSON_GetObjectItem(item, "dir")) ? 1 : 0;
        cJSON* jsize = cJSON_GetObjectItem(item, "size");
        e.size = (jsize && cJSON_IsNumber(jsize)) ? jsize->valuedouble : 0.0;
        cJSON* jmtime = cJSON_GetObjectItem(item, "mtime");
        e.mtime = (jmtime && cJSON_IsNumber(jmtime)) ? jmtime->valuedouble : 0.0;
        e.raw = item;
        entries.push_back(e);
    }

    if (has_sort || (has_order && !has_sort)) {
        std::sort(entries.begin(), entries.end(), [sort_by, desc](const FileEntry& a, const FileEntry& b) {
            if (a.dir != b.dir) return a.dir > b.dir;
            int cmp = 0;
            if (sort_by == 0) cmp = a.name.compare(b.name);
            else if (sort_by == 1) cmp = (a.size < b.size) ? -1 : ((a.size > b.size) ? 1 : 0);
            else cmp = (a.mtime < b.mtime) ? -1 : ((a.mtime > b.mtime) ? 1 : 0);
            return desc ? (cmp > 0) : (cmp < 0);
        });
    } else {
        std::sort(entries.begin(), entries.end(), [](const FileEntry& a, const FileEntry& b) {
            if (a.dir != b.dir) return a.dir > b.dir;
            return a.name.compare(b.name) < 0;
        });
    }

    cJSON* out = cJSON_CreateArray();
    if (!out) { cJSON_Delete(root); return; }
    for (size_t i = 0; i < entries.size(); i++) {
        cJSON_AddItemToArray(out, cJSON_Duplicate(entries[i].raw, 1));
    }
    cJSON_Delete(root);
    helper::send_json(c, out);
}

/** GET /api/files/info：文件/目录元信息，query path 必填 */
static void handler_api_files_info(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    char path_buf[helper::PATH_MAX];
    path_buf[0] = '\0';
    QueryParam qp[4];
    int nq = parse_query(req->query, req->query_len, qp, 4);
    for (int i = 0; i < nq; i++) {
        if (qp[i].key_len == 4 && memcmp(qp[i].key, "path", 4) == 0) {
            size_t dec_len = url_decode(qp[i].value, qp[i].value_len, path_buf, sizeof(path_buf));
            path_buf[dec_len < sizeof(path_buf) ? dec_len : sizeof(path_buf) - 1] = '\0';
            break;
        }
    }
    if (path_buf[0] == '\0') {
        helper::send_json_status(c, 400, cJSON_CreateString("Missing path"));
        return;
    }
    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    int ret = helper::file_info(path_buf, root);
    if (ret == -1) {
        cJSON_Delete(root);
        helper::send_json_status(c, 404, cJSON_CreateString("Not found"));
        return;
    }
    if (ret == -2) {
        cJSON_Delete(root);
        helper::send_json_status(c, 500, cJSON_CreateString("Error"));
        return;
    }
    helper::send_json(c, root);
}

/** 流式下载回调：按 body_offset 从 FILE* 读取；顺序读时跳过 fseek 以提升吞吐 */
static void stream_cb_file(HttpConnection* c, size_t body_offset, char* buf, size_t buf_size, size_t* out_len) {
    file_stream_ctx_t* ctx = (file_stream_ctx_t*)c->user_ctx;
    if (!ctx || !ctx->fp) { *out_len = 0; return; }
    if (ctx->file_pos != body_offset && fseek(ctx->fp, (long)body_offset, SEEK_SET) != 0) { *out_len = 0; return; }
    size_t n = fread(buf, 1, buf_size, ctx->fp);
    ctx->file_pos = body_offset + n;
    *out_len = n;
    if (n == 0) {
        fclose(ctx->fp);
        free(ctx->buf);
        free(ctx);
        c->user_ctx = nullptr;
    }
}

/** POST /api/upload：multipart 上传；同一时刻仅允许一个传输，占用时其他请求 503 */
static void handler_api_upload(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    if (s_transfer_in_progress) {
        helper::send_json_status(c, 503, cJSON_CreateString("请等待当前传输完成"));
        return;
    }
    char path_buf[helper::PATH_MAX];
    path_buf[0] = '\0';
    c->upload_id[0] = '\0';
    int overwrite = 0;
    QueryParam qp[8];
    int nq = parse_query(req->query, req->query_len, qp, 8);
    for (int i = 0; i < nq; i++) {
        if (qp[i].key_len == 4 && memcmp(qp[i].key, "path", 4) == 0) {
            size_t dec_len = url_decode(qp[i].value, qp[i].value_len, path_buf, sizeof(path_buf));
            path_buf[dec_len < sizeof(path_buf) ? dec_len : sizeof(path_buf) - 1] = '\0';
        } else if (qp[i].key_len == 9 && memcmp(qp[i].key, "upload_id", 9) == 0) {
            size_t dec_len = url_decode(qp[i].value, qp[i].value_len, c->upload_id, sizeof(c->upload_id) - 1);
            c->upload_id[dec_len < sizeof(c->upload_id) - 1 ? dec_len : sizeof(c->upload_id) - 1] = '\0';
        } else if (qp[i].key_len == 9 && memcmp(qp[i].key, "overwrite", 9) == 0) {
            if ((qp[i].value_len == 1 && (qp[i].value[0] == '1' || qp[i].value[0] == 'y' || qp[i].value[0] == 'Y')) ||
                (qp[i].value_len == 4 && memcmp(qp[i].value, "true", 4) == 0))
                overwrite = 1;
        }
    }
    char full_base[helper::PATH_MAX];
    if (helper::resolve_full_path(path_buf, full_base, sizeof(full_base)) != 0) {
        helper::send_json_status(c, 400, cJSON_CreateString("Invalid path"));
        return;
    }
    s_transfer_in_progress = true;
    c->transfer_done_cb = transfer_done_clear;
    c->transfer_done_ctx = nullptr;
    helper::upload_to_directory(c, req, full_base, overwrite);
    if (c->state != CONN_STATE_READING_MULTIPART) {
        s_transfer_in_progress = false;
        c->transfer_done_cb = nullptr;
        c->transfer_done_ctx = nullptr;
    }
}

/** GET /api/files/download：流式下载，query path 必填；框架层负责 Content-Length/Content-Type 与流式发送 */
static void handler_api_files_download(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    (void)params;
    char path_buf[helper::PATH_MAX];
    path_buf[0] = '\0';
    QueryParam qp[4];
    int nq = parse_query(req->query, req->query_len, qp, 4);
    for (int i = 0; i < nq; i++) {
        if (qp[i].key_len == 4 && memcmp(qp[i].key, "path", 4) == 0) {
            size_t dec_len = url_decode(qp[i].value, qp[i].value_len, path_buf, sizeof(path_buf));
            path_buf[dec_len < sizeof(path_buf) ? dec_len : sizeof(path_buf) - 1] = '\0';
            break;
        }
    }
    if (path_buf[0] == '\0') {
        helper::send_json_status(c, 400, cJSON_CreateString("Missing path"));
        return;
    }
    char full[helper::PATH_MAX];
    if (helper::resolve_full_path(path_buf, full, sizeof(full)) != 0) {
        helper::send_json_status(c, 400, cJSON_CreateString("Invalid path"));
        return;
    }
    struct stat st;
    if (stat(full, &st) != 0) {
        helper::send_json_status(c, 404, cJSON_CreateString("Not found"));
        return;
    }
    if (S_ISDIR(st.st_mode)) {
        helper::send_json_status(c, 400, cJSON_CreateString("Cannot download directory"));
        return;
    }
    if (s_transfer_in_progress) {
        helper::send_json_status(c, 503, cJSON_CreateString("请等待当前传输完成"));
        return;
    }
    file_stream_ctx_t* fctx = open_file_stream(full);
    if (!fctx) {
        helper::send_json_status(c, 500, cJSON_CreateString("Open failed"));
        return;
    }
    s_transfer_in_progress = true;
    c->transfer_done_cb = transfer_done_clear;
    c->transfer_done_ctx = nullptr;
    size_t body_len = (size_t)st.st_size;
    const char* ct = mime_type(full);
    /* 取路径最后一段作为下载文件名，并转义 " 和 \ 以符合 Content-Disposition */
    const char* base = strrchr(full, '/');
    base = base ? base + 1 : full;
    char disp_buf[320];
    char escaped[256];
    size_t ei = 0;
    for (const char* p = base; *p && ei < sizeof(escaped) - 2; p++) {
        if (*p == '\\' || *p == '"') escaped[ei++] = '\\';
        escaped[ei++] = *p;
    }
    escaped[ei] = '\0';
    int dn = snprintf(disp_buf, sizeof(disp_buf), "Content-Disposition: attachment; filename=\"%s\"\r\n", escaped);
    const char* extra = (dn > 0 && (size_t)dn < sizeof(disp_buf)) ? disp_buf : nullptr;
    size_t header_reserved = 512;
    size_t header_len = build_response_header_extra(c->resp_buf, header_reserved, 200, ct, body_len, extra);
    if (header_len == 0) {
        s_transfer_in_progress = false;
        c->transfer_done_cb = nullptr;
        c->transfer_done_ctx = nullptr;
        fclose(fctx->fp);
        free(fctx->buf);
        free(fctx);
        return;
    }
    c->resp_header_len = header_len;
    c->resp_len = header_len + body_len;
    c->stream_body_cb = stream_cb_file;
    c->user_ctx = fctx;
}

/** GET /api/transfer/status：查询当前是否有上传/下载占用，用于前端先查询再下载、排队提示 */
static void handler_api_transfer_status(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    (void)params;
    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddBoolToObject(root, "busy", s_transfer_in_progress);
    helper::send_json(c, root);
}

/** GET /api/upload/progress：返回 multipart 上传进度；query upload_id= 可选，多路上传时指定要查的那路 */
static void handler_api_upload_progress(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    (void)params;
    char upload_id_buf[48];
    upload_id_buf[0] = '\0';
    QueryParam qp[4];
    int nq = parse_query(req->query, req->query_len, qp, 4);
    for (int i = 0; i < nq; i++) {
        if (qp[i].key_len == 9 && memcmp(qp[i].key, "upload_id", 9) == 0) {
            size_t dec_len = url_decode(qp[i].value, qp[i].value_len, upload_id_buf, sizeof(upload_id_buf) - 1);
            upload_id_buf[dec_len < sizeof(upload_id_buf) - 1 ? dec_len : sizeof(upload_id_buf) - 1] = '\0';
            break;
        }
    }
    const char* id_for_query = upload_id_buf[0] != '\0' ? upload_id_buf : nullptr;
    size_t received = 0, total = 0;
    bool active = HttpServer::get_upload_progress(id_for_query, &received, &total);
    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddBoolToObject(root, "active", active && total > 0);
    cJSON_AddNumberToObject(root, "received", (double)received);
    cJSON_AddNumberToObject(root, "total", (double)total);
    helper::send_json(c, root);
}

/** 从 POST body 解析 JSON，body 最大 2KB；返回 root 需调用方 cJSON_Delete */
static cJSON* parse_body_json(const Request* req) {
    if (!req->body || req->body_len == 0) return nullptr;
    size_t max_copy = req->body_len < 2047 ? req->body_len : 2047;
    char buf[2048];
    memcpy(buf, req->body, max_copy);
    buf[max_copy] = '\0';
    return cJSON_Parse(buf);
}

/** 启动时确保配置目录与默认 config.json 存在（sdmc:/3ds/FileBrowser/config.json） */
static void init_config(void) {
    if (helper::ensure_directory(CONFIG_DIR) != 0) return;
    char full[helper::PATH_MAX];
    if (helper::resolve_full_path(CONFIG_FILE, full, sizeof(full)) != 0) return;
    struct stat st;
    if (stat(full, &st) == 0) return;  /* 已存在 */
    static const char default_config[] = "{\"language\":\"english\",\"quickAccess\":[]}";
    FILE* f = fopen(full, "wb");
    if (!f) return;
    size_t n = strlen(default_config);
    if (fwrite(default_config, 1, n, f) != n) { fclose(f); return; }
    fclose(f);
}

/** GET /api/config：返回 { language, quickAccess: [{ name, path }, ...] } */
static void handler_api_config_get(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    (void)params;
    char full[helper::PATH_MAX];
    if (helper::resolve_full_path(CONFIG_FILE, full, sizeof(full)) != 0) {
        helper::send_json_status(c, 500, cJSON_CreateString("Config path error"));
        return;
    }
    FILE* f = fopen(full, "rb");
    if (!f) {
        cJSON* root = cJSON_CreateObject();
        if (!root) return;
        cJSON_AddStringToObject(root, "language", "english");
        cJSON_AddArrayToObject(root, "quickAccess");
        helper::send_json(c, root);
        return;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 32 * 1024) {
        fclose(f);
        helper::send_json_status(c, 500, cJSON_CreateString("Config too large"));
        return;
    }
    char* buf = (char*)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); helper::send_json_status(c, 500, cJSON_CreateString("Out of memory")); return; }
    size_t nr = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[nr] = '\0';
    cJSON* root = cJSON_Parse(buf);
    free(buf);
    if (!root) {
        root = cJSON_CreateObject();
        if (root) {
            cJSON_AddStringToObject(root, "language", "english");
            cJSON_AddArrayToObject(root, "quickAccess");
            helper::send_json(c, root);
        } else {
            helper::send_json_status(c, 500, cJSON_CreateString("Parse error"));
        }
        return;
    }
    helper::send_json(c, root);
}

/** PUT /api/config：body JSON { language?, quickAccess? }，仅允许 language 与 quickAccess；与现有配置合并后写入 */
static void handler_api_config_put(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    cJSON* body = parse_body_json(req);
    if (!body || !cJSON_IsObject(body)) {
        if (body) cJSON_Delete(body);
        helper::send_json_status(c, 400, cJSON_CreateString("Invalid JSON"));
        return;
    }
    cJSON* jlang = cJSON_GetObjectItem(body, "language");
    if (jlang && cJSON_IsString(jlang)) {
        const char* v = jlang->valuestring;
        if (v && strcmp(v, "chinese") != 0 && strcmp(v, "english") != 0) {
            cJSON_Delete(body);
            helper::send_json_status(c, 400, cJSON_CreateString("language must be chinese or english"));
            return;
        }
    }
    cJSON* jqa = cJSON_GetObjectItem(body, "quickAccess");
    if (jqa && !cJSON_IsArray(jqa)) {
        cJSON_Delete(body);
        helper::send_json_status(c, 400, cJSON_CreateString("quickAccess must be array"));
        return;
    }
    if (jqa) {
        int n = cJSON_GetArraySize(jqa);
        for (int i = 0; i < n; i++) {
            cJSON* item = cJSON_GetArrayItem(jqa, i);
            if (!item || !cJSON_IsObject(item)) continue;
            if (!cJSON_GetObjectItem(item, "name") || !cJSON_GetObjectItem(item, "path")) {
                cJSON_Delete(body);
                helper::send_json_status(c, 400, cJSON_CreateString("quickAccess item must have name and path"));
                return;
            }
        }
    }
    char full[helper::PATH_MAX];
    if (helper::resolve_full_path(CONFIG_FILE, full, sizeof(full)) != 0) {
        cJSON_Delete(body);
        helper::send_json_status(c, 500, cJSON_CreateString("Config path error"));
        return;
    }
    cJSON* root = nullptr;
    FILE* f = fopen(full, "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz > 0 && sz <= 32 * 1024) {
            char* buf = (char*)malloc((size_t)sz + 1);
            if (buf) {
                size_t nr = fread(buf, 1, (size_t)sz, f);
                buf[nr] = '\0';
                root = cJSON_Parse(buf);
                free(buf);
            }
        }
        fclose(f);
    }
    if (!root) root = cJSON_CreateObject();
    if (!root) { cJSON_Delete(body); helper::send_json_status(c, 500, cJSON_CreateString("Out of memory")); return; }
    if (jlang && cJSON_IsString(jlang)) {
        cJSON_DeleteItemFromObject(root, "language");
        cJSON_AddStringToObject(root, "language", jlang->valuestring);
    }
    if (jqa) {
        cJSON_DeleteItemFromObject(root, "quickAccess");
        cJSON_AddItemToObject(root, "quickAccess", cJSON_Duplicate(jqa, 1));
    }
    cJSON_Delete(body);
    char* printed = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!printed) {
        helper::send_json_status(c, 500, cJSON_CreateString("Serialize error"));
        return;
    }
    f = fopen(full, "wb");
    if (!f) {
        cJSON_free(printed);
        helper::send_json_status(c, 500, cJSON_CreateString("Write failed"));
        return;
    }
    size_t len = strlen(printed);
    int write_ok = (fwrite(printed, 1, len, f) == len);
    fclose(f);
    cJSON_free(printed);
    if (!write_ok) {
        helper::send_json_status(c, 500, cJSON_CreateString("Write failed"));
        return;
    }
    cJSON* out = cJSON_CreateObject();
    if (out) cJSON_AddBoolToObject(out, "ok", 1);
    helper::send_json(c, out);
}

/** GET 路径 query path= 解码到 path_buf，未找到或空返回 -1 */
static int get_query_path(const Request* req, char* path_buf, size_t path_buf_size) {
    QueryParam qp[4];
    int nq = parse_query(req->query, req->query_len, qp, 4);
    for (int i = 0; i < nq; i++) {
        if (qp[i].key_len == 4 && memcmp(qp[i].key, "path", 4) == 0) {
            size_t dec_len = url_decode(qp[i].value, qp[i].value_len, path_buf, path_buf_size);
            path_buf[dec_len < path_buf_size ? dec_len : path_buf_size - 1] = '\0';
            return 0;
        }
    }
    return -1;
}

/** DELETE /api/files?path=：删除文件或空目录 */
static void handler_api_files_delete(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    char path_buf[helper::PATH_MAX];
    if (get_query_path(req, path_buf, sizeof(path_buf)) != 0) {
        helper::send_json_status(c, 400, cJSON_CreateString("Missing path"));
        return;
    }
    int ret = helper::delete_path(path_buf);
    if (ret == -1) {
        helper::send_json_status(c, 403, cJSON_CreateString("Forbidden or not found"));
        return;
    }
    if (ret == -2) {
        helper::send_json_status(c, 500, cJSON_CreateString("Delete failed"));
        return;
    }
    cJSON* root = cJSON_CreateObject();
    if (root) { cJSON_AddBoolToObject(root, "ok", 1); helper::send_json(c, root); }
}

/** POST /api/files/mkdir：body JSON {"path":"..."} */
static void handler_api_files_mkdir(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    cJSON* root = parse_body_json(req);
    if (!root) {
        helper::send_json_status(c, 400, cJSON_CreateString("Invalid JSON"));
        return;
    }
    cJSON* jpath = cJSON_GetObjectItem(root, "path");
    if (!jpath || !cJSON_IsString(jpath)) {
        cJSON_Delete(root);
        helper::send_json_status(c, 400, cJSON_CreateString("Missing path"));
        return;
    }
    char path_buf[helper::PATH_MAX];
    (void)snprintf(path_buf, sizeof(path_buf), "%.*s", (int)(sizeof(path_buf) - 1), jpath->valuestring ? jpath->valuestring : "");
    cJSON_Delete(root);
    int ret = helper::mkdir_path(path_buf);
    if (ret == -1) {
        helper::send_json_status(c, 403, cJSON_CreateString("Forbidden"));
        return;
    }
    if (ret == -2) {
        helper::send_json_status(c, 500, cJSON_CreateString("Mkdir failed"));
        return;
    }
    root = cJSON_CreateObject();
    if (root) { cJSON_AddBoolToObject(root, "ok", 1); helper::send_json(c, root); }
}

/** POST /api/files/rename：body JSON {"from":"...","to":"..."}；在工作线程执行，不阻塞网络线程 */
static void handler_api_files_rename(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    cJSON* root = parse_body_json(req);
    if (!root) {
        helper::send_json_status(c, 400, cJSON_CreateString("Invalid JSON"));
        return;
    }
    cJSON* jfrom = cJSON_GetObjectItem(root, "from");
    cJSON* jto = cJSON_GetObjectItem(root, "to");
    if (!jfrom || !cJSON_IsString(jfrom) || !jto || !cJSON_IsString(jto)) {
        cJSON_Delete(root);
        helper::send_json_status(c, 400, cJSON_CreateString("Missing from or to"));
        return;
    }
    char from_buf[helper::PATH_MAX], to_buf[helper::PATH_MAX];
    (void)snprintf(from_buf, sizeof(from_buf), "%.*s", (int)(sizeof(from_buf) - 1), jfrom->valuestring ? jfrom->valuestring : "");
    (void)snprintf(to_buf, sizeof(to_buf), "%.*s", (int)(sizeof(to_buf) - 1), jto->valuestring ? jto->valuestring : "");
    cJSON_Delete(root);
    if (!enqueue_file_op(c, FILE_OP_RENAME, from_buf, to_buf)) {
        helper::send_json_status(c, 503, cJSON_CreateString("Server busy"));
        return;
    }
}

/** POST /api/files/copy：body JSON {"from":"...","to":"..."}，to 为目标目录或完整路径；在工作线程执行 */
static void handler_api_files_copy(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    cJSON* root = parse_body_json(req);
    if (!root) {
        helper::send_json_status(c, 400, cJSON_CreateString("Invalid JSON"));
        return;
    }
    cJSON* jfrom = cJSON_GetObjectItem(root, "from");
    cJSON* jto = cJSON_GetObjectItem(root, "to");
    if (!jfrom || !cJSON_IsString(jfrom) || !jto || !cJSON_IsString(jto)) {
        cJSON_Delete(root);
        helper::send_json_status(c, 400, cJSON_CreateString("Missing from or to"));
        return;
    }
    char from_buf[helper::PATH_MAX], to_buf[helper::PATH_MAX];
    (void)snprintf(from_buf, sizeof(from_buf), "%.*s", (int)(sizeof(from_buf) - 1), jfrom->valuestring ? jfrom->valuestring : "");
    (void)snprintf(to_buf, sizeof(to_buf), "%.*s", (int)(sizeof(to_buf) - 1), jto->valuestring ? jto->valuestring : "");
    cJSON_Delete(root);
    if (!enqueue_file_op(c, FILE_OP_COPY, from_buf, to_buf)) {
        helper::send_json_status(c, 503, cJSON_CreateString("Server busy"));
        return;
    }
}

/** POST /api/files/move：body JSON {"from":"...","to":"..."}，to 为目标目录；用 rename，在工作线程执行 */
static void handler_api_files_move(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    cJSON* root = parse_body_json(req);
    if (!root) {
        helper::send_json_status(c, 400, cJSON_CreateString("Invalid JSON"));
        return;
    }
    cJSON* jfrom = cJSON_GetObjectItem(root, "from");
    cJSON* jto = cJSON_GetObjectItem(root, "to");
    if (!jfrom || !cJSON_IsString(jfrom) || !jto || !cJSON_IsString(jto)) {
        cJSON_Delete(root);
        helper::send_json_status(c, 400, cJSON_CreateString("Missing from or to"));
        return;
    }
    char from_buf[helper::PATH_MAX], to_buf[helper::PATH_MAX];
    (void)snprintf(from_buf, sizeof(from_buf), "%.*s", (int)(sizeof(from_buf) - 1), jfrom->valuestring ? jfrom->valuestring : "");
    (void)snprintf(to_buf, sizeof(to_buf), "%.*s", (int)(sizeof(to_buf) - 1), jto->valuestring ? jto->valuestring : "");
    cJSON_Delete(root);
    if (helper::ensure_sdmc_path(from_buf) != 0) {
        helper::send_json_status(c, 403, cJSON_CreateString("Cannot move from romfs"));
        return;
    }
    const char* base = strrchr(from_buf, '/');
    base = base ? (base + 1) : from_buf;
    if (*base == '\0') base = from_buf;
    size_t tlen = strlen(to_buf);
    size_t blen = strlen(base);
    const int path_max = (int)(sizeof(char) * helper::PATH_MAX - 1);
    int to_max = path_max - 1 - (blen > (size_t)path_max ? path_max : (int)blen);
    if (to_max < 0) to_max = 0;
    int b_max = (blen > (size_t)path_max ? path_max : (int)blen);
    char dest_path[helper::PATH_MAX];
    if (to_buf[0] == '\0') {
        (void)snprintf(dest_path, sizeof(dest_path), "%.*s", b_max, base);
    } else if (tlen > 0 && to_buf[tlen - 1] == '/') {
        (void)snprintf(dest_path, sizeof(dest_path), "%.*s%.*s", to_max, to_buf, b_max, base);
    } else {
        (void)snprintf(dest_path, sizeof(dest_path), "%.*s/%.*s", to_max, to_buf, b_max, base);
    }
    if (strcmp(from_buf, dest_path) == 0) {
        root = cJSON_CreateObject();
        if (root) { cJSON_AddBoolToObject(root, "ok", 1); helper::send_json(c, root); }
        return;
    }
    if (!enqueue_file_op(c, FILE_OP_MOVE, from_buf, dest_path)) {
        helper::send_json_status(c, 503, cJSON_CreateString("Server busy"));
        return;
    }
}

static void handler_api_files(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddNumberToObject(root, "received", (double)req->body_len);
    helper::send_json(c, root);
}

static void handler_api_files_id(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    char id_buf[256];
    helper::param_str(params, "id", id_buf, sizeof(id_buf));
    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddStringToObject(root, "id", id_buf);
    helper::send_json(c, root);
}

static void handler_api_test(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)params;
    char method_buf[32], path_buf[512], query_buf[512];
    char name_buf[128], value_buf[128], body_buf[260];
    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    helper::str_from_len(req->method, req->method_len, method_buf, sizeof(method_buf));
    helper::str_from_len(req->path_only, req->path_only_len, path_buf, sizeof(path_buf));
    helper::str_from_len(req->query, req->query_len, query_buf, sizeof(query_buf));
    cJSON_AddStringToObject(root, "method", method_buf);
    cJSON_AddStringToObject(root, "path", path_buf);
    cJSON_AddStringToObject(root, "query", query_buf);

    cJSON* headers = cJSON_AddObjectToObject(root, "headers");
    if (headers) {
        for (size_t i = 0; i < req->num_headers; i++) {
            if (!req->headers[i].name || !req->headers[i].value) continue;
            helper::str_from_len(req->headers[i].name, req->headers[i].name_len, name_buf, sizeof(name_buf));
            size_t vlen = req->headers[i].value_len < sizeof(value_buf) - 1 ? req->headers[i].value_len : sizeof(value_buf) - 1;
            helper::json_add_strn(headers, name_buf, req->headers[i].value, vlen, value_buf, sizeof(value_buf));
        }
    }

    if (req->body && req->body_len > 0) {
        size_t copy = req->body_len > 256 ? 256 : req->body_len;
        helper::str_from_len(req->body, copy, body_buf, sizeof(body_buf));
        if (req->body_len > 256) memcpy(body_buf + 253, "...", 4);
        cJSON_AddStringToObject(root, "body", body_buf);
    } else {
        cJSON_AddStringToObject(root, "body", "");
    }

    helper::send_json(c, root);
}

static Router s_router;

void app_register_routes(void) {
    init_config();

    s_router.add_route("GET", "/api/status", handler_api_status);
    s_router.add_route("GET", "/api/config", handler_api_config_get);
    s_router.add_route("PUT", "/api/config", handler_api_config_put);
    s_router.add_route("GET", "/api/storage", handler_api_storage);
    s_router.add_route("GET", "/api/romfs", handler_api_romfs_root);
    s_router.add_route("GET", "/api/files/info", handler_api_files_info);
    s_router.add_route("GET", "/api/files/download", handler_api_files_download);
    s_router.add_route("GET", "/api/transfer/status", handler_api_transfer_status);
    s_router.add_route("GET", "/api/upload/progress", handler_api_upload_progress);
    s_router.add_route("POST", "/api/upload", handler_api_upload);
    s_router.add_route("GET", "/api/files", handler_api_files_list);
    s_router.add_route("DELETE", "/api/files", handler_api_files_delete);
    s_router.add_route("POST", "/api/files/mkdir", handler_api_files_mkdir);
    s_router.add_route("POST", "/api/files/rename", handler_api_files_rename);
    s_router.add_route("POST", "/api/files/copy", handler_api_files_copy);
    s_router.add_route("POST", "/api/files/move", handler_api_files_move);
    s_router.add_route("POST", "/api/files", handler_api_files);
    s_router.add_route("GET", "/api/files/:id", handler_api_files_id);
    s_router.add_route("GET", "/api/test", handler_api_test);
    s_router.add_route("POST", "/api/test", handler_api_test);
    s_router.add_route("GET", "/assets/:name", handler_static_asset);
    s_router.add_route("GET", "/favicon.ico", handler_favicon);
    s_router.add_route("GET", "/large", handler_large);
    s_router.add_route("GET", "/download", handler_large);
    s_router.add_route("GET", "/", handler_hello);

    LightLock_Init(&s_file_op_lock);
    CondVar_Init(&s_file_op_cond);
    /* 复制文件夹会递归 copy_path_impl，每层约 1KB 栈；栈过小会导致 Data Abort */
    s_file_op_thread = threadCreate(file_op_worker, nullptr, 0x10000, 0x18, -2, false);
    s_router.set_default_handler(handler_hello);
}

Router* app_router(void) {
    return &s_router;
}
