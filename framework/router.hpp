#pragma once

#include <cstddef>

struct Request;
struct HttpConnection;

/** 路径参数：如 /api/files/:id 中的 id */
#define MAX_PATH_PARAMS 8
struct PathParam {
    const char* name;
    size_t name_len;
    const char* value;
    size_t value_len;
};
struct PathParams {
    PathParam params[MAX_PATH_PARAMS];
    int count;
};

/** 路由处理函数：请求、连接、解析出的路径参数 */
typedef void (*RouteHandler)(const Request* req, HttpConnection* c, const PathParams* params);

/** 单条路由：方法 + 路径模式 + 处理函数 */
struct Route {
    const char* method;   /* 如 "GET", "POST" */
    const char* pattern;  /* 如 "/api/files/:id" */
    RouteHandler handler;
};

/** 路由表：固定大小，无动态分配 */
#define MAX_ROUTES 24
struct Router {
    Route routes[MAX_ROUTES];
    int count;
    /** 无匹配时使用（如默认首页） */
    RouteHandler default_handler;

    void add_route(const char* method, const char* pattern, RouteHandler handler);
    void set_default_handler(RouteHandler handler);
    /** 匹配：返回对应 handler，并填充 params；未匹配返回 nullptr */
    RouteHandler match_route(const char* method, size_t method_len,
                            const char* path, size_t path_len,
                            PathParams* params) const;
};

/** 从 PathParams 中按名字取参数值，返回 nullptr 表示未找到 */
const char* path_param_get(const PathParams* params, const char* name, size_t* value_len);
