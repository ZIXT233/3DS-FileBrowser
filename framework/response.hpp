#pragma once

#include <cstddef>

void send_response(int client_fd, int status, const char* content_type,
                  const char* body, size_t body_len);

size_t build_response_to_buffer(char* buf, size_t buf_size, int status,
                                const char* content_type,
                                const char* body, size_t body_len);

size_t build_response_header(char* buf, size_t buf_size, int status,
                             const char* content_type, size_t body_len);

/** 在标准头后追加一行 extra_header（需含 \\r\\n），可为 nullptr */
size_t build_response_header_extra(char* buf, size_t buf_size, int status,
                                   const char* content_type, size_t body_len,
                                   const char* extra_header);

/** 重定向响应，无 body；location 为完整或相对 URL */
size_t build_redirect_to_buffer(char* buf, size_t buf_size, int status, const char* location);
