#pragma once

#include <cstddef>
#include <cstdint>

struct cJSON;

/** helper 层：路径解析与文件/目录操作（默认 sdmc:/，也支持 romfs:/） */

namespace helper {

static const size_t PATH_MAX = 256;

/**
 * 将 path 解析为完整路径写入 full_out，禁止 ..
 * - 普通/相对路径：挂载到 sdmc:/ 根（如 "foo/bar" → "sdmc:/foo/bar"）
 * - 以 sdmc:/ 或 /sdmc/ 开头：按 sdmc:/ 设备解析
 * - 以 romfs:/ 或 /romfs/、romfs: 开头：按 romfs:/ 设备解析
 * 返回 0 成功，-1 非法路径
 */
int resolve_full_path(const char* path, char* full_out, size_t full_out_size);

/** 列出目录内容，向 parent_array 追加 cJSON 对象 { "name", "dir", "size", "mtime" }；path 为已解码路径。返回 0 成功，-1 不存在/非目录，-2 错误 */
int list_directory(const char* path, cJSON* parent_array);

/** 获取文件/目录元信息，填充到 obj：name, dir, size, mtime；path 为已解码路径。返回 0 成功，-1 不存在，-2 错误 */
int file_info(const char* path, cJSON* obj);

/** 仅允许 sdmc 的写操作；path 为已解码路径。返回 0 允许，-1 禁止（如 romfs） */
int ensure_sdmc_path(const char* path);

/** 删除文件或空目录。返回 0 成功，-1 不存在/禁止，-2 错误（如非空目录） */
int delete_path(const char* path);

/** 重命名/移动。返回 0 成功，-1 不存在/禁止，-2 错误 */
int rename_path(const char* from_path, const char* to_path);

/** 创建目录（父目录须存在）。返回 0 成功，-1 禁止，-2 错误 */
int mkdir_path(const char* path);

/** 递归创建目录（等价 mkdir -p），仅限 sdmc。已存在则返回 0。返回 0 成功，-1 禁止，-2 错误 */
int ensure_directory(const char* path);

/** 复制文件或目录（递归）。to 为目标路径（目录则取 basename(from)）。返回 0 成功，-1 禁止，-2 错误 */
int copy_path(const char* from_path, const char* to_path);

/** 获取 SD 卡空间（sdmc:/）。total_bytes、free_bytes 为输出，单位字节。返回 0 成功，-1 失败 */
int get_sdmc_storage(uint64_t* total_bytes, uint64_t* free_bytes);

} // namespace helper
