#pragma once

#include <cstddef>

struct HttpConnection;
struct Request;
struct PathParams;
struct cJSON;

/** helper 层：JSON 与请求参数等通用工具 */

namespace helper {

/** 发送 JSON 响应（200，application/json），会 cJSON_Delete(root) 并 cJSON_free 打印结果 */
void send_json(HttpConnection* c, cJSON* root);

/** 同上，可指定状态码 */
void send_json_status(HttpConnection* c, int status, cJSON* root);

/** 将 JSON 响应写入 buf（与 send_json_status 格式一致），返回总字节数；不删除 root，由调用方 cJSON_Delete(root) */
size_t build_json_response_to_buffer(char* buf, size_t buf_size, int status, cJSON* root);

/** 将 (s, len) 拷贝到 buf 并补 NUL，返回 buf。最多拷贝 buf_size-1 字节 */
char* str_from_len(const char* s, size_t len, char* buf, size_t buf_size);

/** 向 cJSON 对象添加字符串键值，值来自 (s, len)。buf 为临时缓冲区 */
void json_add_strn(cJSON* obj, const char* key, const char* s, size_t len, char* buf, size_t buf_size);

/** 从 PathParams 取命名参数到 buf，返回 buf（未找到时 buf[0] 为 NUL） */
char* param_str(const PathParams* params, const char* name, char* buf, size_t buf_size);

} // namespace helper
