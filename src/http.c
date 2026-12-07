#include "http.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int str_casecmp_n(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)tolower((unsigned char)a[i]);
        unsigned char cb = (unsigned char)tolower((unsigned char)b[i]);
        if (ca != cb) {
            return (int)ca - (int)cb;
        }
        if (ca == '\0') {
            return 0;
        }
    }
    return 0;
}

int http_parse_request(const char *raw, size_t raw_len, HttpRequest *out_req) {
    if (!raw || raw_len == 0 || !out_req) {
        return -1;
    }

    memset(out_req, 0, sizeof(*out_req));

    /* Find end of request line */
    const char *line_end = NULL;
    for (size_t i = 0; i + 1 < raw_len; i++) {
        if (raw[i] == '\r' && raw[i + 1] == '\n') {
            line_end = raw + i;
            break;
        }
    }
    if (!line_end) {
        return -1;
    }

    /* Parse: METHOD SP PATH SP VERSION */
    const char *p = raw;
    const char *sp1 = memchr(p, ' ', (size_t)(line_end - p));
    if (!sp1 || sp1 == p) {
        return -1;
    }
    size_t mlen = (size_t)(sp1 - p);
    if (mlen >= HTTP_METHOD_MAX) {
        return -1;
    }
    memcpy(out_req->method, p, mlen);
    out_req->method[mlen] = '\0';

    p = sp1 + 1;
    const char *sp2 = memchr(p, ' ', (size_t)(line_end - p));
    if (!sp2 || sp2 == p) {
        return -1;
    }
    size_t plen = (size_t)(sp2 - p);
    if (plen >= HTTP_PATH_MAX) {
        return -1;
    }
    memcpy(out_req->path, p, plen);
    out_req->path[plen] = '\0';

    p = sp2 + 1;
    size_t vlen = (size_t)(line_end - p);
    if (vlen == 0 || vlen >= HTTP_VER_MAX) {
        return -1;
    }
    memcpy(out_req->version, p, vlen);
    out_req->version[vlen] = '\0';

    if (strncmp(out_req->version, "HTTP/", 5) != 0) {
        return -1;
    }

    /* Parse headers */
    const char *cur = line_end + 2;
    const char *end = raw + raw_len;
    while (cur + 1 < end) {
        if (cur[0] == '\r' && cur[1] == '\n') {
            break; /* End of headers */
        }
        const char *next = NULL;
        for (const char *q = cur; q + 1 < end; q++) {
            if (q[0] == '\r' && q[1] == '\n') {
                next = q;
                break;
            }
        }
        if (!next) {
            break;
        }
        size_t hlen = (size_t)(next - cur);
        if (hlen > 15 && str_casecmp_n(cur, "Content-Length:", 15) == 0) {
            const char *val = cur + 15;
            while (val < next && (*val == ' ' || *val == '\t')) {
                val++;
            }
            out_req->content_length = (size_t)strtoul(val, NULL, 10);
        } else if (hlen > 11 && str_casecmp_n(cur, "Connection:", 11) == 0) {
            const char *val = cur + 11;
            while (val < next && (*val == ' ' || *val == '\t')) {
                val++;
            }
            if ((size_t)(next - val) >= 10 && str_casecmp_n(val, "keep-alive", 10) == 0) {
                out_req->keep_alive = 1;
            }
        }
        cur = next + 2;
    }

    return 0;
}

int http_sanitize_path(const char *url_path, char *out_rel, size_t out_size) {
    if (!url_path || !out_rel || out_size < 12 || url_path[0] != '/') {
        return -1;
    }

    /* Strip query string or fragment */
    char clean[HTTP_PATH_MAX];
    size_t len = 0;
    while (url_path[len] != '\0' && url_path[len] != '?' && url_path[len] != '#') {
        if (len + 1 >= sizeof(clean)) {
            return -1;
        }
        clean[len] = url_path[len];
        len++;
    }
    clean[len] = '\0';

    /* Reject directory traversal or backslashes */
    if (strstr(clean, "..") != NULL || strchr(clean, '\\') != NULL) {
        return -1;
    }

    if (strcmp(clean, "/") == 0) {
        snprintf(out_rel, out_size, "index.html");
        return 0;
    }

    /* Skip leading '/' */
    if (strlen(clean + 1) >= out_size) {
        return -1;
    }
    snprintf(out_rel, out_size, "%s", clean + 1);
    return 0;
}

const char *http_mime_type(const char *path) {
    if (!path) {
        return "application/octet-stream";
    }
    const char *dot = strrchr(path, '.');
    if (!dot) {
        return "application/octet-stream";
    }
    if (strcmp(dot, ".html") == 0 || strcmp(dot, ".htm") == 0) return "text/html; charset=utf-8";
    if (strcmp(dot, ".css") == 0)  return "text/css; charset=utf-8";
    if (strcmp(dot, ".js") == 0)   return "application/javascript; charset=utf-8";
    if (strcmp(dot, ".json") == 0) return "application/json; charset=utf-8";
    if (strcmp(dot, ".txt") == 0)  return "text/plain; charset=utf-8";
    if (strcmp(dot, ".csv") == 0)  return "text/csv; charset=utf-8";
    if (strcmp(dot, ".svg") == 0)  return "image/svg+xml";
    if (strcmp(dot, ".png") == 0)  return "image/png";
    if (strcmp(dot, ".jpg") == 0 || strcmp(dot, ".jpeg") == 0) return "image/jpeg";
    return "application/octet-stream";
}

int http_format_header(char *out_buf, size_t buf_size,
                       int status_code, const char *status_text,
                       const char *content_type, size_t content_length) {
    int n = snprintf(out_buf, buf_size,
                     "HTTP/1.1 %d %s\r\n"
                     "Content-Type: %s\r\n"
                     "Content-Length: %lu\r\n"
                     "Connection: close\r\n"
                     "Server: C11-Embedded-HTTP/1.0\r\n"
                     "\r\n",
                     status_code, status_text, content_type,
                     (unsigned long)content_length);
    if (n < 0 || (size_t)n >= buf_size) {
        return -1;
    }
    return n;
}
