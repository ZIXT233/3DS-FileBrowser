# 3DS File Browser

A lightweight HTTP file manager for **Nintendo 3DS**. Run the app on your 3DS, connect from a phone or PC on the same Wi‑Fi, and browse, upload, download, and manage files on the SD card (and built-in romfs) via a web interface.

## Features

- **Browse** – List directories and files on SD card and romfs; sort by name, size, or modification date; search in current directory
- **Preview** – Preview text files and images in the browser
- **Edit** – Edit text files and save changes back to the SD card
- **Upload** – Upload one or multiple files to the current path (multipart/form-data)
- **Download** – Download files to your device; large files are streamed
- **File operations** – New folder, rename, delete, copy, cut, paste
- **Quick access** – Pin frequently used paths; add/remove shortcuts from the sidebar
- **Languages** – UI in English or 中文 (saved in config)
- **Storage** – View free/total space on SD
- **QR code** – Show connection URL as QR code on the 3DS top screen for easy access from a phone

Config (language, quick access list) is stored in `sdmc:/3ds/FileBrowser/config.json`.

## Requirements

- [devkitARM](https://devkitpro.org/wiki/Getting_Started) with 3DS target

## Build

In the project root:

```bash
make          # 3DSX (homebrew launcher)
make cia      # CIA
```

Output: `3ds-filebrowser.3dsx` or `3ds-filebrowser.cia` in the project root.

## Project layout

- **framework/** – HTTP server (connection, request/response, router, server, utils)
- **app/** – Application routes and handlers (file list, upload, download, config)
- **helper/** – Helpers (JSON, filesystem, upload)
- **libs/** – Third-party C libraries (picohttpparser, cJSON, multipart_parser, qrcode)
- **romfs/** – Web UI (HTML/CSS/JS) and assets packed into the 3DSX/CIA

## License

See repository or source headers.
