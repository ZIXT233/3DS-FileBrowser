#include "request.hpp"
#include "picohttpparser.h"

#include <cstring>
#include <cctype>

static bool header_name_eq(const char* name, size_t name_len, const char* target) {
    size_t tlen = strlen(target);
    if (name_len != tlen) return false;
    for (size_t i = 0; i < name_len; i++) {
        char a = (char)std::tolower((unsigned char)name[i]);
        char b = (char)std::tolower((unsigned char)target[i]);
        if (a != b) return false;
    }
    return true;
}

static void split_path_query(const char* path, size_t path_len,
                             const char** path_only, size_t* path_only_len,
                             const char** query, size_t* query_len) {
    const char* q = (const char*)memchr(path, '?', path_len);
    if (!q) {
        *path_only = path;
        *path_only_len = path_len;
        *query = nullptr;
        *query_len = 0;
        return;
    }
    *path_only = path;
    *path_only_len = (size_t)(q - path);
    *query = q + 1;
    *query_len = path_len - (size_t)(q - path) - 1;
}

int Request::parse(const char* buf, size_t len, size_t last_len, Request* req) {
    memset(req, 0, sizeof(*req));
    const char* method;
    size_t method_len;
    const char* path;
    size_t path_len;
    int minor_version;
    size_t num_headers = REQUEST_MAX_HEADERS;

    int ret = phr_parse_request(buf, len, &method, &method_len, &path, &path_len,
                                &minor_version, req->headers, &num_headers, last_len);

    if (ret == -2) return -2;  // 需要更多数据
    if (ret < 0) return ret;   // 解析错误

    req->method = method;
    req->method_len = method_len;
    req->path = path;
    req->path_len = path_len;
    req->minor_version = minor_version;
    req->num_headers = num_headers;

    split_path_query(path, path_len, &req->path_only, &req->path_only_len,
                     &req->query, &req->query_len);

    ssize_t content_len = -1;
    for (size_t i = 0; i < num_headers; i++) {
        if (req->headers[i].name && header_name_eq(req->headers[i].name,
                req->headers[i].name_len, "Content-Length")) {
            const char* v = req->headers[i].value;
            size_t vl = req->headers[i].value_len;
            content_len = 0;
            for (size_t j = 0; j < vl && v[j] >= '0' && v[j] <= '9'; j++)
                content_len = content_len * 10 + (v[j] - '0');
            break;
        }
    }

    {
        size_t header_end = (size_t)ret;
        req->body = buf + header_end;
        if (content_len > 0) {
            size_t body_avail = len > header_end ? (len - header_end) : 0;
            req->body_len = body_avail <= (size_t)content_len ? body_avail : (size_t)content_len;
            /* 若 body 未收齐且非流式场景，由 connection 层判断（如 multipart 继续收，否则可 413） */
        } else {
            req->body_len = 0;
        }
    }

    return ret;
}

const char* Request::get_header(const char* name, size_t* value_len) const {
    for (size_t i = 0; i < num_headers; i++) {
        if (headers[i].name && header_name_eq(headers[i].name, headers[i].name_len, name)) {
            if (value_len) *value_len = headers[i].value_len;
            return headers[i].value;
        }
    }
    if (value_len) *value_len = 0;
    return nullptr;
}

ssize_t Request::get_content_length() const {
    size_t vl;
    const char* v = get_header("Content-Length", &vl);
    if (!v) return -1;
    ssize_t n = 0;
    for (size_t i = 0; i < vl && v[i] >= '0' && v[i] <= '9'; i++)
        n = n * 10 + (v[i] - '0');
    return n;
}
