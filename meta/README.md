# CIA 打包资源

- **3ds-filebrowser-cia.rsf**：makerom 用的 RSF，内含 RomFs 路径等。**作者**和**标题版本**不在 RSF 里设置：作者在 Makefile 里用 bannertool 的 `-p`（变量 `CIA_PUBLISHER`），版本用 makerom 的 `-major`/`-minor`/`-micro`（变量 `CIA_VER_MAJOR` 等），见根目录 Makefile。

打包前请在 **meta/** 下放置：

- **meta/icon.png**（图标，同时用于 3DSX 和 CIA）  
- **meta/banner.png**（横幅图，仅 CIA）  
- **meta/banner.wav**（可选，横幅音效，仅 CIA）

普通 `make` 生成 3DSX 时会自动用 **meta/icon.png** 打 3dsx 图标（SMDH）；若无 meta/icon.png，则回退到项目根目录的 `3ds-filebrowser.png` 或 `icon.png`。

## 打包命令

在项目根目录执行：

```bash
make cia
```

### 未安装 bannertool / makerom 时

**方式一（推荐）**：自动下载到 `meta/tools/`，无需改 PATH：

```bash
make cia-tools   # 首次：下载 bannertool、makerom 到 meta/tools/
make cia        # 再打 CIA
```

**方式二**：手动安装到系统并加入 PATH：

- [bannertool](https://github.com/Steveice10/bannertool/releases)
- [makerom (Project_CTR)](https://github.com/3DSGuy/Project_CTR/releases)

生成文件：**3ds-filebrowser.cia**（在项目根目录）。

## 多语言支持（主流做法）

3DS 自制软件的多语言一般做两层：

### 1. 主机菜单上的标题（SMDH）

- **bannertool makesmdh** 支持为每种语言单独设「短标题 / 长标题 / 发行商」。
- 主机根据系统语言显示对应条目；未提供的语言会回退到默认（`-s` / `-l` / `-p`）。
- 常用参数示例：
  - 默认（fallback）：`-s` 短标题、`-l` 长标题、`-p` 发行商
  - 日语：`-js` / `-jl` / `-jp`
  - 英语：`-es` / `-el` / `-ep`
  - 简体中文：`-scs` / `-scl` / `-scp`
  - 其它：法语(-fs/-fl/-fp)、德语(-gs/-gl/-gp)、西班牙语(-ss/-sl/-sp)、韩语(-ks/-kl/-kp) 等（`bannertool makesmdh` 不带参数可查看全部）。

本项目的 `make cia` 已在 Makefile 里为 **日 / 英 / 简中** 写了多语言标题，其它语言会使用默认英文。

### 2. 应用内界面

- 常见做法是 **按语言放资源**（如 `romfs:/i18n/ja.json`、`en.json`、`zh_CN.json`），运行时根据系统语言或设置选对应文件。
- 或像 FBI 等用 **getSystemLanguage()** 读系统语言，再加载对应字符串表。
- 本应用目前为单语（中文）Web 界面，若要做应用内多语言，可在此处扩展。
