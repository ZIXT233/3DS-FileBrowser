#include "server.hpp"
#include "app.hpp"
#include <3ds.h>
#include <citro3d.h>
#include <cstdarg>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>

static void fail_exit(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\nPress START to exit.\n");
    while (aptMainLoop()) {
        gspWaitForVBlank();
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
    }
    exit(1);
}

int main(int argc, char* argv[]) {
    int port = 8080;
    if (argc >= 2) port = atoi(argv[1]);
    osSetSpeedupEnable(true);

    if (!HttpServer::init(port)) {
        fail_exit("Failed to initialize HTTP server");
    }

    Result r = romfsInit();
    if (R_FAILED(r)) {
        printf("romfsInit failed: 0x%08lX\n", r);
    }

    app_register_routes();
    HttpServer::set_router(app_router());

    while (aptMainLoop()) {
        HttpServer::poll_suspend_resume();
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        HttpServer::draw_top_screen();
        C3D_FrameEnd(0);
        gfxFlushBuffers();
        gfxScreenSwapBuffers(GFX_BOTTOM, false);
        gspWaitForVBlank();
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        svcSleepThread(10000000);
    }

    HttpServer::destroy();
    romfsExit();
    return 0;
}
