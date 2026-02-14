#include "server.hpp"
#include "connection.hpp"
#include "log.hpp"

#include <3ds.h>
#include <3ds/services/soc.h>
#include <citro2d.h>
#include <citro3d.h>
#include <stdio.h>
#include <errno.h>
#include <malloc.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>

extern "C" {
#include "qrcode.h"
}

/* 上屏：citro2d 绘制（黑底 + 地址 + 二维码 + 提示）；下屏：日志控制台 */
static PrintConsole s_bottomConsole;

/* citro2d 上屏渲染目标与 URL 缓存 */
static C3D_RenderTarget* s_topTarget = nullptr;
static C2D_TextBuf s_textBuf = nullptr;
static char s_urlBuf[80] = "";
static bool s_topScreenReady = false;

/* 上屏尺寸（C2D 场景：横 400、竖 240） */
static const float TOP_W = 400.0f, TOP_H = 240.0f;
static const u32 CLR_BG = C2D_Color32(218, 198, 158, 255);  /* 米黄色 */
static const u32 CLR_BLACK = C2D_Color32(0, 0, 0, 255);
static const u32 CLR_TEXT = C2D_Color32(80, 55, 40, 255);   /* 主文字 深棕 */
static const u32 CLR_MUTED = C2D_Color32(100, 75, 55, 255); /* 次要文字 深棕略淡 */

/* 上屏布局：顶边距、浏览器提示、地址、间距、二维码、间距、扫码提示 */
static const float MARGIN_TOP = 6.0f;
static const float LABEL_SCALE = 0.46f;  /* 英中双语提示字号 */
static const float GAP_AFTER_LABEL = 2.0f;
static const float ADDR_SCALE = 0.58f;
static const float GAP_AFTER_ADDR = 18.0f;  /* 地址与二维码间隔一行 */
static const float QR_PX_PER_MOD = 4.0f;
static const float GAP_AFTER_QR = 5.0f;
static const float HINT_SCALE = 0.48f;
static const float MARGIN_BOTTOM = 6.0f;   /* 底边距，用于退出提示 */
static const float EXIT_SCALE = 0.44f;     /* 按START退出 字号 */

/* 用 C2D 绘制上屏：榻榻米底、双语提示、地址、二维码、双语扫码提示 */
void HttpServer::draw_top_screen(void) {
    if (!s_topTarget || !s_topScreenReady) return;

    C2D_SceneBegin(s_topTarget);
    C2D_TargetClear(s_topTarget, CLR_BG);

    C2D_Text browserLabel, addressText, hintText, exitText;
    float hLabel = 0, hAddr = 0, hHint = 0, hExit = 0;
    const uint8_t qr_version = 3;
    const unsigned qr_modules = 29;
    const float qr_pix = (float)qr_modules * QR_PX_PER_MOD;

    C2D_TextBufClear(s_textBuf);
    C2D_TextParse(&browserLabel, s_textBuf, "Enter this address in browser / \xE5\x9C\xA8\xE6\xB5\x8F\xE8\xA7\x88\xE5\x99\xA8\xE8\xBE\x93\xE5\x85\xA5\xE6\xAD\xA4\xE5\x9C\xB0\xE5\x9D\x80");
    C2D_TextGetDimensions(&browserLabel, LABEL_SCALE, LABEL_SCALE, nullptr, &hLabel);

    float y = MARGIN_TOP;
    C2D_DrawText(&browserLabel, C2D_AlignCenter | C2D_WithColor,
                 TOP_W / 2.0f, y, 0.0f, LABEL_SCALE, LABEL_SCALE, CLR_MUTED);
    y += hLabel + GAP_AFTER_LABEL;

    C2D_TextParse(&addressText, s_textBuf, s_urlBuf);
    C2D_TextGetDimensions(&addressText, ADDR_SCALE, ADDR_SCALE, nullptr, &hAddr);
    C2D_DrawText(&addressText, C2D_AlignCenter | C2D_WithColor,
                 TOP_W / 2.0f, y, 0.0f, ADDR_SCALE, ADDR_SCALE, CLR_TEXT);
    y += hAddr + GAP_AFTER_ADDR;

    float qr_x = (TOP_W - qr_pix) / 2.0f;
    float qr_y = y;

    uint16_t buf_size = qrcode_getBufferSize(qr_version);
    uint8_t* qr_buf = (uint8_t*)malloc(buf_size);
    if (qr_buf) {
        QRCode qrcode;
        if (qrcode_initText(&qrcode, qr_buf, qr_version, ECC_LOW, s_urlBuf) == 0) {
            for (unsigned my = 0; my < qr_modules; my++) {
                for (unsigned mx = 0; mx < qr_modules; mx++) {
                    if (!qrcode_getModule(&qrcode, (uint8_t)mx, (uint8_t)my)) continue;
                    float rx = qr_x + (float)mx * QR_PX_PER_MOD;
                    float ry = qr_y + (float)my * QR_PX_PER_MOD;
                    C2D_DrawRectSolid(rx, ry, 0.0f, QR_PX_PER_MOD, QR_PX_PER_MOD, CLR_BLACK);
                }
            }
        }
        free(qr_buf);
    }

    y = qr_y + qr_pix + GAP_AFTER_QR;
    C2D_TextParse(&hintText, s_textBuf, "Or scan to open / \xE6\x88\x96\xE6\x89\xAB\xE7\xA0\x81\xE6\x89\x93\xE5\xBC\x80");
    C2D_TextGetDimensions(&hintText, HINT_SCALE, HINT_SCALE, nullptr, &hHint);
    C2D_DrawText(&hintText, C2D_AlignCenter | C2D_WithColor,
                 TOP_W / 2.0f, y, 0.0f, HINT_SCALE, HINT_SCALE, CLR_MUTED);

    /* 上屏最下方：按 START 退出 */
    C2D_TextParse(&exitText, s_textBuf, "Press START to exit / \xE6\x8C\x89START\xE9\x80\x80\xE5\x87\xBA");
    C2D_TextGetDimensions(&exitText, EXIT_SCALE, EXIT_SCALE, nullptr, &hExit);
    float exit_y = TOP_H - MARGIN_BOTTOM - hExit;
    C2D_DrawText(&exitText, C2D_AlignCenter | C2D_WithColor,
                 TOP_W / 2.0f, exit_y, 0.0f, EXIT_SCALE, EXIT_SCALE, CLR_MUTED);

    C2D_Flush();
}

/* 无传输时 poll 超时；单位 ms */
#define POLL_TIMEOUT_MS 100

/* Home 挂起/恢复：ONSUSPEND 时关闭 socket 并设 s_suspended，主循环里 teardown 后设 s_need_reinit；恢复后重连 */
static int s_port = 80;
static aptHookCookie s_aptHookCookie;
static volatile bool s_suspended = false;
static volatile bool s_need_reinit = false;

static void handleAPTHook(APT_HookType type, void* param) {
    (void)param;
    if (type == APTHOOK_ONSUSPEND)
        HttpServer::on_apt_suspend();
}

u32* HttpServer::socket_buffer = nullptr;
int HttpServer::server_fd = -1;
struct sockaddr_in HttpServer::server_addr = {};
Thread HttpServer::network_thread = nullptr;
volatile bool HttpServer::running = false;
Router* HttpServer::router = nullptr;

void HttpServer::set_router(Router* r) {
    router = r;
}

static HttpConnection s_connections[MAX_CONNECTIONS];
static int s_conn_count = 0;

static int find_free_slot(void) {
    for (int i = 0; i < MAX_CONNECTIONS; i++) {
        if (s_connections[i].fd < 0 || s_connections[i].state == CONN_STATE_CLOSED)
            return i;
    }
    return -1;
}

static void network_loop_entry(void* arg) {
    HttpServer::network_loop(arg);
}

static void accept_new_connection(int listen_fd) {
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    int client_fd = accept(listen_fd, (struct sockaddr*)&client_addr, &client_len);
    if (client_fd < 0) return;

    /* 对齐 ftpd(3DS)：SOCK_BUFFERSIZE=32KB */
    {
        int sz = 65536;
        setsockopt(client_fd, SOL_SOCKET, SO_RCVBUF, &sz, sizeof(sz));
        setsockopt(client_fd, SOL_SOCKET, SO_SNDBUF, &sz, sizeof(sz));
    }
    /* 禁用 Nagle，降低小包与流式下载首包延迟 */
    {
        int one = 1;
        setsockopt(client_fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    }

    int slot = find_free_slot();
    if (slot < 0) {
        LOG("max connections reached, closing fd=%d", client_fd);
        close(client_fd);
        return;
    }

    connection_init(&s_connections[slot], client_fd);
    if (slot >= s_conn_count) s_conn_count = slot + 1;
    LOG("accept %s fd=%d slot=%d", inet_ntoa(client_addr.sin_addr), client_fd, slot);
}

void HttpServer::network_loop(void* arg) {
    (void)arg;
    struct pollfd pfds[MAX_CONNECTIONS + 1];
    int pfd_to_conn[MAX_CONNECTIONS + 1];

    while (running) {
        int n = connection_poll(pfds, pfd_to_conn, MAX_CONNECTIONS + 1,
                                s_connections, s_conn_count, server_fd);
        if (n <= 0) continue;

        int timeout_ms = POLL_TIMEOUT_MS;
        int rc = poll(pfds, (nfds_t)n, timeout_ms);
        if (rc < 0) {
            if (errno == EINTR) continue;
            if (running) LOG_ALWAYS("poll error: %s (%d)", strerror(errno), errno);
            continue;
        }
        if (rc == 0) continue;

        if (pfds[0].revents & POLLIN)
            accept_new_connection(HttpServer::server_fd);

        for (int i = 1; i < n; i++) {
            int idx = pfd_to_conn[i];
            if (pfds[i].revents && idx >= 0 && idx < MAX_CONNECTIONS)
                connection_handle_io(&s_connections[idx], pfds[i].revents, HttpServer::router);
        }
    }
}

bool HttpServer::get_upload_progress(const char* upload_id, std::size_t* out_received, std::size_t* out_total) {
    if (!out_received || !out_total) return false;
    int want_id = (upload_id && upload_id[0] != '\0');
    for (int i = 0; i < s_conn_count; i++) {
        if (s_connections[i].fd < 0) continue;
        if (s_connections[i].state != CONN_STATE_READING_MULTIPART) continue;
        if (want_id && strcmp(s_connections[i].upload_id, upload_id) != 0) continue;
        *out_received = s_connections[i].multipart_body_received;
        *out_total = s_connections[i].multipart_body_total;
        return true;
    }
    return false;
}

bool HttpServer::init(int port) {
    s_port = port;
    hidInit();
    gfxInitDefault();
    gfxSetDoubleBuffering(GFX_TOP, false);
    gfxSetDoubleBuffering(GFX_BOTTOM, false);
    /* 仅初始化下屏控制台（日志）；上屏用 citro2d 绘制 */
    consoleInit(GFX_BOTTOM, &s_bottomConsole);
    consoleSelect(&s_bottomConsole);
    fsInit();

    if (C3D_Init(C3D_DEFAULT_CMDBUF_SIZE) && C2D_Init(C2D_DEFAULT_MAX_OBJECTS)) {
        C2D_Prepare();
        s_topTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
        s_textBuf = C2D_TextBufNew(256);
    }

    memset(s_connections, 0, sizeof(s_connections));
    for (int i = 0; i < MAX_CONNECTIONS; i++)
        s_connections[i].fd = -1;
    s_conn_count = 0;

    socket_buffer = (u32*)memalign(SOC_ALIGN, SOC_BUFFERSIZE);
    if (!socket_buffer) {
        LOG_ALWAYS("Socket buffer allocation failed");
        return false;
    }

    Result ndm_res = ndmuInit();
    if (R_FAILED(ndm_res)) {
        LOG_ALWAYS("ndmuInit failed: 0x%08lX", ndm_res);
        free(socket_buffer);
        return false;
    }

    if (R_FAILED(NDMU_EnterExclusiveState(NDM_EXCLUSIVE_STATE_INFRASTRUCTURE))) {
        LOG_ALWAYS("NDMU_EnterExclusiveState failed");
        ndmuExit();
        free(socket_buffer);
        return false;
    }
    NDMU_LockState();

    int ret = socInit(socket_buffer, SOC_BUFFERSIZE);
    if (ret != 0) {
        LOG_ALWAYS("socInit failed: 0x%08X", (unsigned)ret);
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        ndmuExit();
        free(socket_buffer);
        return false;
    }

    server_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (server_fd < 0) {
        LOG_ALWAYS("socket failed: %s (%d)", strerror(errno), errno);
        socExit();
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        ndmuExit();
        free(socket_buffer);
        return false;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((u16)port);
    server_addr.sin_addr.s_addr = gethostid();

    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) != 0) {
        LOG_ALWAYS("bind failed: %s (%d)", strerror(errno), errno);
        close(server_fd);
        socExit();
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        ndmuExit();
        free(socket_buffer);
        return false;
    }

    if (listen(server_fd, 5) != 0) {
        LOG_ALWAYS("listen failed: %s (%d)", strerror(errno), errno);
        close(server_fd);
        socExit();
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        ndmuExit();
        free(socket_buffer);
        return false;
    }

    running = true;
    LOG_ALWAYS("listening on %s:%d (poll multiplexing)", inet_ntoa(server_addr.sin_addr), port);

    /* 上屏显示用：缓存当前地址，供每帧 draw_top_screen 绘制 */
    (void)snprintf(s_urlBuf, sizeof(s_urlBuf), (port == 80) ? "http://%s/" : "http://%s:%d/",
        inet_ntoa(server_addr.sin_addr), port);
    s_topScreenReady = (s_topTarget != nullptr && s_textBuf != nullptr);

    /* 网络线程：1MB 栈；优先级 0x19（数值越小越高，主线程多为 0x18，略低一档以多拿时间片） */
    network_thread = threadCreate(
        network_loop_entry,
        nullptr, 0x100000, 0x19, -2, false
    );
    if (!network_thread) {
        LOG_ALWAYS("Failed to create network thread");
        running = false;
        close(server_fd);
        socExit();
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        ndmuExit();
        free(socket_buffer);
        return false;
    }

    aptHook(&s_aptHookCookie, handleAPTHook, nullptr);
    return true;
}

void HttpServer::destroy() {
    LOG_ALWAYS("shutting down");
    aptUnhook(&s_aptHookCookie);
    running = false;
    if (server_fd >= 0) {
        shutdown(server_fd, SHUT_RDWR);
        close(server_fd);
        server_fd = -1;
    }
    if (network_thread) {
        threadJoin(network_thread, U64_MAX);
        threadFree(network_thread);
        network_thread = nullptr;
    }
    for (int i = 0; i < MAX_CONNECTIONS; i++)
        connection_close(&s_connections[i]);
    NDMU_UnlockState();
    NDMU_LeaveExclusiveState();
    ndmuExit();
    socExit();
    if (socket_buffer) {
        free(socket_buffer);
        socket_buffer = nullptr;
    }
    s_topScreenReady = false;
    if (s_textBuf) {
        C2D_TextBufDelete(s_textBuf);
        s_textBuf = nullptr;
    }
    s_topTarget = nullptr;
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    hidExit();
}

struct sockaddr_in* HttpServer::get_addr() {
    return &server_addr;
}

bool HttpServer::is_running() {
    return running;
}

void HttpServer::on_apt_suspend(void) {
    running = false;
    if (server_fd >= 0) {
        shutdown(server_fd, SHUT_RDWR);
        close(server_fd);
        server_fd = -1;
    }
    s_suspended = true;
}

void HttpServer::teardown_network_after_suspend(void) {
    if (network_thread) {
        threadJoin(network_thread, U64_MAX);
        threadFree(network_thread);
        network_thread = nullptr;
    }
    for (int i = 0; i < MAX_CONNECTIONS; i++)
        connection_close(&s_connections[i]);
    s_conn_count = 0;
    NDMU_UnlockState();
    NDMU_LeaveExclusiveState();
    socExit();
    if (socket_buffer) {
        free(socket_buffer);
        socket_buffer = nullptr;
    }
    server_fd = -1;
}

bool HttpServer::init_network_after_restore(void) {
    socket_buffer = (u32*)memalign(SOC_ALIGN, SOC_BUFFERSIZE);
    if (!socket_buffer) return false;
    if (R_FAILED(NDMU_EnterExclusiveState(NDM_EXCLUSIVE_STATE_INFRASTRUCTURE))) {
        free(socket_buffer);
        socket_buffer = nullptr;
        return false;
    }
    NDMU_LockState();
    if (socInit(socket_buffer, SOC_BUFFERSIZE) != 0) {
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        free(socket_buffer);
        socket_buffer = nullptr;
        return false;
    }
    server_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (server_fd < 0) {
        socExit();
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        free(socket_buffer);
        socket_buffer = nullptr;
        return false;
    }
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((u16)s_port);
    server_addr.sin_addr.s_addr = gethostid();
    if (bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) != 0) {
        close(server_fd);
        server_fd = -1;
        socExit();
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        free(socket_buffer);
        socket_buffer = nullptr;
        return false;
    }
    if (listen(server_fd, 5) != 0) {
        close(server_fd);
        server_fd = -1;
        socExit();
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        free(socket_buffer);
        socket_buffer = nullptr;
        return false;
    }
    running = true;
    (void)snprintf(s_urlBuf, sizeof(s_urlBuf), (s_port == 80) ? "http://%s/" : "http://%s:%d/",
        inet_ntoa(server_addr.sin_addr), s_port);
    LOG_ALWAYS("listening again on %s:%d (after resume)", inet_ntoa(server_addr.sin_addr), s_port);
    network_thread = threadCreate(network_loop_entry, nullptr, 0x100000, 0x19, -2, false);
    if (!network_thread) {
        running = false;
        close(server_fd);
        server_fd = -1;
        socExit();
        NDMU_UnlockState();
        NDMU_LeaveExclusiveState();
        free(socket_buffer);
        socket_buffer = nullptr;
        return false;
    }
    return true;
}

void HttpServer::poll_suspend_resume(void) {
    if (s_suspended) {
        teardown_network_after_suspend();
        s_suspended = false;
        s_need_reinit = true;
    }
    if (s_need_reinit) {
        if (init_network_after_restore())
            s_need_reinit = false;
    }
}
