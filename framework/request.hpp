#pragma once

#include "picohttpparser.h"
#include <cstddef>
#include <sys/types.h>

#define REQUEST_MAX_HEADERS 32

struct Request {
    // 解析结果（指针指向 recv_buf，生命周期与 recv_buf 一致）
    const char* method;
    size_t method_len;
    const char* path;           // 完整路径（含查询串）
    size_t path_len;
    const char* path_only;      // 路径部分（不含 ? 及之后）
    size_t path_only_len;
    const char* query;         // 查询串（不含 ?）
    size_t query_len;
    int minor_version;
    struct phr_header headers[REQUEST_MAX_HEADERS];
    size_t num_headers;
    const char* body;
    size_t body_len;

    // 解析 HTTP 请求
    // 返回: >0 已解析字节数(含头部)，-2 需更多数据，-1 解析错误
    static int parse(const char* buf, size_t len, size_t last_len, Request* req);

    // 获取指定名称的头部值，返回 nullptr 表示未找到
    const char* get_header(const char* name, size_t* value_len) const;

    //  Convenience: 获取 Content-Length，未找到返回 -1
    ssize_t get_content_length() const;
};
