ma# 3DS HTTP 服务器框架设计文档

## 项目概述

本项目旨在为 Nintendo 3DS 开发一个轻量级 HTTP 后端框架，能够在 3DS 的 64MB 小内存环境下实现 RESTful API 和文件上传下载功能，支持并发连接（可以一边下载一边浏览文件）。

## 核心约束

### 硬件限制
- **内存限制**: 64MB 总内存，需要严格控制内存使用
- **CPU**: 双核 ARM11（主核 + 系统核），支持多线程但需要合理分配

### 系统特性
- **协作式线程模型**: Horizon OS 使用协作式调度（SCHED_FIFO），线程需要主动让出 CPU
- **阻塞 I/O**: 在协作式线程中，应使用阻塞 I/O 来主动让出 CPU
- **技术选型**: C++ + libctru，使用 devkitARM 构建，网络通过 SOC 服务（标准 POSIX socket）

### 功能需求
- RESTful API 支持
- 文件上传和下载
- 并发连接处理（多客户端同时访问）
- Web 文件管理器界面

## 设计原则

### 1. 协作式线程模型
- **主线程**: 只负责 `aptMainLoop()` 和 `gfxWaitForVBlank()`，不处理网络 I/O
- **网络线程**: 使用 `poll()` 多路复用，同时监听 listen socket 和所有 client socket；阻塞时自然让出 CPU
- **无工作线程**: 所有 socket I/O 在网络线程内完成，避免 3DS SOC 的 TLS 依赖问题（参考 ftpd）

### 2. 内存管理
- **小缓冲区**: 请求缓冲区 4-8KB，响应缓冲区按需分配
- **流式传输**: 文件分块读写，避免一次性加载大文件到内存
- **连接限制**: 限制最大并发连接数（10-20 个），防止内存耗尽

### 3. 线程配置
- **优先级设置**: 使用 3DS 特定的线程优先级配置
- **CPU 亲和性**: 合理分配线程到不同 CPU 核心
- **线程池**: 固定大小的工作线程池，避免无限制创建线程

## 架构设计

### 线程模型（ftpd 风格：单线程 + poll 多路复用）

```
┌─────────────────────────────────────────────────────────┐
│                    主线程 (Main Thread)                   │
│  - aptMainLoop()                                        │
│  - gfxWaitForVBlank()                                   │
│  - 不处理网络 I/O                                        │
└─────────────────────────────────────────────────────────┘
                          │
                          │ 启动
                          ▼
┌─────────────────────────────────────────────────────────┐
│              网络线程 (单线程 poll 多路复用)              │
│  - poll(listen_fd + client_fd[0..N])                    │
│  - POLLIN on listen_fd → accept() 新连接                 │
│  - POLLIN on client_fd → recv() 读请求，解析，构建响应   │
│  - POLLOUT on client_fd → send() 发送响应（若需）        │
│  - 所有 socket I/O 在同一线程，避免 3DS SOC TLS 问题     │
└─────────────────────────────────────────────────────────┘
```

### 数据流

```
客户端请求
    │
    ▼
网络线程 poll() 返回 client_fd 可读
    │
    ▼
recv() 读请求 → HTTP 解析 (picohttpparser)
    │
    ▼
路由匹配 (router)
    │
    ▼
处理器执行 (handler)
    │
    ▼
响应构建 (response)
    │
    ▼
send() 写响应（同一线程）
    │
    ▼
客户端响应
```

## 模块划分

### 目录结构

```
framework/                 # HTTP 框架（原 source/ + include/）
├── main.cpp               # 程序入口，初始化 libctru、注册路由、启动 Server
├── server.cpp/.hpp        # HttpServer 类，网络线程与 poll 多路复用
├── connection.cpp/.hpp    # 连接状态机与 I/O，接收 Server 传入的 Router
├── request.cpp/.hpp       # HTTP 请求解析（picohttpparser）
├── response.cpp/.hpp      # HTTP 响应头/体构建
├── router.cpp/.hpp        # 路由表、匹配、路径参数
├── utils.cpp/.hpp         # 通用工具（URL 解码、查询参数解析、MIME 推断）
└── log.hpp

app/                       # 应用层（独立目录，与框架分离）
├── app.cpp                # 路由注册与业务 handler
├── app.hpp
└── ...

helper/                    # 助手层：app 用到的通用工具（与具体业务解耦）
├── helper.hpp             # 统一入口
├── json.hpp/cpp           # JSON 响应、字符串/参数工具
├── fs.hpp/cpp             # 路径解析、目录列表、文件元信息（sdmc:/）
└── upload.hpp/cpp         # multipart/form-data 文件上传通用处理

libs/                      # 单文件第三方库（.c + .h）
├── picohttpparser.c/.h
├── cJSON.c/.h
├── multipart_parser.c/.h
└── qrcode.c/.h

references/libctru/        # libctru 源码（已克隆，可选）
```

### 模块详细说明

#### 1. `main.cpp` - 程序入口
- 调用 `HttpServer::init(port)` 初始化 libctru（gfx、soc、NDMU 等）并启动网络线程
- 调用 `app_register_routes()`、`HttpServer::set_router(app_router())` 注入应用路由
- 主循环：aptMainLoop() + gfxWaitForVBlank()
- 退出时 `HttpServer::destroy()` 清理

#### 2. `server.cpp` - 服务器
- **HttpServer**: 静态类，持有 `server_fd`、`router`、网络线程
- **HttpServer::init(port)**: socket + bind + listen，创建网络线程
- **HttpServer::set_router(Router\* r)**: 设置路由表（main 在 init 后调用）
- **network_loop()**: poll 多路复用，accept 新连接；就绪 fd 调用 `connection_handle_io(conn, revents, router)`

#### 3. `connection.cpp` - 连接处理（框架层）
- **HttpConnection**: 连接状态（fd、recv_buf、resp_buf、状态机、可选 `stream_body_cb`、`user_ctx`）
- **connection_handle_io(c, revents, router)**: 由 Server 传入 `router`，解析请求后匹配路由、调用 handler，或流式发送（通用 `StreamBodyCallback`；回调按 body_offset 提供数据以支持 send 部分写入）
- **connection_poll()**: 收集 listen_fd + 所有 client fd 供 poll
- **handle_connection(fd, router)**: 单连接循环（可选用法）

#### 4. `request.cpp` - 请求解析
- **Request**: 解析结果（method/path/path_only/query、headers、body，指针指向 recv_buf）
- **Request::parse(buf, len, last_len, req)**: 使用 picohttpparser，返回消费字节数或 -2（需更多数据）/ -1（错误）
- **path_only / query**: 路径与查询串分离
- **get_header(name)**, **get_content_length()**: 按名取头、取 Content-Length

#### 5. `response.cpp` - 响应构建
- **build_response_header()**: 写入状态行 + Content-Type/Length、Connection: close
- **build_response_to_buffer()**: 整份响应（头+体）写入缓冲区
- 流式大 body 由 connection 通过 `stream_body_cb` 分块写入，不在此模块

#### 6. `router.cpp` - 路由系统
- **Router**: 路由表（method + pattern + handler），支持 **default_handler**（未匹配时调用）
- **add_route(method, pattern, handler)**、**set_default_handler(handler)**
- **match_route(method, path, PathParams\*)**：路径模式支持 `:id` 等命名参数
- **path_param_get(params, name, value_len)**：按名取路径参数

#### 7. 文件相关（阶段 5 已实现：应用层做文件操作，框架层做 HTTP）
- **应用层**（`app_utils.cpp`）：**app_list_directory(path, cJSON*)** 列出目录（JSON）、**app_file_info(path, cJSON*)** 文件元信息、**app_resolve_full_path(path, full_out, size)** 路径解析（禁止 ..）；根目录为 sdmc:/
- **应用层**（`app.cpp`）：`GET /api/files`、`GET /api/files/info?path=`、`GET /api/files/download?path=` 的 handler；下载使用框架的 `build_response_header` + `mime_type` + `stream_body_cb`（按 body_offset fseek 后 fread，支持部分 send 重试）
- **框架层**：`utils.cpp` 的 **mime_type(filename)**；`connection.cpp` 的流式 body（stream_body_cb、user_ctx）
- **阶段 6 上传**：使用 **multipart-parser-c** 解析 multipart/form-data（分块喂 body）；框架层负责从 Content-Type 取 boundary、按块调用解析器；应用层在 `on_part_data` 等回调中流式写入文件（save_upload 逻辑）、返回 JSON 结果

#### 7a. `app.cpp` - 应用层（与框架分离）
- **app_register_routes()**: 向内部 Router 注册所有路由（含 /api/status、/api/files 列表/info/download、/api/test、/large、/download、/、default）
- **app_router()**: 返回应用使用的 Router\*，供 main 注入 `HttpServer::set_router()`
- 所有 handler 在此实现，使用 cJSON 与 app_utils 构建 JSON 响应；文件列表/信息/下载由应用层调 app_utils 与框架 response/connection 完成

#### 7b. `helper/` - 扩展层（通用工具，供 app 使用）
- **json**: `send_json` / `send_json_status`、`str_from_len`、`json_add_strn`、`param_str`
- **fs**: `resolve_full_path`、`list_directory`、`file_info`（sdmc:/ 路径与目录列表）
- **upload**: `upload_to_directory(c, req, base_dir)` — multipart 文件上传通用处理，流式落盘并回 JSON

#### 7c. cJSON（已整合）
- 项目内 `cJSON/`，Makefile 编译 `cJSON.c`、头路径 `cJSON`
- 用于 app 层 JSON 解析与生成，替代手写 snprintf 拼 JSON

#### 8. ~~`thread_pool.cpp`~~ - 已移除
- 阶段 2 改用 ftpd 风格的 poll 单线程模型，不再使用 worker 线程池

#### 9. `utils.cpp` - 通用工具函数
- **url_decode()**: URL 解码（%XX、+）
- **parse_query()** / **QueryParam**: 查询字符串解析
- **mime_type(filename)**: 按扩展名返回 Content-Type（阶段 5 已实现）

## 渐进式实现路线图

### 阶段 0：项目基础结构 🎯
**目标**: 搭建项目骨架和基础配置

**任务**:
- [ ] 创建 `src/` 目录结构
- [ ] 配置 Makefile（devkitARM + libctru）
- [ ] 实现 main.cpp：初始化 gfx、apt、soc 等 libctru 服务
- [ ] 创建示例程序入口（空主循环）

**输出**: 可在 3DS 上运行的空白应用程序

**依赖**: devkitARM、libctru

---

### 阶段 1：单连接 HTTP 服务器 ✅
**目标**: 实现最基本的 HTTP 请求/响应

**任务**:
- [x] `server.cpp`: 创建 socket，bind + listen 绑定端口（参考 3ds-httpd 的 socInit/NDMU 流程）
- [x] `connection.cpp`: 单连接处理函数
- [x] `request.cpp`: 使用 picohttpparser 解析 HTTP 请求
- [x] `response.cpp`: 构建简单 HTTP 响应
- [x] 示例：返回 "Hello World"

**里程碑**: 浏览器访问返回 "Hello World"

**测试方法**: 
```bash
curl http://3ds-ip:8080/
# 或浏览器访问
```

**依赖**: picohttpparser（可选，可手写轻量解析器）

---

### 阶段 2：多路复用并发 ✅
**目标**: 实现 ftpd 风格的**单线程 + poll 多路复用**，支持多连接并发

**任务**:
- [x] `server.cpp`: 网络线程运行 `network_loop()`，使用 `poll()` 同时监听 listen_fd 和所有 client_fd
- [x] `connection.cpp`: `HttpConnection` 状态机（READING → SENDING → CLOSED），支持非阻塞 recv/send
- [x] `connection.cpp`: `connection_poll()` 一次 poll 所有连接，处理就绪 fd
- [x] 主线程只运行 aptMainLoop() + gspWaitForVBlank()
- [x] 最大连接数限制（如 16），防止内存耗尽

**里程碑**: 支持多个并发连接，单网络线程内 poll 多路复用处理

**测试方法**: 
- 多个浏览器标签页同时访问
- 一个下载文件，另一个浏览文件列表

**依赖**: libctru `poll.h`、`thread.h`

**并发模型**（与 ftpd 一致）:
- 网络循环在独立线程中运行，每次 `poll(listen_fd + client_fds, timeout)`
- POLLIN on listen_fd → accept() 新连接，加入连接列表
- POLLIN on client_fd → recv() 读请求，解析完则构建响应，切换为 SENDING
- POLLOUT on client_fd → send() 发送响应，发完则 close 并移除
- 所有 socket I/O 在同一网络线程完成，避免 3DS SOC 的 TLS 依赖问题

---

### 阶段 3：HTTP 请求解析增强 ✅
**目标**: 完整解析 HTTP 请求（方法、路径、头部、Body）

**任务**:
- [x] `request.cpp`: 解析 HTTP 方法（GET/POST/PUT/DELETE）
- [x] `request.cpp`: 解析 URL 路径和查询参数
- [x] `request.cpp`: 解析 HTTP 头部
- [x] `request.cpp`: 读取请求 Body（Content-Length）
- [x] `utils.cpp`: URL 解码工具

**里程碑**: 能解析完整 HTTP 请求并打印信息

**测试方法**: 
```bash
curl -X POST http://3ds-ip:8080/api/test \
  -H "Content-Type: application/json" \
  -d '{"key":"value"}'
```

**依赖**: picohttpparser 或手写解析器

---

### 阶段 4：路由系统 ✅
**目标**: 实现 RESTful 路由匹配

**任务**:
- [x] `router.cpp`: Route 结构定义
- [x] `router.cpp`: 路由注册（method + path pattern）
- [x] `router.cpp`: 路由匹配算法
- [x] `router.cpp`: 路径参数提取（如 `/api/files/:id`）
- [x] Handler 函数类型定义（函数指针）
- [x] 示例：实现几个测试路由

**里程碑**: 支持 RESTful API 路由，如 `GET /api/status`, `POST /api/files`

**测试方法**: 
```bash
curl http://3ds-ip:8080/api/status
curl -X POST http://3ds-ip:8080/api/files -d "data"
```

**依赖**: 无（自实现）

---

### 阶段 5：文件列表和下载 ✅
**目标**: 实现文件浏览和下载功能

**分层**: 获取文件信息、列目录等放在**应用层**（app / app_utils）；Content-Type（MIME）、Content-Length、流式响应等 **HTTP 支持**放在**框架层**（utils、response、connection）。

**任务**:
- [x] **应用层** `app_utils.cpp`: 目录列表 `app_list_directory(path, cJSON*)`（JSON 格式，基于 sdmc:/）
- [x] **应用层** `app_utils.cpp`: 文件元信息 `app_file_info(path, cJSON*)`（name、dir、size、mtime）
- [x] **应用层** `app_utils.cpp`: 路径解析 `app_resolve_full_path()`（禁止 ..）
- [x] **框架层** `connection.cpp`: 流式 body 发送（`stream_body_cb` + `user_ctx`），支持 send 部分写入后按 body_offset 重试
- [x] **框架层** `response.cpp`: Content-Length、build_response_header（已有）
- [x] **框架层** `utils.cpp`: MIME 类型推断 `mime_type(filename)`
- [x] **应用层** `app.cpp`: 路由 `GET /api/files`（列表）、`GET /api/files/info?path=`（元信息）、`GET /api/files/download?path=`（流式下载）

**里程碑**: 可通过 API 浏览文件列表并下载文件（含大文件流式传输）

**测试方法**: 
```bash
curl "http://3ds-ip:8080/api/files"
curl "http://3ds-ip:8080/api/files?path=DCIM"
curl "http://3ds-ip:8080/api/files/info?path=test.txt"
curl "http://3ds-ip:8080/api/files/download?path=z.gba" -o downloaded.gba
```

**依赖**: 标准 C 文件 API（opendir/readdir、stat、fopen/fread/fseek）

---

### 阶段 6：文件上传 ✅
**目标**: 支持 multipart/form-data 文件上传

**选型**: 使用 **multipart-parser-c** 库（无依赖、支持分块喂入 body，几乎无内部缓冲，边界约 60–70 字节）。

**分层**: 从请求头解析 boundary、按 body 块调用解析器可在**框架层**（request 或独立封装）；`on_part_data` 等回调中**流式写入文件**、目标路径与上传结果响应在**应用层**（app / app_utils）。

**任务**:
- [x] 集成 **multipart-parser-c**：Makefile 编译 `multipart_parser.c`，头路径 `multipart-parser-c`
- [x] **框架层**：从 `Content-Type` 提取 boundary；在读取到 body 后按块调用 `multipart_parser_execute(parser, buf, len)`（可多次调用，无需整 body 缓冲）
- [x] **框架层**：提供解析回调接口或在上传路由中创建 parser，设置 `on_header_field` / `on_header_value`（解析 filename 等）、`on_part_data`（拿到 part 体数据块）
- [x] **应用层**：在 `on_part_data_begin`/`on_headers_complete` 中根据 filename 等打开目标文件（使用 `app_resolve_full_path` 等，禁止 ..）；在 `on_part_data` 中 fwrite 分块写入；`on_part_data_end` 关闭文件；`on_body_end` 后返回 JSON 结果（成功/失败）
- [x] **应用层**：路由 `POST /api/upload`（可带 query `path=` 指定上传目录），响应上传进度/结果（如 `{"ok":true,"path":"..."}`）
- [x] 错误与限制：非法 boundary、磁盘满、路径非法时返回 4xx/5xx 与 JSON 错误信息

**里程碑**: 可通过 curl/表单上传文件到 3DS（大文件分块接收、流式落盘，不占大内存）

**测试方法**: 
```bash
curl -X POST "http://3ds-ip:8080/api/upload" -F "file=@local_file.txt"
curl -X POST "http://3ds-ip:8080/api/upload?path=DCIM" -F "file=@photo.jpg"
```

**依赖**: [multipart-parser-c](https://github.com/iafonov/multipart-parser-c)（已纳入项目 `multipart-parser-c/`），标准 C 文件 API（fopen/fwrite/fclose）

---

### 阶段 7：并发控制和优化 🎯
**目标**: 内存优化和并发连接管理

**任务**:
- [ ] `server.cpp`: 最大连接数限制
- [ ] `connection.cpp`: 连接超时处理
- [ ] 连接数限制（在 network_loop 内已实现 MAX_CONNECTIONS）
- [ ] 内存优化：缓冲区大小限制
- [ ] 错误处理：优雅降级
- [ ] 性能测试：多连接并发下载

**里程碑**: 稳定支持 10-20 个并发连接，内存占用可控

**测试方法**: 
- 压力测试：同时发起 20 个连接
- 内存监控：检查内存使用情况
- 并发下载：多个文件同时下载

**依赖**: 无

---

### 阶段 8：Web 文件管理器 🎯
**目标**: 实现完整的 Web 文件管理界面

**任务**:
- [ ] 创建 HTML/CSS/JS 前端
- [ ] 文件列表页面（表格视图）
- [ ] 文件上传界面
- [ ] 文件下载链接
- [ ] 目录导航
- [ ] 错误页面处理

**里程碑**: 完整的 Web 文件管理器，可浏览、上传、下载文件

**测试方法**: 
- 浏览器完整功能测试
- 多设备同时访问测试

**依赖**: 静态文件服务

---

## 实现优先级

### 核心路径（必须实现）
```
阶段0 → 阶段1 → 阶段2 → 阶段3 → 阶段4 → 阶段5 → 阶段7
```
这些阶段是实现基本功能的最小集合。

### 完整功能（推荐实现）
```
核心路径 + 阶段6 + 阶段8
```
添加文件上传和 Web 界面，形成完整的产品。

## 关键技术点

### 1. poll 多路复用（单线程并发）
```cpp
// 网络线程：poll 多路复用（参考 ftpd）
void network_loop(int listen_fd) {
    while (running) {
        struct pollfd pfds[MAX_CONNECTIONS + 1];
        int n = 0;
        pfds[n++] = (struct pollfd){ listen_fd, POLLIN, 0 };
        for (auto& c : connections)
            pfds[n++] = (struct pollfd){ c.fd, POLLIN | (c.state == SENDING ? POLLOUT : 0), 0 };

        int rc = poll(pfds, n, 100);  // 100ms 超时
        if (rc <= 0) continue;

        if (pfds[0].revents & POLLIN)
            accept_new_connection(listen_fd);
        for (size_t i = 1; i < n; i++)
            if (pfds[i].revents) connection_handle_io(&connections[i-1], pfds[i].revents, router);
    }
}
```

### 2. 3DS 线程配置
```cpp
#include <3ds.h>  // 或分别 include thread.h, apt.h, gfx.h

void worker_thread(void* arg) {
    // 线程逻辑
}

Thread thread;
threadCreate(&thread, worker_thread, NULL, 0x1000, 0x18, 0);
// priority: 0x18 (可调整), affinity: -1=任意核心, 0=应用核心, 1=系统核心
threadStart(&thread);
// ...
threadJoin(&thread, UINT64_MAX);
threadFree(&thread);
```

### 3. 流式文件传输
```cpp
// 流式读取文件（避免一次性加载）
int stream_file(int client_fd, const char* path) {
    FILE* fp = fopen(path, "rb");
    if (!fp) return -1;
    char buffer[8192];  // 8KB 缓冲区
    size_t n;
    while ((n = fread(buffer, 1, sizeof(buffer), fp)) > 0) {
        send(client_fd, buffer, n, 0);
    }
    fclose(fp);
    return 0;
}
```

### 4. HTTP 响应构建
- 见 `response.cpp`：`build_response_header()`、`build_response_to_buffer()`，写状态行、Content-Type、Content-Length、Connection: close 及 body。

### 5. 框架与应用分离
- **框架**：server、connection、request、response、router（不依赖具体业务）
- **应用**：`app.cpp` 中 `app_register_routes()` 注册路由与 handler，`app_router()` 供 main 注入 Server
- **main**：只调用 `HttpServer::init()`、`app_register_routes()`、`HttpServer::set_router(app_router())`，不直接操作 connection
- 扩展业务时仅改/增 app 层，框架可复用

### 6. 流式响应（通用分块发送）
- **HttpConnection** 可选设置 **stream_body_cb** 与 **user_ctx**：回调签名 `void (*)(HttpConnection* c, size_t body_offset, char* buf, size_t buf_size, size_t* out_len)`
- 当 `resp_header_len > 0` 且已发完头时，connection 按 `body_offset` 调用回调填充 `buf`，再 send；**回调必须按 body_offset 提供对应位置的数据**（如 fseek 后 fread），以便 send 部分写入后下次重试时数据一致；回调返回 0 表示 EOF，connection 视为发送完成
- 任何 handler 均可设置该回调实现大 body 流式输出（如 /large、/api/files/download）

### 7. multipart/form-data 解析（阶段 6）
- 使用 **multipart-parser-c**：`multipart_parser_init(boundary, &settings)`，`multipart_parser_execute(parser, buf, len)` 可多次调用（分块喂 body，无需整 body 缓冲）
- 回调：`on_header_field` / `on_header_value` 解析 part 头（如 Content-Disposition 取 filename）；`on_part_data_begin` / `on_part_data` / `on_part_data_end` 处理 part 体；`on_body_end` 结束
- boundary 从请求头 `Content-Type: multipart/form-data; boundary=...` 中解析
- 应用层在 `on_part_data` 中 fwrite 到已打开的目标文件，实现流式落盘、控制内存

## 依赖与构建

### 构建环境
- **devkitARM**: 3DS 交叉编译工具链
- **libctru**: 3DS 系统库，项目内已克隆于 `libctru/` 目录
- **Makefile**: 使用标准的 3DS homebrew Makefile 模板

### 必需依赖
- **libctru**: 提供 apt、gfx、soc、thread 等 3DS 服务
- **picohttpparser**: 轻量 HTTP 请求解析，[GitHub](https://github.com/h2o/picohttpparser)，已纳入 `picohttpparser/`
- **cJSON**: JSON 解析与生成，[GitHub](https://github.com/DaveGamble/cJSON)，已纳入 `cJSON/`，仅使用核心 `cJSON.c`（未使用 cJSON_Utils）
- **multipart-parser-c**: multipart/form-data 解析（阶段 6 文件上传），[GitHub](https://github.com/iafonov/multipart-parser-c)，已纳入 `multipart-parser-c/`；无依赖、支持分块喂入、几乎无内部缓冲

### 可选依赖
- URL 解析和编码在 `utils.cpp` 自实现，保持轻量

### 不使用的库
- ❌ 异步运行时（libuv、libevent 等）
- ❌ 重量级 HTTP 框架

## 内存管理策略

### 缓冲区大小
- **请求缓冲区**: 4-8KB（足够解析 HTTP 头部和小的请求体）
- **响应缓冲区**: 按需分配，小响应直接分配，大响应流式传输
- **文件传输缓冲区**: 8KB（平衡性能和内存）

### 连接限制
- **最大并发连接**: 10-20 个（根据内存情况调整）
- **连接超时**: 30-60 秒（避免僵尸连接）

### 内存监控
- 定期检查内存使用情况
- 连接数达到上限时拒绝新连接
- 大文件传输时监控内存峰值

## 错误处理策略

### 连接错误
- 网络错误：记录日志，关闭连接
- 解析错误：返回 400 Bad Request
- 超时错误：关闭连接，释放资源

### 文件错误
- 文件不存在：返回 404 Not Found
- 权限错误：返回 403 Forbidden
- 磁盘满：返回 507 Insufficient Storage

### 优雅降级
- 内存不足时拒绝新连接
- 线程池满时等待或拒绝
- 系统错误时返回 500 Internal Server Error

## 测试策略

### 单元测试
- 每个模块独立测试
- HTTP 解析测试
- 路由匹配测试
- 文件操作测试

### 集成测试
- 端到端 HTTP 请求/响应
- 并发连接测试
- 文件上传下载测试

### 性能测试
- 内存使用监控
- 并发连接压力测试
- 大文件传输测试

## 后续优化方向

1. **HTTP/1.1 Keep-Alive**: 支持连接复用
2. **压缩支持**: gzip 压缩响应
3. **缓存控制**: HTTP 缓存头
4. **安全增强**: 基本认证、CORS 支持
5. **日志系统**: 请求日志记录

## 参考资料

- [libctru API 文档](https://libctru.devkitpro.org/index.html)
- [libctru 源码](https://github.com/devkitPro/libctru)（项目内已克隆于 `libctru/`）
- [devkitPro 3DS 开发入门](https://devkitpro.org/wiki/3DS_Development)
- [3DS 系统限制文档](../http-file-manager/system-flaws.md)
- [HTTP/1.1 规范](https://tools.ietf.org/html/rfc2616)

---

**文档版本**: 2.1  
**最后更新**: 2026-02-10  
**技术栈**: C++ + libctru，picohttpparser + cJSON  
**维护者**: 项目团队
