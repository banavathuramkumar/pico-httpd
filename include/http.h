#ifndef HTTP_H
#define HTTP_H

#include <stddef.h>

#define HTTP_METHOD_MAX 16
#define HTTP_PATH_MAX   512
#define HTTP_VER_MAX    16

typedef struct {
    char method[HTTP_METHOD_MAX];
    char path[HTTP_PATH_MAX];
    char version[HTTP_VER_MAX];
    size_t content_length;
    int keep_alive;
} HttpRequest;

/* Parses an HTTP/1.1 request line and headers from raw buffer.
 * Returns 0 on success, -1 on malformed request. */
int http_parse_request(const char *raw, size_t raw_len, HttpRequest *out_req);

/* Sanitizes a URL path (strips query string, rejects '..' traversal).
 * Writes relative filesystem path into out_rel (e.g. "/" -> "index.html").
 * Returns 0 on success, -1 if unsafe/invalid. */
int http_sanitize_path(const char *url_path, char *out_rel, size_t out_size);

/* Returns the MIME Content-Type string for a given file path. */
const char *http_mime_type(const char *path);

/* Formats an HTTP/1.1 status response header into out_buf.
 * Returns number of bytes written, or -1 if buffer is too small. */
int http_format_header(char *out_buf, size_t buf_size,
                       int status_code, const char *status_text,
                       const char *content_type, size_t content_length);

#endif /* HTTP_H */
