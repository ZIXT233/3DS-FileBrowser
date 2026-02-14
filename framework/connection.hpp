#pragma once

#include <poll.h>
#include <cstddef>

struct HttpConnection;
struct Router;

#define MAX_CONNECTIONS 8
/* 对齐 ftpd(3DS)：XFER=64KB；recv 64KB */
#define CONN_RECV_BUF_SIZE 65536
#define CONN_RESP_BUF_SIZE 65536
#define CONN_STATE_READING  0
#define CONN_STATE_SENDING  1
#define CONN_STATE_CLOSED   2
#define CONN_STATE_READING_MULTIPART 3
#define CONN_STATE_CLOSING  4  /* 已发完，shutdown(SHUT_WR) 后等待对端关闭再 close */
#define CONN_STATE_WAITING_WORKER 5  /* 等待工作线程完成复制/移动/重命名，完成后由 worker 置为 SENDING */
/* 流式下发时每次从文件读的块大小；对齐 ftpd(3DS) XFER=64KB */
#define CONN_CHUNK_SIZE 65536
/* 单连接每次 poll 最多发送字节数；与 CHUNK 一致 */
#define CONN_SEND_QUOTA_PER_POLL 65536
/* 每次 handle_io 最多发送块数，与 ftpd 一致：主动让步，避免 3DS 上饿死 soc:u（协同式调度） */
#define MAX_CHUNKS_PER_LOOP 10

/** 流式 body 回调：按需生成一段 body 写入 buf，*out_len 为实际写入长度；可使用 c->user_ctx 传递上下文 */
typedef void (*StreamBodyCallback)(struct HttpConnection* c, size_t body_offset, char* buf, size_t buf_size, size_t* out_len);

/** multipart 收完 body 后的收尾回调，由应用层构建响应到 c->resp_buf 等 */
typedef void (*MultipartDoneCallback)(struct HttpConnection* c);
/** multipart 上传被中断（连接关闭/错误）时的清理回调，由应用层关闭文件、删除半成品、释放 user_ctx */
typedef void (*MultipartAbortCallback)(struct HttpConnection* c);

struct HttpConnection {
    int fd;
    int state;
    /** 4KB 页对齐堆缓冲，供 3DS soc 高效 IPC/DMA；connection_init 分配、connection_close 释放 */
    char* recv_buf;
    size_t recv_len;
    char* resp_buf;
    size_t resp_len;
    size_t resp_sent;
    size_t resp_header_len;
    /** 非空时表示 body 分块发送，由回调按 body_offset 填充 buf */
    StreamBodyCallback stream_body_cb;
    /** 供 stream_body_cb 或 handler 使用的上下文（如 FILE*），框架不解析，由应用层管理生命周期 */
    void* user_ctx;
    /** 流式 body：resp_buf 中尚未发送的字节数；0 表示需调 stream_body_cb 读下一块 */
    size_t stream_pending_len;
    /** 流式 body：未发数据在 resp_buf 中的起始偏移（发完当前块后归零） */
    size_t stream_pending_off;

    /** 仅当 state == CONN_STATE_READING_MULTIPART 时有效 */
    void* multipart_parser_ptr;
    size_t multipart_body_total;
    size_t multipart_body_received;
    MultipartDoneCallback multipart_done_cb;
    /** 上传中断时调用，用于关闭文件、删除半成品、释放 user_ctx；可选 */
    MultipartAbortCallback multipart_abort_cb;

    /** 可选：多路同时上传时用于区分，由应用层在进入 multipart 前设置 */
    char upload_id[48];

    /** 传输（上传/下载）结束时由框架调用，用于释放“同一时刻仅允许一个传输”的占用；应用层在开始传输前设置 */
    void (*transfer_done_cb)(void*);
    void* transfer_done_ctx;
};

void connection_init(HttpConnection* c, int fd);
void connection_close(HttpConnection* c);
int connection_poll(struct pollfd* pfds, int* pfd_to_conn, int max_pfds,
                    HttpConnection* conns, int conn_count, int listen_fd);
/** router 由 Server 传入，可为 nullptr（返回 503） */
void connection_handle_io(HttpConnection* c, int revents, struct Router* router);

void handle_connection(int client_fd, struct Router* router);
