#include "json.hpp"
#include "connection.hpp"
#include "response.hpp"
#include "router.hpp"
#include "cJSON.h"

#include <cstring>

namespace helper {

size_t build_json_response_to_buffer(char* buf, size_t buf_size, int status, cJSON* root) {
    if (!buf || buf_size == 0) return 0;
    static const char kTooLargeJson[] = "{\"error\":\"too_large\"}";
    if (!root) {
        return build_response_to_buffer(buf, buf_size,
            500, "application/json", "{\"error\":\"internal\"}", 22);
    }
    char* json = cJSON_PrintUnformatted(root);
    if (!json) {
        return build_response_to_buffer(buf, buf_size,
            500, "application/json", "{\"error\":\"encode\"}", 18);
    }
    size_t len = strlen(json);
    size_t max_body = buf_size > 512 ? buf_size - 512 : 0;
    if (len > max_body) {
        cJSON_free(json);
        return build_response_to_buffer(buf, buf_size,
            413, "application/json", kTooLargeJson, sizeof(kTooLargeJson) - 1);
    }
    size_t out = build_response_to_buffer(buf, buf_size, status, "application/json", json, len);
    cJSON_free(json);
    return out;
}

void send_json(HttpConnection* c, cJSON* root) {
    send_json_status(c, 200, root);
}

void send_json_status(HttpConnection* c, int status, cJSON* root) {
    if (!c) return;
    static const char kTooLargeJson[] = "{\"error\":\"too_large\"}";
    if (!root) {
        build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
            500, "application/json", "{\"error\":\"internal\"}", 22);
        c->resp_header_len = 0;
        return;
    }
    char* json = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (!json) {
        build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
            500, "application/json", "{\"error\":\"encode\"}", 18);
        c->resp_header_len = 0;
        return;
    }
    size_t len = strlen(json);
    size_t max_body = CONN_RESP_BUF_SIZE > 512 ? CONN_RESP_BUF_SIZE - 512 : 0;
    if (len > max_body) {
        c->resp_len = build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
            413, "application/json", kTooLargeJson, sizeof(kTooLargeJson) - 1);
        cJSON_free(json);
        c->resp_header_len = 0;
        return;
    }
    c->resp_len = build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
        status, "application/json", json, len);
    cJSON_free(json);
    c->resp_header_len = 0;
}

char* str_from_len(const char* s, size_t len, char* buf, size_t buf_size) {
    if (!buf || buf_size == 0) return buf;
    if (!s) { buf[0] = '\0'; return buf; }
    size_t copy = len < buf_size - 1 ? len : buf_size - 1;
    memcpy(buf, s, copy);
    buf[copy] = '\0';
    return buf;
}

void json_add_strn(cJSON* obj, const char* key, const char* s, size_t len, char* buf, size_t buf_size) {
    if (!obj || !key || !buf || buf_size == 0) return;
    str_from_len(s, len, buf, buf_size);
    cJSON_AddStringToObject(obj, key, buf);
}

char* param_str(const PathParams* params, const char* name, char* buf, size_t buf_size) {
    if (!params || !buf || buf_size == 0) { if (buf) buf[0] = '\0'; return buf; }
    size_t value_len;
    const char* value = path_param_get(params, name, &value_len);
    str_from_len(value, value_len, buf, buf_size);
    return buf;
}

} // namespace helper
