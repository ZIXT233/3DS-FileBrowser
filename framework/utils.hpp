#pragma once

#include <cstddef>

// URL 解码：将 %XX 转义序列解码为字符
// 输出写入 dst，最多 dst_size 字节，返回实际写入长度，不含结尾 \0
// 若 dst 为 nullptr 或 dst_size 为 0，仅返回解码后所需长度
size_t url_decode(const char* src, size_t src_len, char* dst, size_t dst_size);

// 解析查询字符串 "key1=val1&key2=val2"
// 调用者提供 key/value 缓冲区，函数填充并返回解析到的参数数量
struct QueryParam {
    const char* key;
    size_t key_len;
    const char* value;
    size_t value_len;
};
int parse_query(const char* query, size_t query_len, QueryParam* params, int max_params);

/** 根据文件名/路径推断 MIME 类型，返回 "application/octet-stream" 等，用于 Content-Type */
const char* mime_type(const char* filename);

/** 判断 Content-Type 是否为 multipart/form-data（不区分大小写） */
int is_multipart_content_type(const char* ct, size_t ct_len);

/**
 * 从 Content-Type 头解析 boundary= 的值（含可选引号）。
 * 写入 boundary_out 并补 \0，最多 out_size 字节。
 * 返回写入长度（不含 \0），失败返回 0。
 */
size_t parse_boundary_from_content_type(const char* ct, size_t ct_len, char* boundary_out, size_t out_size);
