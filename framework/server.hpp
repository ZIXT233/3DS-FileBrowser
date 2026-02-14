#pragma once

#include <3ds.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <cstddef>

struct Router;

#define SOC_ALIGN 0x1000
#define SOC_BUFFERSIZE 0x100000

class HttpServer {
public:
    static bool init(int port);
    static void destroy();
    /** 设置路由表（由 main 在 init 之后、请求到来前调用，传入 app_router()） */
    static void set_router(Router* r);
    static struct sockaddr_in* get_addr();
    static bool is_running();
    /** 每帧调用：处理 Home 挂起恢复后网络重连（APT ONSUSPEND 时关闭 socket/SOC，ONRESTORE 后重连） */
    static void poll_suspend_resume(void);
    /** APT hook 在 ONSUSPEND 时调用（仅设 running=false 并 close server_fd） */
    static void on_apt_suspend(void);
    static void network_loop(void* arg);

    /** 获取 multipart 上传进度。upload_id 为空时返回任意一个正在上传的；非空时只返回该 id 对应的上传。 */
    static bool get_upload_progress(const char* upload_id, std::size_t* out_received, std::size_t* out_total);

    /** 每帧调用：用 citro2d 绘制上屏（黑底、地址、二维码、提示文字） */
    static void draw_top_screen(void);

private:
    static void teardown_network_after_suspend(void);
    static bool init_network_after_restore(void);
    static u32* socket_buffer;
    static int server_fd;
    static struct sockaddr_in server_addr;
    static Thread network_thread;
    static volatile bool running;
    static Router* router;
};
