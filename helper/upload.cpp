#include "upload.hpp"
#include "json.hpp"
#include "fs.hpp"
#include "log.hpp"
#include "connection.hpp"
#include "request.hpp"
#include "response.hpp"
#include "utils.hpp"
#include "cJSON.h"
#include "multipart_parser.h"

#include <cerrno>
#include <cstring>
#include <ctime>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
extern "C" {
#include <3ds/archive.h>
}

namespace helper {

typedef struct UploadContext {
    char base_dir[PATH_MAX];
    char current_header_name[64];
    char current_header_value[512];
    char current_filename[UPLOAD_FILENAME_MAX];
    FILE* fp;
    int ok;
    int allow_overwrite;   /* 1=允许同名覆盖，0=默认不允许 */
    int using_temp_path;   /* 1=写入临时文件，成功后再 rename 覆盖目标 */
    char temp_path[PATH_MAX + 32];  /* 覆盖模式下临时文件路径 */
    char saved_path[PATH_MAX + UPLOAD_FILENAME_MAX + 8];
    char error_msg[128];
    multipart_parser_settings settings;
} UploadContext;

static int header_eq(const char* a, const char* b) {
    while (*a && *b) {
        if ((*a | 0x20) != (*b | 0x20)) return 0;
        a++; b++;
    }
    return *a == *b;
}

static void append_seg(char* dst, size_t dst_size, const char* at, size_t length) {
    if (!dst || dst_size == 0) return;
    size_t cur = strlen(dst);
    if (cur >= dst_size - 1) return;
    size_t copy = length;
    if (copy > dst_size - 1 - cur) copy = dst_size - 1 - cur;
    if (copy > 0) memcpy(dst + cur, at, copy);
    dst[cur + copy] = '\0';
}

static void ctx_clear_headers(UploadContext* ctx) {
    ctx->current_header_name[0] = '\0';
    ctx->current_header_value[0] = '\0';
}

static void parse_filename_from_value(const char* val, size_t len, char* out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = '\0';
    const char* p = val;
    const char* end = val + len;
    while (p < end) {
        while (p < end && *p != 'f' && *p != 'F') p++;
        if (end - p < 9) break;
        if ((p[0] == 'f' || p[0] == 'F') && (p[1] == 'i' || p[1] == 'I') &&
            (p[2] == 'l' || p[2] == 'L') && (p[3] == 'e' || p[3] == 'E') &&
            (p[4] == 'n' || p[4] == 'N') && (p[5] == 'a' || p[5] == 'A') &&
            (p[6] == 'm' || p[6] == 'M') && (p[7] == 'e' || p[7] == 'E') && p[8] == '=') {
            p += 9;
            while (p < end && (*p == ' ' || *p == '\t')) p++;
            if (p >= end) break;
            const char* start = p;
            if (*p == '"') {
                p++;
                start = p;
                while (p < end && *p != '"') p++;
            } else {
                while (p < end && *p != ' ' && *p != '\t' && *p != ';' && *p != '\r' && *p != '\n') p++;
            }
            size_t copy = (size_t)(p - start);
            if (copy >= out_size) copy = out_size - 1;
            memcpy(out, start, copy);
            out[copy] = '\0';
            return;
        }
        p++;
    }
}

static int contains_dotdot(const char* s) {
    const char* p = s;
    while (*p) {
        if (p[0] == '.' && p[1] == '.' && (p[2] == '/' || p[2] == '\0')) return 1;
        p++;
    }
    return 0;
}

static int on_header_field(multipart_parser* parser, const char* at, size_t length) {
    UploadContext* ctx = (UploadContext*)multipart_parser_get_data(parser);
    if (!ctx) return 0;
    if (ctx->current_header_name[0] != '\0' && ctx->current_header_value[0] != '\0')
        ctx_clear_headers(ctx);
    append_seg(ctx->current_header_name, sizeof(ctx->current_header_name), at, length);
    return 0;
}

static int on_header_value(multipart_parser* parser, const char* at, size_t length) {
    UploadContext* ctx = (UploadContext*)multipart_parser_get_data(parser);
    if (!ctx) return 0;
    if (header_eq(ctx->current_header_name, "Content-Disposition")) {
        append_seg(ctx->current_header_value, sizeof(ctx->current_header_value), at, length);
        parse_filename_from_value(ctx->current_header_value, strlen(ctx->current_header_value),
                                  ctx->current_filename, sizeof(ctx->current_filename));
    }
    return 0;
}

static int on_part_data_begin(multipart_parser* parser) {
    UploadContext* ctx = (UploadContext*)multipart_parser_get_data(parser);
    if (!ctx) return 0;
    ctx->fp = nullptr;
    ctx_clear_headers(ctx);
    ctx->current_filename[0] = '\0';
    return 0;
}

static int on_part_data(multipart_parser* parser, const char* at, size_t length) {
    UploadContext* ctx = (UploadContext*)multipart_parser_get_data(parser);
    if (!ctx || !ctx->fp || ctx->ok == 0) return 0;
    if (fwrite(at, 1, length, ctx->fp) != length) {
        snprintf(ctx->error_msg, sizeof(ctx->error_msg), "Write failed");
        LOG_APP_ALWAYS("upload: write_failed path=%s", ctx->temp_path[0] ? ctx->temp_path : ctx->base_dir);
        ctx->ok = 0;
        fclose(ctx->fp);
        ctx->fp = nullptr;
        return 0;
    }
    return 0;
}

static int on_part_data_end(multipart_parser* parser) {
    UploadContext* ctx = (UploadContext*)multipart_parser_get_data(parser);
    if (!ctx) return 0;
    if (ctx->fp) {
        fflush(ctx->fp);
        fsync(fileno(ctx->fp));  /* 确保落盘后再 close，避免 rename 时文件未完全提交 */
        fclose(ctx->fp);
        ctx->fp = nullptr;
        if (ctx->ok && ctx->current_filename[0]) {
            char built[PATH_MAX * 2];
            snprintf(built, sizeof(built), "%s%s%s",
                     ctx->base_dir,
                     (ctx->base_dir[0] && ctx->base_dir[strlen(ctx->base_dir) - 1] == '/') ? "" : "/",
                     ctx->current_filename);
            if (resolve_full_path(built, ctx->saved_path, sizeof(ctx->saved_path)) != 0) {
                ctx->ok = 0;
                snprintf(ctx->error_msg, sizeof(ctx->error_msg), "Invalid path");
            } else {
                LOG_APP_ALWAYS("upload: part_done path=%s", ctx->saved_path);
            }
        }
    }
    ctx_clear_headers(ctx);
    return 0;
}

static int on_headers_complete(multipart_parser* parser) {
    UploadContext* ctx = (UploadContext*)multipart_parser_get_data(parser);
    if (!ctx || ctx->ok == 0) return 0;
    if (ctx->current_filename[0] == '\0') return 0;
    if (contains_dotdot(ctx->current_filename)) {
        snprintf(ctx->error_msg, sizeof(ctx->error_msg), "Invalid filename");
        LOG_APP_ALWAYS("upload: reject invalid_filename name=%s", ctx->current_filename);
        ctx->ok = 0;
        return 0;
    }
    const char* sep = (ctx->base_dir[0] && ctx->base_dir[strlen(ctx->base_dir) - 1] == '/') ? "" : "/";
    char full[PATH_MAX * 2];
    snprintf(full, sizeof(full), "%s%s%s", ctx->base_dir, sep, ctx->current_filename);
    if (ctx->allow_overwrite) {
        /* 覆盖模式：先写临时文件，成功后再 rename；用 resolve 后的路径保证与 delete_path/rename_path 一致（3DS 上路径格式敏感） */
        ctx->using_temp_path = 1;
        char temp_built[PATH_MAX * 2];
        snprintf(temp_built, sizeof(temp_built), "%s%supload_tmp_%lu.tmp",
                 ctx->base_dir, sep, (unsigned long)time(nullptr));
        if (resolve_full_path(temp_built, ctx->temp_path, sizeof(ctx->temp_path)) != 0) {
            snprintf(ctx->error_msg, sizeof(ctx->error_msg), "Invalid path");
            ctx->ok = 0;
            return 0;
        }
        ctx->fp = fopen(ctx->temp_path, "wb");
    } else {
        ctx->using_temp_path = 0;
        ctx->temp_path[0] = '\0';
        struct stat st;
        if (stat(full, &st) == 0 && S_ISREG(st.st_mode)) {
            snprintf(ctx->error_msg, sizeof(ctx->error_msg), "File exists");
            LOG_APP_ALWAYS("upload: reject file_exists path=%s", full);
            ctx->ok = 0;
            return 0;
        }
        ctx->fp = fopen(full, "wb");
    }
    if (!ctx->fp) {
        snprintf(ctx->error_msg, sizeof(ctx->error_msg), "Open failed");
        LOG_APP_ALWAYS("upload: open_failed path=%s", ctx->using_temp_path ? ctx->temp_path : full);
        ctx->ok = 0;
        return 0;
    }
    LOG_APP_ALWAYS("upload: open path=%s", ctx->using_temp_path ? ctx->temp_path : full);
    /* 对齐 ftpd(3DS) FILE_BUFFERSIZE=256KB */
    setvbuf(ctx->fp, nullptr, _IOFBF, 256 * 1024);
    return 0;
}

static int on_body_end(multipart_parser* parser) {
    (void)parser;
    return 0;
}

/** 上传被中断时调用：关闭已打开的文件、删除半成品文件、释放 ctx；不调用 transfer_done_cb（由 connection_close 负责） */
static void upload_abort_cb(HttpConnection* c) {
    UploadContext* ctx = (UploadContext*)c->user_ctx;
    if (!ctx) return;
    if (ctx->fp) {
        fclose(ctx->fp);
        ctx->fp = nullptr;
        if (ctx->using_temp_path && ctx->temp_path[0]) {
            LOG_APP_ALWAYS("upload: abort delete_temp path=%s", ctx->temp_path);
            delete_path(ctx->temp_path);
        } else if (ctx->current_filename[0]) {
            char full[PATH_MAX * 2];
            const char* sep_abort = (ctx->base_dir[0] && ctx->base_dir[strlen(ctx->base_dir) - 1] == '/') ? "" : "/";
            snprintf(full, sizeof(full), "%s%s%s", ctx->base_dir, sep_abort, ctx->current_filename);
            LOG_APP_ALWAYS("upload: abort delete_partial path=%s", full);
            delete_path(full);
        }
    }
    free(ctx);
    c->user_ctx = nullptr;
}

static void upload_done_cb(HttpConnection* c) {
    UploadContext* ctx = (UploadContext*)c->user_ctx;
    if (!ctx) return;
    if (ctx->ok && ctx->using_temp_path && ctx->temp_path[0]) {
        struct stat st_temp;
        if (stat(ctx->temp_path, &st_temp) != 0) {
            ctx->ok = 0;
            snprintf(ctx->error_msg, sizeof(ctx->error_msg), "Temp file missing");
            LOG_APP_ALWAYS("upload: done temp_missing path=%s", ctx->temp_path);
        } else {
            /* 删目标（若不存在忽略）；commit 后 rename；失败则清临时文件 */
            int del_ret = delete_path(ctx->saved_path);
            (void)del_ret;  /* -1=不存在可忽略，-2=其他错误也继续尝试 rename */
            archiveCommitSaveData("sdmc");
            if (rename_path(ctx->temp_path, ctx->saved_path) != 0) {
                ctx->ok = 0;
                snprintf(ctx->error_msg, sizeof(ctx->error_msg), "Rename failed");
                LOG_APP_ALWAYS("upload: rename_failed from=%s to=%s errno=%d", ctx->temp_path, ctx->saved_path, errno);
                delete_path(ctx->temp_path);
            } else {
                LOG_APP_ALWAYS("upload: done saved path=%s", ctx->saved_path);
            }
        }
    }
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
            500, "application/json", "{\"error\":\"internal\"}", 22);
        c->resp_header_len = 0;
        free(ctx);
        c->user_ctx = nullptr;
        return;
    }
    if (ctx->ok) {
        if (!ctx->using_temp_path && ctx->saved_path[0])
            LOG_APP_ALWAYS("upload: done saved path=%s", ctx->saved_path);
        cJSON_AddBoolToObject(root, "ok", 1);
        cJSON_AddStringToObject(root, "path", ctx->saved_path);
    } else {
        cJSON_AddBoolToObject(root, "ok", 0);
        cJSON_AddStringToObject(root, "error", ctx->error_msg[0] ? ctx->error_msg : "Upload failed");
    }
    char* json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) {
        build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
            500, "application/json", "{\"error\":\"encode\"}", 18);
        c->resp_header_len = 0;
        free(ctx);
        c->user_ctx = nullptr;
        return;
    }
    size_t len = strlen(json);
    size_t max_body = CONN_RESP_BUF_SIZE - 512;
    if (len > max_body) len = max_body;
    int status = ctx->ok ? 200 : 500;
    c->resp_len = build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
        status, "application/json", json, len);
    cJSON_free(json);
    c->resp_header_len = 0;
    free(ctx);
    c->user_ctx = nullptr;
}

int upload_to_directory(HttpConnection* c, const Request* req, const char* base_dir, int allow_overwrite) {
    if (!c || !req || !base_dir) return -1;
    size_t ct_len = 0;
    const char* ct = req->get_header("Content-Type", &ct_len);
    if (!ct || !is_multipart_content_type(ct, ct_len)) {
        send_json_status(c, 400, cJSON_CreateString("Content-Type must be multipart/form-data"));
        return 0;
    }
    char boundary_buf[128];
    size_t blen = parse_boundary_from_content_type(ct, ct_len, boundary_buf, sizeof(boundary_buf));
    if (blen == 0) {
        send_json_status(c, 400, cJSON_CreateString("Missing or invalid boundary"));
        return 0;
    }
    char mp_boundary[sizeof(boundary_buf) + 4];
    snprintf(mp_boundary, sizeof(mp_boundary), "--%s", boundary_buf);
    ssize_t content_len = req->get_content_length();
    if (content_len <= 0) {
        send_json_status(c, 400, cJSON_CreateString("Missing Content-Length"));
        return 0;
    }
    struct stat st;
    if (stat(base_dir, &st) != 0 || !S_ISDIR(st.st_mode)) {
        send_json_status(c, 400, cJSON_CreateString("Upload path is not a directory"));
        return 0;
    }
    UploadContext* ctx = (UploadContext*)malloc(sizeof(UploadContext));
    if (!ctx) {
        send_json_status(c, 500, cJSON_CreateString("Out of memory"));
        return 0;
    }
    memset(ctx, 0, sizeof(*ctx));
    size_t base_len = strlen(base_dir);
    if (base_len >= sizeof(ctx->base_dir)) base_len = sizeof(ctx->base_dir) - 1;
    memcpy(ctx->base_dir, base_dir, base_len);
    ctx->base_dir[base_len] = '\0';
    ctx->ok = 1;
    ctx->allow_overwrite = allow_overwrite ? 1 : 0;

    memset(&ctx->settings, 0, sizeof(ctx->settings));
    ctx->settings.on_header_field = on_header_field;
    ctx->settings.on_header_value = on_header_value;
    ctx->settings.on_part_data_begin = on_part_data_begin;
    ctx->settings.on_part_data = on_part_data;
    ctx->settings.on_part_data_end = on_part_data_end;
    ctx->settings.on_headers_complete = on_headers_complete;
    ctx->settings.on_body_end = on_body_end;

    multipart_parser* parser = multipart_parser_init(mp_boundary, &ctx->settings);
    if (!parser) {
        free(ctx);
        send_json_status(c, 500, cJSON_CreateString("Parser init failed"));
        return 0;
    }
    multipart_parser_set_data(parser, ctx);

    size_t first_chunk = req->body_len;
    if (first_chunk > 0)
        multipart_parser_execute(parser, req->body, first_chunk);

    if ((size_t)content_len <= first_chunk) {
        multipart_parser_free(parser);
        c->user_ctx = ctx;
        upload_done_cb(c);
        return 0;
    }

    c->user_ctx = ctx;
    c->multipart_parser_ptr = parser;
    c->multipart_body_total = (size_t)content_len;
    c->multipart_body_received = first_chunk;
    c->multipart_done_cb = upload_done_cb;
    c->multipart_abort_cb = upload_abort_cb;
    c->state = CONN_STATE_READING_MULTIPART;
    return 0;
}

} // namespace helper
