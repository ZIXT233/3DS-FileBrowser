#include "utils.hpp"

#include <cctype>
#include <cstring>

/* 根据扩展名返回 MIME 类型，用于框架层 HTTP Content-Type */
static const struct { const char* ext; const char* mime; } MIME_TABLE[] = {
    { "txt", "text/plain" },
    { "html", "text/html" },
    { "htm", "text/html" },
    { "css", "text/css" },
    { "js", "application/javascript" },
    { "json", "application/json" },
    { "xml", "application/xml" },
    { "png", "image/png" },
    { "jpg", "image/jpeg" },
    { "jpeg", "image/jpeg" },
    { "gif", "image/gif" },
    { "ico", "image/x-icon" },
    { "svg", "image/svg+xml" },
    { "pdf", "application/pdf" },
    { "zip", "application/zip" },
    { "mp3", "audio/mpeg" },
    { "mp4", "video/mp4" },
    { "bin", "application/octet-stream" },
};
#define MIME_TABLE_LEN (sizeof(MIME_TABLE) / sizeof(MIME_TABLE[0]))

const char* mime_type(const char* filename) {
    if (!filename) return "application/octet-stream";
    const char* dot = strrchr(filename, '.');
    if (!dot || dot[1] == '\0') return "application/octet-stream";
    const char* ext = dot + 1;
    for (size_t i = 0; i < MIME_TABLE_LEN; i++) {
        const char* e = MIME_TABLE[i].ext;
        size_t j = 0;
        for (; ext[j] && e[j]; j++)
            if ((char)(ext[j] | 0x20) != (char)(e[j] | 0x20)) break;
        if (!ext[j] && !e[j]) return MIME_TABLE[i].mime;
    }
    return "application/octet-stream";
}

static int hexchar_to_int(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

size_t url_decode(const char* src, size_t src_len, char* dst, size_t dst_size) {
    size_t out = 0;
    for (size_t i = 0; i < src_len && src[i]; i++) {
        if (src[i] == '%' && i + 2 < src_len) {
            int hi = hexchar_to_int(src[i + 1]);
            int lo = hexchar_to_int(src[i + 2]);
            if (hi >= 0 && lo >= 0) {
                char c = (char)((hi << 4) | lo);
                if (dst && out < dst_size)
                    dst[out] = c;
                out++;
                i += 2;
                continue;
            }
        }
        if (src[i] == '+') {
            if (dst && out < dst_size)
                dst[out] = ' ';
        } else {
            if (dst && out < dst_size)
                dst[out] = src[i];
        }
        out++;
    }
    return out;
}

static bool header_value_contains(const char* val, size_t val_len, const char* needle) {
    size_t nlen = strlen(needle);
    if (val_len < nlen) return false;
    for (size_t i = 0; i <= val_len - nlen; i++) {
        size_t j = 0;
        for (; j < nlen; j++)
            if ((char)((unsigned char)val[i + j] | 0x20) != (char)((unsigned char)needle[j] | 0x20))
                break;
        if (j == nlen) return true;
    }
    return false;
}

int is_multipart_content_type(const char* ct, size_t ct_len) {
    return ct && header_value_contains(ct, ct_len, "multipart/form-data") ? 1 : 0;
}

size_t parse_boundary_from_content_type(const char* ct, size_t ct_len, char* boundary_out, size_t out_size) {
    if (!ct || !boundary_out || out_size == 0) return 0;
    const char* p = ct;
    const char* end = ct + ct_len;
    while (p < end) {
        while (p < end && ((*p == ' ') || (*p == '\t') || (*p == ';'))) p++;
        if (p >= end) break;
        if (end - p >= 9 && (p[0] == 'b' || p[0] == 'B') &&
            (p[1] == 'o' || p[1] == 'O') && (p[2] == 'u' || p[2] == 'U') &&
            (p[3] == 'n' || p[3] == 'N') && (p[4] == 'd' || p[4] == 'D') &&
            (p[5] == 'a' || p[5] == 'A') && (p[6] == 'r' || p[6] == 'R') &&
            (p[7] == 'y' || p[7] == 'Y')) {
            p += 8;
            while (p < end && (*p == ' ' || *p == '\t')) p++;
            if (p >= end || *p != '=') continue;
            p++;
            while (p < end && (*p == ' ' || *p == '\t')) p++;
            if (p >= end) break;
            const char* start = p;
            if (*p == '"') {
                p++;
                start = p;
                while (p < end && *p != '"') p++;
                if (p >= end) break;
            } else {
                while (p < end && *p != ' ' && *p != '\t' && *p != ';' && *p != '\r' && *p != '\n') p++;
            }
            size_t len = (size_t)(p - start);
            if (len >= out_size) len = out_size - 1;
            memcpy(boundary_out, start, len);
            boundary_out[len] = '\0';
            return len;
        }
        while (p < end && *p != ';' && *p != '\r' && *p != '\n') p++;
    }
    return 0;
}

int parse_query(const char* query, size_t query_len, QueryParam* params, int max_params) {
    if (!query || max_params <= 0) return 0;
    int count = 0;
    const char* p = query;
    const char* end = query + query_len;

    while (p < end && count < max_params) {
        const char* eq = (const char*)memchr(p, '=', end - p);
        if (!eq || eq >= end) break;

        const char* amp = (const char*)memchr(eq + 1, '&', end - (eq + 1));
        if (!amp) amp = end;

        params[count].key = p;
        params[count].key_len = (size_t)(eq - p);
        params[count].value = eq + 1;
        params[count].value_len = (size_t)(amp - (eq + 1));
        count++;

        p = amp;
        if (p < end) p++;
    }
    return count;
}
