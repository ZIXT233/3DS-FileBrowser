#include "fs.hpp"
#include "log.hpp"
#include "cJSON.h"

#include <cstring>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>

#include <3ds.h>

namespace helper {

static const char* SDMC_PREFIX  = "sdmc:/";
static const char* ROMFS_PREFIX = "romfs:/";

static int path_contains_dotdot(const char* path) {
    const char* p = path;
    while (*p) {
        if (p[0] == '.' && p[1] == '.' && (p[2] == '/' || p[2] == '\0')) return 1;
        p++;
    }
    return 0;
}

static void build_full_path(char* out, size_t out_size, const char* base, const char* sub) {
    if (!sub || sub[0] == '\0') {
        snprintf(out, out_size, "%s", base);
        return;
    }
    if (sub[0] == '/')
        snprintf(out, out_size, "%s%s", base, sub + 1);
    else
        snprintf(out, out_size, "%s%s", base, sub);
}

// 解析路径前缀，支持：
// - 相对路径（默认挂载到 sdmc:/）
// - 以 sdmc:/ 开头的完整路径
// - 以 romfs:/ 开头的完整路径
// - 以 /romfs/ 开头的“伪根”路径（转换为 romfs:/）
// 结果通过 base/sub 输出：最终 full = base + sub
static void split_device_path(const char* path, const char** base_out, const char** sub_out) {
    const char* base = SDMC_PREFIX;
    const char* sub  = path ? path : "";

    if (!path || path[0] == '\0') {
        // 空路径：sdmc 根目录
        base = SDMC_PREFIX;
        sub  = "";
    } else if (strcmp(path, "romfs:/") == 0 || strcmp(path, "romfs:") == 0 ||
               strcmp(path, "/romfs") == 0 || strcmp(path, "/romfs/") == 0) {
        base = ROMFS_PREFIX;
        sub  = "";
    } else if (strncmp(path, "romfs:/", 7) == 0) {
        base = ROMFS_PREFIX;
        sub  = path + 7;
    } else if (strncmp(path, "/romfs/", 7) == 0) {
        base = ROMFS_PREFIX;
        sub  = path + 7;
    } else if (strcmp(path, "sdmc:/") == 0 || strcmp(path, "sdmc:") == 0 ||
               strcmp(path, "/sdmc") == 0 || strcmp(path, "/sdmc/") == 0) {
        base = SDMC_PREFIX;
        sub  = "";
    } else if (strncmp(path, "sdmc:/", 6) == 0) {
        base = SDMC_PREFIX;
        sub  = path + 6;
    } else if (strncmp(path, "/sdmc/", 6) == 0) {
        base = SDMC_PREFIX;
        sub  = path + 6;
    } else if (path[0] == '/') {
        // 以 / 开头但没有显式设备前缀，视为 sdmc 根下相对路径
        base = SDMC_PREFIX;
        sub  = path + 1;
    }

    *base_out = base;
    *sub_out  = sub;
}

int resolve_full_path(const char* path, char* full_out, size_t full_out_size) {
    if (!path || !full_out || full_out_size == 0) return -1;
    if (path_contains_dotdot(path)) return -1;
    const char* base;
    const char* sub;
    split_device_path(path, &base, &sub);
    build_full_path(full_out, full_out_size, base, sub);
    return 0;
}

static void append_entry_path(char* out, size_t out_size, const char* base, const char* name) {
    size_t blen = strlen(base);
    if (blen > 0 && base[blen - 1] == '/')
        snprintf(out, out_size, "%s%s", base, name);
    else
        snprintf(out, out_size, "%s/%s", base, name);
}

/** 3DS：用 archive_getmtime 取修改时间（stat 不填 st_mtime），失败时退回 stat 值 */
static double get_mtime_sdmc(const char* full_path, time_t stat_mtime) {
    u64 mtime_u64 = 0;
    Result rc = archive_getmtime(full_path, &mtime_u64);
    if (R_SUCCEEDED(rc))
        return (double)mtime_u64;
    return (double)stat_mtime;
}

int list_directory(const char* path, cJSON* parent_array) {
    if (!path || !parent_array || !cJSON_IsArray(parent_array)) return -2;
    if (path_contains_dotdot(path)) return -2;
    char full[PATH_MAX];
    const char* base;
    const char* sub;
    split_device_path(path, &base, &sub);
    build_full_path(full, sizeof(full), base, sub);
    LOG_APP_ALWAYS("list_dir: path=%s", full);
    DIR* d = opendir(full);
    if (!d) {
        LOG_APP_ALWAYS("list_dir: failed errno=%d", errno);
        return (errno == ENOENT) ? -1 : -2;
    }
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        if (ent->d_name[0] == '.' && (ent->d_name[1] == '\0' || (ent->d_name[1] == '.' && ent->d_name[2] == '\0')))
            continue;
        char item_path[PATH_MAX * 2];
        append_entry_path(item_path, sizeof(item_path), full, ent->d_name);
        struct stat st;
        if (stat(item_path, &st) != 0) continue;
        int is_dir = S_ISDIR(st.st_mode) ? 1 : 0;
#if defined(_DIRENT_HAVE_D_TYPE) || (defined(__BSD_VISIBLE) && __BSD_VISIBLE)
        if (ent->d_type != DT_UNKNOWN && ent->d_type != DT_LNK) {
            is_dir = (ent->d_type == DT_DIR) ? 1 : 0;
        }
#endif
        cJSON* obj = cJSON_CreateObject();
        if (!obj) continue;
        cJSON_AddStringToObject(obj, "name", ent->d_name);
        cJSON_AddBoolToObject(obj, "dir", is_dir);
        if (!is_dir)
            cJSON_AddNumberToObject(obj, "size", (double)st.st_size);
        cJSON_AddNumberToObject(obj, "mtime", get_mtime_sdmc(item_path, st.st_mtime));
        cJSON_AddItemToArray(parent_array, obj);
    }
    closedir(d);
    return 0;
}

int file_info(const char* path, cJSON* obj) {
    if (!path || !obj || !cJSON_IsObject(obj)) return -2;
    if (path_contains_dotdot(path)) return -2;
    char full[PATH_MAX];
    const char* base;
    const char* sub;
    split_device_path(path, &base, &sub);
    build_full_path(full, sizeof(full), base, sub);
    LOG_APP_ALWAYS("file_info: path=%s", full);
    struct stat st;
    if (stat(full, &st) != 0) {
        LOG_APP_ALWAYS("file_info: failed errno=%d", errno);
        return (errno == ENOENT) ? -1 : -2;
    }
    const char* name = strrchr(path, '/');
    name = name ? (name + 1) : path;
    if (*name == '\0') name = path;
    cJSON_AddStringToObject(obj, "name", name);
    cJSON_AddBoolToObject(obj, "dir", S_ISDIR(st.st_mode) ? 1 : 0);
    cJSON_AddNumberToObject(obj, "size", (double)st.st_size);
    cJSON_AddNumberToObject(obj, "mtime", get_mtime_sdmc(full, st.st_mtime));
    return 0;
}

int ensure_sdmc_path(const char* path) {
    if (!path) return -1;
    if (strncmp(path, "romfs:/", 7) == 0 || strncmp(path, "/romfs/", 7) == 0) return -1;
    if (strcmp(path, "romfs:/") == 0 || strcmp(path, "romfs:") == 0) return -1;
    return 0;
}

int delete_path(const char* path) {
    if (ensure_sdmc_path(path) != 0) return -1;
    if (path_contains_dotdot(path)) return -2;
    char full[PATH_MAX];
    if (resolve_full_path(path, full, sizeof(full)) != 0) return -2;
    LOG_APP_ALWAYS("delete_path: path=%s", full);
    struct stat st;
    if (stat(full, &st) != 0) {
        LOG_APP_ALWAYS("delete_path: not found errno=%d", errno);
        return (errno == ENOENT) ? -1 : -2;
    }
    if (S_ISDIR(st.st_mode)) {
        if (rmdir(full) != 0) {
            LOG_APP_ALWAYS("delete_path: rmdir failed errno=%d", errno);
            return -2;
        }
    } else {
        if (unlink(full) != 0) {
            LOG_APP_ALWAYS("delete_path: unlink failed errno=%d", errno);
            return -2;
        }
    }
    LOG_APP_ALWAYS("delete_path: ok");
    return 0;
}

int rename_path(const char* from_path, const char* to_path) {
    if (ensure_sdmc_path(from_path) != 0 || ensure_sdmc_path(to_path) != 0) return -1;
    if (path_contains_dotdot(from_path) || path_contains_dotdot(to_path)) return -2;
    char full_from[PATH_MAX], full_to[PATH_MAX];
    if (resolve_full_path(from_path, full_from, sizeof(full_from)) != 0) return -2;
    if (resolve_full_path(to_path, full_to, sizeof(full_to)) != 0) return -2;
    LOG_APP_ALWAYS("rename_path: from=%s to=%s", full_from, full_to);
    if (rename(full_from, full_to) != 0) {
        LOG_APP_ALWAYS("rename_path: failed errno=%d", errno);
        return -2;
    }
    LOG_APP_ALWAYS("rename_path: ok");
    return 0;
}

int mkdir_path(const char* path) {
    if (ensure_sdmc_path(path) != 0) return -1;
    if (path_contains_dotdot(path)) return -2;
    char full[PATH_MAX];
    if (resolve_full_path(path, full, sizeof(full)) != 0) return -2;
    LOG_APP_ALWAYS("mkdir: path=%s", full);
    if (mkdir(full, 0755) != 0) {
        LOG_APP_ALWAYS("mkdir: failed errno=%d", errno);
        return -2;
    }
    LOG_APP_ALWAYS("mkdir: ok");
    return 0;
}

int ensure_directory(const char* path) {
    if (ensure_sdmc_path(path) != 0) return -1;
    if (path_contains_dotdot(path)) return -2;
    char full[PATH_MAX];
    if (resolve_full_path(path, full, sizeof(full)) != 0) return -2;
    size_t len = strlen(full);
    if (len == 0 || (len == 1 && full[0] == '/')) return 0;
    /* 跳过设备前缀（如 sdmc:），从第一个 '/' 之后开始创建 */
    size_t start = 0;
    while (start < len && full[start] != '/') start++;
    if (start < len) start++;
    for (size_t i = start; i < len; i++) {
        if (full[i] != '/') continue;
        full[i] = '\0';
        if (mkdir(full, 0755) != 0 && errno != EEXIST) {
            full[i] = '/';
            return -2;
        }
        full[i] = '/';
    }
    if (mkdir(full, 0755) != 0 && errno != EEXIST) return -2;
    return 0;
}

#define COPY_BUF_SIZE (1024 * 1024)  /* 1MB，减少 read/write 次数 */

static int copy_file_to_file(const char* src, const char* dst) {
    FILE* fin = fopen(src, "rb");
    if (!fin) return -2;
    FILE* fout = fopen(dst, "wb");
    if (!fout) { fclose(fin); return -2; }
    static char buf[COPY_BUF_SIZE];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fin)) > 0) {
        if (fwrite(buf, 1, n, fout) != n) { fclose(fin); fclose(fout); unlink(dst); return -2; }
    }
    fclose(fin);
    fclose(fout);
    return 0;
}

static int copy_path_impl(const char* full_from, const char* full_to) {
    if (strcmp(full_from, full_to) == 0) return -2;
    struct stat st;
    if (stat(full_from, &st) != 0) return (errno == ENOENT) ? -1 : -2;
    if (S_ISDIR(st.st_mode)) {
        if (mkdir(full_to, 0755) != 0 && errno != EEXIST) return -2;
        DIR* d = opendir(full_from);
        if (!d) return -2;
        struct dirent* ent;
        while ((ent = readdir(d)) != nullptr) {
            if (ent->d_name[0] == '.' && (ent->d_name[1] == '\0' || (ent->d_name[1] == '.' && ent->d_name[2] == '\0')))
                continue;
            /* 需容纳 full_from + "/" + d_name，递归后路径变长，用较大缓冲避免截断/越界 */
            char sub_from[PATH_MAX * 4], sub_to[PATH_MAX * 4];
            int n1 = snprintf(sub_from, sizeof(sub_from), "%s/%s", full_from, ent->d_name);
            int n2 = snprintf(sub_to, sizeof(sub_to), "%s/%s", full_to, ent->d_name);
            if (n1 < 0 || (size_t)n1 >= sizeof(sub_from) || n2 < 0 || (size_t)n2 >= sizeof(sub_to)) {
                closedir(d);
                return -2;
            }
            if (copy_path_impl(sub_from, sub_to) != 0) { closedir(d); return -2; }
        }
        closedir(d);
        return 0;
    }
    return copy_file_to_file(full_from, full_to);
}

/* 判断 full_to 是否等于 full_from 或是 full_from 的子路径（避免复制到自身导致 0 字节或无限递归） */
static int path_is_inside_or_same(const char* full_from, const char* full_to) {
    size_t len_from = strlen(full_from);
    size_t len_to = strlen(full_to);
    if (len_to < len_from) return 0;
    if (memcmp(full_to, full_from, len_from) != 0) return 0;
    if (len_to == len_from) return 1;
    return (full_to[len_from] == '/') ? 1 : 0;
}

int copy_path(const char* from_path, const char* to_path) {
    if (ensure_sdmc_path(to_path) != 0) return -1;
    if (path_contains_dotdot(from_path) || path_contains_dotdot(to_path)) return -2;
    char full_from[PATH_MAX], full_to[PATH_MAX];
    if (resolve_full_path(from_path, full_from, sizeof(full_from)) != 0) return -2;
    if (resolve_full_path(to_path, full_to, sizeof(full_to)) != 0) return -2;
    struct stat st_to;
    if (stat(full_to, &st_to) == 0 && S_ISDIR(st_to.st_mode)) {
        const char* name = strrchr(from_path, '/');
        name = name ? (name + 1) : from_path;
        if (*name == '\0') name = from_path;
        size_t dlen = strlen(full_to);
        if (dlen > 0 && full_to[dlen - 1] == '/')
            snprintf(full_to + dlen, sizeof(full_to) - dlen, "%s", name);
        else
            snprintf(full_to + dlen, sizeof(full_to) - dlen, "/%s", name);
    }
    if (strcmp(full_from, full_to) == 0) return -2;
    if (path_is_inside_or_same(full_from, full_to)) return -2;
    LOG_APP_ALWAYS("copy_path: from=%s to=%s", full_from, full_to);
    int r = copy_path_impl(full_from, full_to);
    LOG_APP_ALWAYS("copy_path: %s", r == 0 ? "ok" : "failed");
    return r;
}

int get_sdmc_storage(uint64_t* total_bytes, uint64_t* free_bytes) {
    if (!total_bytes || !free_bytes) return -1;
    struct statvfs st;
    if (statvfs(SDMC_PREFIX, &st) != 0) return -1;
    *total_bytes = (uint64_t)st.f_frsize * (uint64_t)st.f_blocks;
    *free_bytes  = (uint64_t)st.f_frsize * (uint64_t)st.f_bfree;
    return 0;
}

} // namespace helper
