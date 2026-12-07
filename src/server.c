#include "server.h"
#include "http.h"

#include <stdio.h>
#include <string.h>

#define RECV_BUF_SIZE   8192
#define FILE_CHUNK_SIZE 4096

static void emit_log(ServerLogFn log_fn, void *ctx, const char *msg) {
    if (log_fn) {
        log_fn(msg, ctx);
    }
}

int server_net_init(void) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return -1;
    }
#endif
    return 0;
}

void server_net_cleanup(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

sock_t server_listen_socket(int port) {
    sock_t s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == SOCK_INVALID) {
        return SOCK_INVALID;
    }

    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)port);

    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        sock_close(s);
        return SOCK_INVALID;
    }

    if (listen(s, 16) != 0) {
        sock_close(s);
        return SOCK_INVALID;
    }

    return s;
}

static int send_all(sock_t sock, const char *data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = send(sock, data + sent, (int)(len - sent), 0);
        if (n <= 0) {
            return -1;
        }
        sent += (size_t)n;
    }
    return 0;
}

static void send_simple_response(sock_t client, int code, const char *status,
                                 const char *ctype, const char *body) {
    size_t body_len = strlen(body);
    char hdr[512];
    int hlen = http_format_header(hdr, sizeof(hdr), code, status, ctype, body_len);
    if (hlen > 0) {
        send_all(client, hdr, (size_t)hlen);
        send_all(client, body, body_len);
    }
}

static void serve_file(sock_t client, const char *root_dir, const char *rel_path,
                       int head_only, ServerLogFn log_fn, void *log_ctx) {
    char full_path[1024];
    snprintf(full_path, sizeof(full_path), "%s/%s", root_dir, rel_path);

    FILE *fp = fopen(full_path, "rb");
    if (!fp) {
        send_simple_response(client, 404, "Not Found", "text/plain; charset=utf-8",
                             "404 Not Found\n");
        emit_log(log_fn, log_ctx, "  -> 404 Not Found");
        return;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        send_simple_response(client, 500, "Internal Server Error", "text/plain; charset=utf-8",
                             "500 Internal Server Error\n");
        return;
    }
    long fsize = ftell(fp);
    if (fsize < 0) {
        fclose(fp);
        send_simple_response(client, 500, "Internal Server Error", "text/plain; charset=utf-8",
                             "500 Internal Server Error\n");
        return;
    }
    rewind(fp);

    char hdr[512];
    int hlen = http_format_header(hdr, sizeof(hdr), 200, "OK",
                                  http_mime_type(full_path), (size_t)fsize);
    if (hlen > 0) {
        send_all(client, hdr, (size_t)hlen);
    }

    if (!head_only) {
        char chunk[FILE_CHUNK_SIZE];
        size_t n;
        while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0) {
            if (send_all(client, chunk, n) != 0) {
                break;
            }
        }
    }

    fclose(fp);
    emit_log(log_fn, log_ctx, "  -> 200 OK");
}

void server_handle_client(sock_t client, const char *root_dir,
                          ServerLogFn log_fn, void *log_ctx) {
    char buf[RECV_BUF_SIZE];
    int received = recv(client, buf, sizeof(buf) - 1, 0);
    if (received <= 0) {
        return;
    }
    buf[received] = '\0';

    HttpRequest req;
    if (http_parse_request(buf, (size_t)received, &req) != 0) {
        send_simple_response(client, 400, "Bad Request", "text/plain; charset=utf-8",
                             "400 Bad Request\n");
        emit_log(log_fn, log_ctx, "[HTTP] Malformed request -> 400");
        return;
    }

    char log_line[640];
    snprintf(log_line, sizeof(log_line), "[HTTP] %s %s %s", req.method, req.path, req.version);
    emit_log(log_fn, log_ctx, log_line);

    if (strcmp(req.path, "/health") == 0) {
        send_simple_response(client, 200, "OK", "application/json; charset=utf-8",
                             "{\"status\":\"ok\",\"server\":\"c11-http\"}\n");
        emit_log(log_fn, log_ctx, "  -> 200 OK (health)");
        return;
    }

    if (strcmp(req.method, "GET") == 0 || strcmp(req.method, "HEAD") == 0) {
        char rel[HTTP_PATH_MAX];
        if (http_sanitize_path(req.path, rel, sizeof(rel)) != 0) {
            send_simple_response(client, 403, "Forbidden", "text/plain; charset=utf-8",
                                 "403 Forbidden\n");
            emit_log(log_fn, log_ctx, "  -> 403 Forbidden");
            return;
        }
        serve_file(client, root_dir, rel, strcmp(req.method, "HEAD") == 0, log_fn, log_ctx);
    } else {
        send_simple_response(client, 405, "Method Not Allowed", "text/plain; charset=utf-8",
                             "405 Method Not Allowed\n");
        emit_log(log_fn, log_ctx, "  -> 405 Method Not Allowed");
    }
}
