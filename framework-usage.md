## 总体说明

**3DS HTTP 服务器框架**把代码分为三层：

- **框架层（`server/connection/request/response/router/utils`）**：负责 socket、poll、多连接状态机、HTTP 解析与响应构建、路由匹配等，不关心具体业务。
- **应用层（`app/`）**：只负责“这个 URL 要干什么”，在 `app.cpp` 里注册路由和业务 handler。
- **助手层（`helper/`）**：应用能复用的通用能力，如 JSON 输出、路径解析、文件系统操作、上传处理等。

你写业务代码时，**绝大多数只在 `app/` 和 `helper/` 下改动**，框架层尽量不动。

---

## 初始化与运行方式（在 `main.cpp` 中）

典型主程序流程（概要）：

1. **初始化 3DS / 网络与服务**  
   - 初始化 libctru：APT、GFX、SOC 等（参考常规 3DS homebrew 模板）。
2. **初始化 HTTP 服务器**  
   - 调用类似 `HttpServer::init(port)` 创建监听 socket 和网络线程（设计文档已约定）。
3. **注册路由并注入 Router**  
   - 调用 `app_register_routes()` 在内部 `Router` 上注册所有路由（定义在 `app.cpp`）。
   - 调用 `HttpServer::set_router(app_router())` 把应用层 Router 交给框架。
4. **主循环**  
   - 主线程只跑 `aptMainLoop()` + `gfxWaitForVBlank()`，不做网络 I/O。
   - 网络线程内部 `poll()` 监听所有连接并调用你的 handler。
5. **退出清理**  
   - 主循环结束后调用 `HttpServer::destroy()`：关闭监听 socket、停止网络线程、释放资源。
   - 再按常规顺序关闭 SOC / GFX / APT。

也就是说：**你只需要在 main 里完成“端口 + 路由 + 主循环”三件事，网络细节都由框架处理**。

---

## 应用层目录与职责

- **`app/app.hpp`**
  - 声明：
    - `void app_register_routes(void);`
    - `Router* app_router(void);`
  - 供 `main.cpp` 调用。

- **`app/app.cpp`**
  - **定义所有业务路由和 handler**。
  - 内部维护一个静态的 `Router s_router;`。
  - 在 `app_register_routes()` 里调用 `s_router.add_route(...)` 注册，最后 `s_router.set_default_handler(...)` 设置默认处理函数。
  - `app_router()` 返回 `&s_router`。

- **`helper/` 子目录**
  - `json`：JSON 输出、字符串截断等辅助函数。
  - `fs`：解析 sdmc:/ 路径、目录列表、文件信息。
  - `upload`：multipart/form-data 上传处理（解析 + 落盘）。

---

## Handler 的接口与编写方式

### Handler 函数签名（概念）

所有 handler 都是类似下面的形式（实际类型在 `router.hpp` 中定义）：

```cpp
// 伪代码示意
using Handler = void(*)(const Request* req, HttpConnection* c, const PathParams* params);
```

- **`req`**：只读，表示 HTTP 请求。
- **`c`**：当前连接/响应对象，用来写回响应。
- **`params`**：路径参数（如 `/api/files/:id` 里的 `id`）。

你在 handler 里做的事情通常是：

1. 从 `req` 读 method / path / query / headers / body。
2. 用 `helper` 层和 `cJSON` 构造业务数据。
3. 用 helper 或 response API 把数据写回到 `HttpConnection`，由框架发送给客户端。

### 读取请求数据

典型用法（参考 `handler_api_test`）：

- **方法 / 路径 / 查询字符串**：  
  `req->method`, `req->path_only`, `req->query` 及对应长度字段。
- **头部**：  
  遍历 `req->headers[i].name` / `value`。
- **Body**：  
  `req->body` + `req->body_len`。

`helper` 里已经提供了很多“从定长指针转成 C 字符串”的工具：

- `helper::str_from_len(ptr, len, buf, buf_size)`：把非 `\0` 结尾的 slice 转成 C 字符串。
- `helper::json_add_strn(...)`：安全地把头部值截断后塞进 JSON。

如果你需要解析 URL 查询参数，可以使用框架层的：

- `parse_query(req->query, req->query_len, qp_array, max_qp)`：解析成若干 `QueryParam`。
- `url_decode(...)`：对 `path` / `query` 参数做 URL 解码。

### 返回小文本/HTML响应

对于很小的响应，可以一次性写进 `resp_buf`：

```cpp
void my_handler(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req; (void)params;
    const char* body = "<html>...</html>";
    size_t body_len = strlen(body);
    c->resp_len = build_response_to_buffer(
        c->resp_buf,
        sizeof(c->resp_buf),
        200,
        "text/html; charset=UTF-8",
        body,
        body_len
    );
    c->resp_header_len = 0; // 说明整个响应（头+体）都已经在缓冲里
}
```

适用于：**很小的 HTML / 文本**。

### 返回 JSON 响应（推荐）

应用层几乎都用 `helper::send_json` / `helper::send_json_status` 来输出 JSON：

```cpp
void my_json_handler(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req; (void)params;
    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddStringToObject(root, "status", "ok");
    cJSON_AddNumberToObject(root, "count", 123);

    // helper 负责：序列化 JSON、构造 HTTP 头、写入 resp_buf / stream 等
    helper::send_json(c, root);
}
```

如需带状态码（如 404），可以使用：

```cpp
helper::send_json_status(c, 404, cJSON_CreateString("Not found"));
```

---

## 路由系统的使用

### 注册路由

在 `app_register_routes()` 中注册所有业务路由，例如现有代码：

- `GET /api/status`
- `GET /api/files`
- `GET /api/files/info`
- `GET /api/files/download`
- `POST /api/upload`
- `GET,POST /api/test`
- `GET /large`, `GET /download`
- `GET /` 以及默认 handler

新增一个 REST 路由（例如 `GET /api/user/:id`）的典型步骤：

```cpp
static void handler_api_user_id(const Request* req, HttpConnection* c, const PathParams* params) {
    (void)req;
    char id_buf[64];
    helper::param_str(params, "id", id_buf, sizeof(id_buf));

    cJSON* root = cJSON_CreateObject();
    if (!root) return;
    cJSON_AddStringToObject(root, "id", id_buf);
    // ... 从存储/文件中查找用户数据并填充 JSON ...
    helper::send_json(c, root);
}

void app_register_routes(void) {
    // ... 原有路由 ...
    s_router.add_route("GET", "/api/user/:id", handler_api_user_id);
}
```

- `:id` 这种命名参数会被解析到 `params` 中，使用 `helper::param_str` 即可取出。

### 默认 handler

- 使用 `s_router.set_default_handler(handler_hello);` 指定默认处理器。
- 当没有匹配到任何已注册路由时会调用它（类似 404 页面 / fallback）。

---

## 文件系统与上传下载（借助 `helper`）

框架层只管 HTTP；**具体文件操作由应用 + helper 完成**。

### 路径解析

- 使用 `helper::resolve_full_path(rel_path, full_path_out, size)`：
  - 根目录固定为 `sdmc:/`。
  - 自动拒绝包含 `..` 等危险路径。
- 在上传和下载接口中都应先调用它，以确保安全。

### 目录列表与元信息

- **目录列表**：`helper::list_directory(rel_path, cJSON_array_root)`
  - 用于 `GET /api/files`。
- **元信息**：`helper::file_info(rel_path, cJSON_object_root)`
  - 用于 `GET /api/files/info`。

你的 handler 只需：

1. 从 query 里解析 `path`。
2. `url_decode` 解码。
3. 调用相应 helper。
4. 用 `helper::send_json` 返回结果。

### 文件下载（流式）

下载示例已经在 `handler_api_files_download` 里实现：

- 从 query 获取 `path` → `resolve_full_path` → `stat` 检查。
- 用 `fopen` 打开文件，设置：
  - `c->resp_header_len` / `c->resp_len`；
  - `c->stream_body_cb = stream_cb_file;`
  - `c->user_ctx = fp;`
- `stream_cb_file` 回调中根据 `body_offset` 用 `fseek + fread` 读取数据块。

你在应用层要实现**其它流式输出**（比如大日志文件），也可以仿照这个模式：

1. 在 handler 里准备好资源（`FILE*` / 自定义上下文）。
2. 设置 `stream_body_cb` 和 `user_ctx`。
3. `stream_body_cb` 中按 `body_offset` 提供数据。

### 文件上传（multipart/form-data）

上传由 `helper::upload_to_directory(c, req, base_dir)` 统一处理：

- handler 中做的事：
  1. 从 query 中解析 `path`。
  2. 使用 `helper::resolve_full_path` 得到目标目录。
  3. 调用 `helper::upload_to_directory(c, req, full_base);`。
- helper 内部：
  - 使用 `multipart-parser-c` 按块解析 `req->body`。
  - 在 `on_part_data` 回调中 `fwrite` 到目标文件。
  - 完成后返回类似 `{"ok": true, "path": "..."}` 的 JSON。

---

## 大 Body 与流式响应注意事项

框架层通过 `HttpConnection` 的以下设计支持大 body：

- `resp_buf`：内部缓冲。
- `resp_header_len`：如果非 0，则表示 header 与 body 分离；body 通过 `stream_body_cb` 生成。
- `resp_len`：总长度（header + body）。
- `stream_body_cb`：按 offset 生成 body。
- `user_ctx`：自定义上下文（例如 `FILE*`）。

你的流式回调需遵守：

- 入参 `body_offset` 是**全局 body 偏移**，必须能从任意位置重新生成对应内容（或 `fseek`）。
- 当返回 `*out_len == 0` 时表示 EOF；如果你有文件句柄，需要在这里 fclose / 置空。

---

## 编写新业务的建议流程

- **1. 定义路由**：在 `app_register_routes()` 中为你的新 API 增加 `add_route` 调用。
- **2. 实现 handler**：
  - 读取 query / path / body。
  - 使用 helper / cJSON 处理业务逻辑。
  - 根据响应大小选择：
    - 小 JSON / HTML → 直接用 `helper::send_json` 或 `build_response_to_buffer`。
    - 大数据流 → 使用 `stream_body_cb` + `user_ctx`。
- **3. 复用 helper**：
  - 文件相关尽量走 `helper::resolve_full_path`、`helper::list_directory`、`helper::file_info` 等，避免直接拼 `sdmc:/`。
  - 上传统一使用 `helper::upload_to_directory`。
- **4. 不要在 handler 中自行创建线程或阻塞很久**：
  - 所有网络 I/O 都在一个网络线程，通过 `poll` 实现并发。
  - handler 中建议只做 CPU 轻量工作 + 文件 I/O（本来就阻塞式），保持整体响应。

