#include "connection.hpp"
#include "request.hpp"
#include "response.hpp"
#include "router.hpp"
#include "utils.hpp"
#include "log.hpp"
#include "multipart_parser.h"

#include <3ds.h>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <malloc.h>

static void log_client(int client_fd, const char* prefix) {
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);
    if (getpeername(client_fd, (struct sockaddr*)&addr, &len) == 0) {
        LOG("%s %s", prefix, inet_ntoa(addr.sin_addr));
    } else {
        LOG("%s fd=%d", prefix, client_fd);
    }
}

static void set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0)
        fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

/** 从响应头首行 "HTTP/1.1 NNN ..." 解析状态码，解析失败返回 0 */
static int resp_status_from_buf(const char* buf, size_t len) {
    if (len < 12) return 0;
    const char* p = buf;
    if (p[0] == 'H' && p[1] == 'T' && p[2] == 'T' && p[3] == 'P' && p[4] == '/' && p[5] != '\0') {
        p = (const char*)memchr(p + 6, ' ', (size_t)(buf + len - (p + 6)));
        if (p && p + 1 < buf + len) return (int)atoi(p + 1);
    }
    return 0;
}

/* 3DS soc 对 4KB 页对齐缓冲可做高效 IPC/DMA，避免未对齐带来的性能惩罚 */
#define PAGE_ALIGN 4096

void connection_init(HttpConnection* c, int fd) {
    memset(c, 0, sizeof(*c));
    c->recv_buf = (char*)memalign(PAGE_ALIGN, CONN_RECV_BUF_SIZE);
    c->resp_buf = (char*)memalign(PAGE_ALIGN, CONN_RESP_BUF_SIZE);
    if (!c->recv_buf || !c->resp_buf) {
        free(c->recv_buf);
        free(c->resp_buf);
        c->recv_buf = nullptr;
        c->resp_buf = nullptr;
        close(fd);
        c->fd = -1;
        c->state = CONN_STATE_CLOSED;
        return;
    }
    c->fd = fd;
    c->state = CONN_STATE_READING;
    set_nonblocking(fd);
}

void connection_close(HttpConnection* c) {
    /* 若流式下载未发完就断连，也要触发一次 callback 让应用层 fclose 文件 */
    if (c->stream_body_cb) {
        size_t body_total = c->resp_header_len > 0 && c->resp_len > c->resp_header_len
            ? (c->resp_len - c->resp_header_len) : 0;
        size_t dummy = 0;
        c->stream_body_cb(c, body_total, c->resp_buf ? c->resp_buf : (char*) "", 1, &dummy);
        c->stream_body_cb = nullptr;
        c->user_ctx = nullptr;
    }
    if (c->transfer_done_cb) {
        c->transfer_done_cb(c->transfer_done_ctx);
        c->transfer_done_cb = nullptr;
        c->transfer_done_ctx = nullptr;
    }
    if (c->fd >= 0) {
        close(c->fd);
        c->fd = -1;
    }
    free(c->recv_buf);
    free(c->resp_buf);
    c->recv_buf = nullptr;
    c->resp_buf = nullptr;
    c->state = CONN_STATE_CLOSED;
}

static void process_request(HttpConnection* c, Router* router) {
    if (!c || c->recv_len == 0) return;
    Request req;
    int parsed = Request::parse(c->recv_buf, c->recv_len, 0, &req);
    if (parsed < 0) {
        if (parsed == -2) return;  /* 需要更多数据，继续接收 */
        LOG("parse failed fd=%d ret=%d", c->fd, parsed);
        c->resp_len = build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
            400, "text/plain", "", 0);
        c->state = CONN_STATE_SENDING;
        c->resp_sent = 0;
        return;
    }

    /* 统一用 method/path 做访问日志（保证 GET/POST/PUT/DELETE 等所有方法都会记录） */
    char method_buf[16] = {0};
    char path_buf[256] = {0};
    size_t mlen = req.method_len < 15 ? req.method_len : 15;
    size_t plen = req.path_len < 255 ? req.path_len : 255;
    if (req.method) memcpy(method_buf, req.method, mlen);
    if (req.path) memcpy(path_buf, req.path, plen);

    ssize_t content_len = req.get_content_length();
    if (content_len > 0 && (size_t)req.body_len < (size_t)content_len) {
        size_t ct_len = 0;
        const char* ct = req.get_header("Content-Type", &ct_len);
        if (!ct || !is_multipart_content_type(ct, ct_len)) {
            /* 非 multipart 时 body 未收齐则等待下次 recv，不响应 */
            return;
        }
        /* multipart 上传为流式接收，不要求 body 一次进 recv_buf，不在此处 413 */
    }

    if (!router) {
        c->resp_len = build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
            503, "text/plain", "Service Unavailable", 16);
        c->resp_header_len = 0;
        c->state = CONN_STATE_SENDING;
        c->resp_sent = 0;
        LOG("%s %s -> 503", method_buf, path_buf);
        return;
    }
    PathParams path_params;
    RouteHandler handler = router->match_route(req.method, req.method_len,
        req.path_only, req.path_only_len, &path_params);
    if (!handler && router->default_handler)
        handler = router->default_handler;
    if (handler) {
        handler(&req, c, &path_params);
        if (c->resp_len == 0 && c->state != CONN_STATE_READING_MULTIPART && c->state != CONN_STATE_WAITING_WORKER) {
            LOG("%s %s -> (closed)", method_buf, path_buf);
            connection_close(c);
            return;
        }
        if (c->state == CONN_STATE_READING_MULTIPART) {
            LOG("%s %s -> (multipart)", method_buf, path_buf);
            return;
        }
        if (c->state == CONN_STATE_WAITING_WORKER) {
            LOG("%s %s -> (waiting worker)", method_buf, path_buf);
            return;
        }
    } else {
        c->resp_len = build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
            404, "text/plain", "Not Found", 9);
        c->resp_header_len = 0;
    }
    c->state = CONN_STATE_SENDING;
    c->resp_sent = 0;

    int status = resp_status_from_buf(c->resp_buf, c->resp_len);
    if (status == 0) status = 200;
    LOG("%s %s -> %d (%zu bytes)", method_buf, path_buf, status, c->resp_len);
}

void connection_handle_io(HttpConnection* c, int revents, Router* router) {
    if (!c || c->state == CONN_STATE_CLOSED || c->fd < 0) return;
    if (!c->recv_buf || !c->resp_buf) return;

    if (c->state == CONN_STATE_READING_MULTIPART) {
        if (!(revents & (POLLIN | POLLPRI))) return;
        if (revents & (POLLERR | POLLHUP)) {
            if (c->multipart_abort_cb) {
                c->multipart_abort_cb(c);
                c->multipart_abort_cb = nullptr;
            }
            multipart_parser* mp = (multipart_parser*)c->multipart_parser_ptr;
            if (mp) { multipart_parser_free(mp); c->multipart_parser_ptr = nullptr; }
            connection_close(c);
            return;
        }
        multipart_parser* mp = (multipart_parser*)c->multipart_parser_ptr;
        if (!mp || !c->multipart_done_cb) {
            connection_close(c);
            return;
        }
        /* 尽量一次 poll 把内核接收缓冲排空，减少 syscall/回调次数，提高吞吐 */
        for (;;) {
            if (c->multipart_body_received >= c->multipart_body_total) break;
            size_t remain = c->multipart_body_total - c->multipart_body_received;
            size_t want = remain < CONN_RECV_BUF_SIZE ? remain : CONN_RECV_BUF_SIZE;
            ssize_t n = recv(c->fd, c->recv_buf, want, 0);
            if (n <= 0) {
                if (n == 0) {
                    /* 对端关闭连接（如用户取消上传），按中断清理并释放 busy */
                    if (c->multipart_abort_cb) {
                        c->multipart_abort_cb(c);
                        c->multipart_abort_cb = nullptr;
                    }
                    multipart_parser_free(mp);
                    c->multipart_parser_ptr = nullptr;
                    connection_close(c);
                    return;
                }
                if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                if (c->multipart_abort_cb) {
                    c->multipart_abort_cb(c);
                    c->multipart_abort_cb = nullptr;
                }
                multipart_parser_free(mp);
                c->multipart_parser_ptr = nullptr;
                connection_close(c);
                return;
            }
            size_t chunk = (size_t)n;
            multipart_parser_execute(mp, c->recv_buf, chunk);
            c->multipart_body_received += chunk;
        }
        if (c->multipart_body_received >= c->multipart_body_total) {
            multipart_parser_free(mp);
            c->multipart_parser_ptr = nullptr;
            c->multipart_done_cb(c);
            c->multipart_done_cb = nullptr;
            if (c->transfer_done_cb) {
                c->transfer_done_cb(c->transfer_done_ctx);
                c->transfer_done_cb = nullptr;
                c->transfer_done_ctx = nullptr;
            }
            c->state = CONN_STATE_SENDING;
            c->resp_sent = 0;
        }
        return;
    }

    if (c->state == CONN_STATE_READING) {
        if (!(revents & (POLLIN | POLLPRI))) return;
        if (revents & (POLLERR | POLLHUP)) {
            connection_close(c);
            return;
        }
        ssize_t n = recv(c->fd, c->recv_buf + c->recv_len,
            CONN_RECV_BUF_SIZE - c->recv_len - 1, 0);
        if (n <= 0) {
            if (n == 0 || errno == EAGAIN || errno == EWOULDBLOCK) return;
            connection_close(c);
            return;
        }
        c->recv_len += (size_t)n;
        c->recv_buf[c->recv_len] = '\0';
        /* 先尝试解析并让 handler 进入流式模式（multipart 上传会在此切到 READING_MULTIPART） */
        process_request(c, router);
        if (c->state == CONN_STATE_READING_MULTIPART) {
            /* 上传进入流式接收后，复用 recv_buf 接收后续 body chunk */
            c->recv_len = 0;
            return;
        }
        /* 若缓冲已满仍未能完成解析，说明 header 过大或请求不受支持 */
        if (c->recv_len >= CONN_RECV_BUF_SIZE - 1) {
            c->resp_len = build_response_to_buffer(c->resp_buf, CONN_RESP_BUF_SIZE,
                400, "text/plain", "Request header too large", 24);
            c->state = CONN_STATE_SENDING;
            c->resp_sent = 0;
            return;
        }
        return;
    }

    if (c->state == CONN_STATE_SENDING) {
        if (!(revents & (POLLOUT | POLLERR | POLLHUP | POLLIN))) return;
        if (revents & (POLLERR | POLLHUP)) {
            connection_close(c);
            return;
        }
        /* 对端关闭时部分平台不会立即报 POLLHUP，需主动 recv：读到 0 即表示对端已关闭（用户取消下载） */
        if (revents & POLLIN) {
            for (;;) {
                ssize_t r = recv(c->fd, c->recv_buf, CONN_RECV_BUF_SIZE, 0);
                if (r == 0) {
                    connection_close(c);
                    return;
                }
                if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
                if (r < 0) { connection_close(c); return; }
            }
        }
        /* 批次化发送：每轮最多 MAX_CHUNKS_PER_LOOP 次发送，与 ftpd 一致，避免 3DS 上忙等饿死 soc:u。
         * 注意：send 在 3DS 上每次通常只吃 8KB 左右，这里在“同一个 chunk” 内部用内层循环把这一块尽量发完，
         * 避免每 8KB 都重新走一遍大循环的 header/body 计算。 */
        int chunks_this_loop = 0;
        while (chunks_this_loop < MAX_CHUNKS_PER_LOOP && c->resp_sent < c->resp_len) {
            const char* buf;
            size_t to_send;
            if (c->resp_header_len > 0 && c->resp_sent >= c->resp_header_len) {
                if (c->stream_pending_len > 0) {
                    to_send = c->stream_pending_len;
                    buf = c->resp_buf + c->stream_pending_off;
                } else {
                    if (!c->stream_body_cb) {
                        connection_close(c);
                        return;
                    }
                    size_t body_off = c->resp_sent - c->resp_header_len;
                    size_t remain = c->resp_len - c->resp_sent;
                    size_t chunk = remain < CONN_CHUNK_SIZE ? remain : CONN_CHUNK_SIZE;
                    if (chunk > CONN_RESP_BUF_SIZE) chunk = CONN_RESP_BUF_SIZE;
                    if (chunk == 0) break;
                    size_t written = 0;
                    c->stream_body_cb(c, body_off, c->resp_buf, chunk, &written);
                    if (written > chunk) written = chunk;
                    if (written == 0) {
                        c->resp_sent = c->resp_len;
                        break;
                    }
                    chunks_this_loop++;
                    c->stream_pending_off = 0;
                    c->stream_pending_len = written;
                    to_send = written;
                    buf = c->resp_buf;
                }
            } else if (c->resp_header_len > 0 && c->resp_sent < c->resp_header_len) {
                buf = c->resp_buf + c->resp_sent;
                to_send = c->resp_header_len - c->resp_sent;
            } else {
                if (c->resp_sent >= CONN_RESP_BUF_SIZE || c->resp_sent >= c->resp_len) return;
                buf = c->resp_buf + c->resp_sent;
                to_send = c->resp_len - c->resp_sent;
                if (to_send > CONN_RESP_BUF_SIZE - c->resp_sent) to_send = CONN_RESP_BUF_SIZE - c->resp_sent;
            }
            /* 内层循环：在同一块（chunk）内尽量多次 send，直到该块发完或内核返回 EAGAIN。
             * 这样 send 每次只吞 8KB 时，也能在一次唤醒里把这 64KB chunk 尽量吃完。 */
            while (to_send > 0) {
                ssize_t n = send(c->fd, buf, to_send, 0);
                if (n <= 0) {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) return;
                    connection_close(c);
                    return;
                }
                c->resp_sent += (size_t)n;
                if (c->stream_pending_len > 0) {
                    c->stream_pending_off += (size_t)n;
                    c->stream_pending_len -= (size_t)n;
                    /* 当前 chunk 已经全部发完：跳出内层循环，让外层 while 决定是否读取下一块 */
                    if (c->stream_pending_len == 0)
                        break;
                }
                if ((size_t)n >= to_send) {
                    /* header 或非 streaming body，或者刚好把这段发完 */
                    break;
                }
                buf += n;
                to_send -= (size_t)n;
            }
        }
        if (c->resp_sent >= c->resp_len) {
            /* 流式 body 发完后再调一次 callback(offset=body_len)，让应用层 fclose 文件，避免句柄泄漏（编辑保存时 unlink 失败） */
            if (c->stream_body_cb) {
                size_t body_total = c->resp_len - c->resp_header_len;
                size_t dummy = 0;
                c->stream_body_cb(c, body_total, c->resp_buf, 1, &dummy);
            }
            if (c->transfer_done_cb) {
                c->transfer_done_cb(c->transfer_done_ctx);
                c->transfer_done_cb = nullptr;
                c->transfer_done_ctx = nullptr;
            }
            c->stream_body_cb = nullptr;
            c->user_ctx = nullptr;
            c->stream_pending_len = 0;
            c->stream_pending_off = 0;
            shutdown(c->fd, SHUT_WR);
            c->state = CONN_STATE_CLOSING;
        }
        return;
    }

    /* 已发完并 shutdown(SHUT_WR)，等待对端关闭：drain 收缓冲直到 recv=0 再 close */
    if (c->state == CONN_STATE_CLOSING) {
        if (!(revents & (POLLIN | POLLPRI | POLLERR | POLLHUP))) return;
        if (revents & (POLLERR | POLLHUP)) {
            connection_close(c);
            return;
        }
        for (;;) {
            ssize_t n = recv(c->fd, c->recv_buf, CONN_RECV_BUF_SIZE, 0);
            if (n > 0) continue;  /* 丢弃客户端可能发来的剩余数据 */
            if (n == 0) {
                connection_close(c);
                return;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) return;
            connection_close(c);
            return;
        }
    }
}

int connection_poll(struct pollfd* pfds, int* pfd_to_conn, int max_pfds,
                    HttpConnection* conns, int conn_count, int listen_fd) {
    int n = 0;
    pfds[n].fd = listen_fd;
    pfds[n].events = POLLIN;
    pfds[n].revents = 0;
    if (pfd_to_conn) pfd_to_conn[n] = -1;
    n++;
    for (int i = 0; i < conn_count && n < max_pfds; i++) {
        if (conns[i].fd < 0 || conns[i].state == CONN_STATE_CLOSED) continue;
        if (conns[i].state == CONN_STATE_WAITING_WORKER) continue;
        pfds[n].fd = conns[i].fd;
        pfds[n].events = POLLIN | POLLPRI;
        if (conns[i].state == CONN_STATE_SENDING)
            pfds[n].events |= POLLOUT;
        /* READING_MULTIPART 也需要 POLLIN */
        pfds[n].revents = 0;
        if (pfd_to_conn) pfd_to_conn[n] = i;
        n++;
    }
    return n;
}

void handle_connection(int client_fd, Router* router) {
    log_client(client_fd, "conn from");

    HttpConnection c;
    connection_init(&c, client_fd);
    while (c.state != CONN_STATE_CLOSED && c.fd >= 0) {
        struct pollfd pfd = { c.fd, POLLIN | POLLPRI, 0 };
        if (c.state == CONN_STATE_SENDING) pfd.events |= POLLOUT;
        int rc = poll(&pfd, 1, 5000);
        if (rc <= 0) break;
        connection_handle_io(&c, pfd.revents, router);
    }
    /* 若因超时/错误退出时仍在 SENDING，先 shutdown 尽量刷完发送缓冲再 close，避免 RST */
    if (c.fd >= 0 && c.state == CONN_STATE_SENDING)
        shutdown(c.fd, SHUT_WR);
    connection_close(&c);
}
