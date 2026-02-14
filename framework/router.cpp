#include "router.hpp"
#include <cstring>

static bool method_eq(const char* a, size_t a_len, const char* b) {
    size_t b_len = strlen(b);
    if (a_len != b_len) return false;
    return memcmp(a, b, a_len) == 0;
}

/** 将 path 按 '/' 切成 segments，写入 segs，返回个数，最多 max_segs */
static int split_path(const char* path, size_t path_len,
                      const char* segs[], size_t seg_lens[], int max_segs) {
    int n = 0;
    const char* p = path;
    const char* end = path + path_len;
    while (p < end && n < max_segs) {
        while (p < end && *p == '/') p++;
        if (p >= end) break;
        const char* start = p;
        while (p < end && *p != '/') p++;
        segs[n] = start;
        seg_lens[n] = (size_t)(p - start);
        n++;
    }
    return n;
}

#define MAX_SEGMENTS 16

/** 判断 pattern 是否匹配 path，并填充 params */
static bool pattern_matches(const char* pattern,
                            const char* path, size_t path_len,
                            PathParams* params) {
    const char* p_segs[MAX_SEGMENTS];
    size_t p_lens[MAX_SEGMENTS];
    const char* path_segs[MAX_SEGMENTS];
    size_t path_lens[MAX_SEGMENTS];

    int p_n = split_path(pattern, strlen(pattern), p_segs, p_lens, MAX_SEGMENTS);
    int path_n = split_path(path, path_len, path_segs, path_lens, MAX_SEGMENTS);

    if (p_n != path_n) return false;
    if (params) params->count = 0;

    for (int i = 0; i < p_n; i++) {
        if (p_lens[i] >= 1 && p_segs[i][0] == ':') {
            /* 命名参数 */
            if (params && params->count < MAX_PATH_PARAMS) {
                params->params[params->count].name = p_segs[i] + 1;
                params->params[params->count].name_len = p_lens[i] - 1;
                params->params[params->count].value = path_segs[i];
                params->params[params->count].value_len = path_lens[i];
                params->count++;
            }
        } else {
            /* 字面量必须相等 */
            if (p_lens[i] != path_lens[i]) return false;
            if (memcmp(p_segs[i], path_segs[i], p_lens[i]) != 0) return false;
        }
    }
    return true;
}

void Router::add_route(const char* method, const char* pattern, RouteHandler handler) {
    if (count >= MAX_ROUTES) return;
    routes[count].method = method;
    routes[count].pattern = pattern;
    routes[count].handler = handler;
    count++;
}

void Router::set_default_handler(RouteHandler handler) {
    default_handler = handler;
}

RouteHandler Router::match_route(const char* method, size_t method_len,
                                 const char* path, size_t path_len,
                                 PathParams* params) const {
    if (params) params->count = 0;
    for (int i = 0; i < count; i++) {
        if (!method_eq(method, method_len, routes[i].method)) continue;
        if (pattern_matches(routes[i].pattern, path, path_len, params))
            return routes[i].handler;
    }
    return nullptr;
}

const char* path_param_get(const PathParams* params, const char* name, size_t* value_len) {
    if (!params) return nullptr;
    size_t name_len = strlen(name);
    for (int i = 0; i < params->count; i++) {
        if (params->params[i].name_len == name_len &&
            memcmp(params->params[i].name, name, name_len) == 0) {
            if (value_len) *value_len = params->params[i].value_len;
            return params->params[i].value;
        }
    }
    if (value_len) *value_len = 0;
    return nullptr;
}
