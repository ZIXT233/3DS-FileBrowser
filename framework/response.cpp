#include "response.hpp"

#include <cstdio>
#include <cstring>
#include <sys/socket.h>

static const char* status_message(int status) {
    if (status == 400) return "Bad Request";
    if (status == 413) return "Payload Too Large";
    if (status == 404) return "Not Found";
    if (status == 500) return "Internal Server Error";
    if (status == 302) return "Found";
    return "OK";
}

size_t build_response_header(char* buf, size_t buf_size, int status,
                             const char* content_type, size_t body_len) {
    return build_response_header_extra(buf, buf_size, status, content_type, body_len, nullptr);
}

size_t build_response_header_extra(char* buf, size_t buf_size, int status,
                                    const char* content_type, size_t body_len,
                                    const char* extra_header) {
    const char* status_msg = status_message(status);
    int n;
    if (extra_header && extra_header[0]) {
        n = snprintf(buf, buf_size,
            "HTTP/1.1 %d %s\r\n"
            "Content-Type: %s\r\n"
            "Content-Length: %zu\r\n"
            "%s"
            "Connection: close\r\n"
            "\r\n",
            status, status_msg, content_type, body_len, extra_header);
    } else {
        n = snprintf(buf, buf_size,
            "HTTP/1.1 %d %s\r\n"
            "Content-Type: %s\r\n"
            "Content-Length: %zu\r\n"
            "Connection: close\r\n"
            "\r\n",
            status, status_msg, content_type, body_len);
    }
    if (n <= 0 || (size_t)n >= buf_size) return 0;
    return (size_t)n;
}

size_t build_redirect_to_buffer(char* buf, size_t buf_size, int status, const char* location) {
    const char* status_msg = status_message(status);
    int n = snprintf(buf, buf_size,
        "HTTP/1.1 %d %s\r\n"
        "Location: %s\r\n"
        "Connection: close\r\n"
        "Content-Length: 0\r\n"
        "\r\n",
        status, status_msg, location);
    if (n <= 0 || (size_t)n >= buf_size) return 0;
    return (size_t)n;
}

size_t build_response_to_buffer(char* buf, size_t buf_size, int status,
                                const char* content_type,
                                const char* body, size_t body_len) {
    size_t header_len = build_response_header(buf, buf_size, status, content_type, body_len);
    if (header_len == 0) return 0;
    size_t total = header_len + body_len;
    if (total > buf_size) return 0;
    if (body && body_len > 0)
        memcpy(buf + header_len, body, body_len);
    return total;
}

void send_response(int client_fd, int status, const char* content_type,
                  const char* body, size_t body_len) {
    char buf[4096];
    size_t len = build_response_to_buffer(buf, sizeof(buf), status, content_type, body, body_len);
    if (len > 0){
        send(client_fd, buf, len, 0);
    }
}
