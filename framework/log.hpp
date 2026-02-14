#pragma once

#include <stdio.h>
#include <stdarg.h>

/* Framework layer: [httpd] prefix (enable with -DDEBUG_HTTPD) */
#ifdef DEBUG_HTTPD
#define LOG(fmt, ...) printf("[httpd] " fmt "\n", ##__VA_ARGS__)
#define LOG_ALWAYS(fmt, ...) printf("[httpd] " fmt "\n", ##__VA_ARGS__)
#else
#define LOG(fmt, ...) ((void)0)
#define LOG_ALWAYS(fmt, ...) ((void)0)
#endif

/* App layer: [app] prefix (ASCII only) */
#ifdef DEBUG_HTTPD
#define LOG_APP(fmt, ...) printf("[app] " fmt "\n", ##__VA_ARGS__)
#else
#define LOG_APP(fmt, ...) ((void)0)
#endif
#define LOG_APP_ALWAYS(fmt, ...) printf("[app] " fmt "\n", ##__VA_ARGS__)
