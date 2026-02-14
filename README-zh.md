# 3DS File Browser

面向 **Nintendo 3DS** 的 HTTP 文件管理器。在 3DS 上运行本应用后，可通过同一 Wi‑Fi 下的手机或电脑打开网页，浏览、上传、下载和管理 SD 卡上的文件。

![预览](preview.png)

## 功能

- **浏览** – 列出 SD 卡与 romfs 的目录和文件；按名称、大小或修改时间排序；在当前目录内搜索
- **预览** – 在浏览器中预览文本与图片
- **编辑** – 编辑文本文件并保存回 SD 卡
- **上传** – 向当前路径上传单个或多个文件（multipart/form-data）
- **下载** – 将文件下载到本机；大文件采用流式传输
- **文件操作** – 新建文件夹、重命名、删除、复制、剪切、粘贴
- **快捷访问** – 将常用路径固定到侧栏；可添加或移除快捷方式
- **语言** – 界面支持英文与中文，选择会保存到配置
- **存储** – 查看 SD 卡剩余/总空间
- **二维码** – 上屏显示连接 URL 的二维码，便于手机扫码访问

配置（语言、快捷访问列表）保存在 `sdmc:/3ds/FileBrowser/config.json`。

## 依赖

- [devkitARM](https://devkitpro.org/wiki/Getting_Started)（3DS 目标）

## 编译

在项目根目录执行：

```bash
make          # 3DSX（自制程序启动器）
make cia      # CIA
```

生成：项目根目录下的 `3ds-filebrowser.3dsx` 或 `3ds-filebrowser.cia`。

## 目录结构

- **framework/** – HTTP 服务框架（连接、请求/响应、路由、服务器、工具）
- **app/** – 应用路由与业务逻辑（文件列表、上传、下载、配置）
- **helper/** – 通用助手（JSON、文件系统、上传解析）
- **libs/** – 第三方 C 库（picohttpparser、cJSON、multipart_parser、qrcode）
- **romfs/** – 网页界面（HTML/CSS/JS）与静态资源，打包进 3DSX/CIA

## 许可证

见仓库或源码头部说明。
