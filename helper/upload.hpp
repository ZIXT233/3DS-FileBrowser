#pragma once

#include <cstddef>

struct HttpConnection;
struct Request;

/** helper 层：multipart/form-data 文件上传通用处理 */

namespace helper {

/** 单文件名最大长度；body 大小不限制，由流式接收 */
static const size_t UPLOAD_FILENAME_MAX = 192;

/**
 * 处理 POST multipart 上传：校验 Content-Type/Content-Length/boundary，
 * 将文件流式写入 base_dir 下（base_dir 须为已解析的完整路径，如 sdmc:/DCIM）。
 * allow_overwrite：1 表示允许同名文件覆盖，0 表示已存在同名文件时返回错误。
 * 成功时切到 READING_MULTIPART 并设置 done_cb；否则直接写错误响应。
 * 返回 0 表示已进入流式接收或已发完响应，-1 表示参数错误（调用方勿再写响应）。
 */
int upload_to_directory(HttpConnection* c, const Request* req, const char* base_dir, int allow_overwrite = 0);

} // namespace helper
