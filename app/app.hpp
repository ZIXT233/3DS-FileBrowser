#pragma once

struct Router;

/** 注册应用路由到内部 Router（在 main 启动时调用一次） */
void app_register_routes(void);

/** 获取应用使用的 Router，供 main 注入 HttpServer::set_router() */
Router* app_router(void);
