#include "http.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef SOCKET sock_t;
  #define SOCK_INVALID INVALID_SOCKET
  #define sock_close closesocket
#else
  #include <arpa/inet.h>
  #include <netinet/in.h>
  #include <sys/socket.h>
  #include <unistd.h>
  typedef int sock_t;
  #define SOCK_INVALID (-1)
  #define sock_close close
#endif

#define RECV_BUF_SIZE 8192
#define FILE_CHUNK_SIZE 4096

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

static void serve_file(sock_t client, const char *root_dir, const char *rel_path, int head_only) {
    char full_path[1024];
    snprintf(full_path, sizeof(full_path), "%s/%s", root_dir, rel_path);

    FILE *fp = fopen(full_path, "rb");
    if (!fp) {
        send_simple_response(client, 404, "Not Found", "text/plain; charset=utf-8",
                             "404 Not Found\n");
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
}

static void handle_client(sock_t client, const char *root_dir) {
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
        return;
    }

    printf("[HTTP] %s %s %s\n", req.method, req.path, req.version);

    if (strcmp(req.path, "/health") == 0) {
        send_simple_response(client, 200, "OK", "application/json; charset=utf-8",
                             "{\"status\":\"ok\",\"server\":\"c11-http\"}\n");
        return;
    }

    if (strcmp(req.method, "GET") == 0 || strcmp(req.method, "HEAD") == 0) {
        char rel[HTTP_PATH_MAX];
        if (http_sanitize_path(req.path, rel, sizeof(rel)) != 0) {
            send_simple_response(client, 403, "Forbidden", "text/plain; charset=utf-8",
                                 "403 Forbidden\n");
            return;
        }
        serve_file(client, root_dir, rel, strcmp(req.method, "HEAD") == 0);
    } else {
        send_simple_response(client, 405, "Method Not Allowed", "text/plain; charset=utf-8",
                             "405 Method Not Allowed\n");
    }
}

int main(int argc, char **argv) {
    int port = 8080;
    const char *root_dir = "www";

    if (argc >= 2) {
        port = atoi(argv[1]);
        if (port <= 0 || port > 65535) {
            fprintf(stderr, "Invalid port: %s\n", argv[1]);
            return 1;
        }
    }
    if (argc >= 3) {
        root_dir = argv[2];
    }

#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup failed.\n");
        return 1;
    }
#endif

    sock_t server_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server_sock == SOCK_INVALID) {
        fprintf(stderr, "Failed to create socket.\n");
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    int opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)port);

    if (bind(server_sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        fprintf(stderr, "Bind failed on port %d.\n", port);
        sock_close(server_sock);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    if (listen(server_sock, 16) != 0) {
        fprintf(stderr, "Listen failed.\n");
        sock_close(server_sock);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }

    printf("C11 HTTP Server listening on http://localhost:%d (root: %s)\n", port, root_dir);
    fflush(stdout);

    while (1) {
        struct sockaddr_in client_addr;
#ifdef _WIN32
        int client_len = (int)sizeof(client_addr);
#else
        socklen_t client_len = sizeof(client_addr);
#endif
        sock_t client = accept(server_sock, (struct sockaddr *)&client_addr, &client_len);
        if (client == SOCK_INVALID) {
            continue;
        }
        handle_client(client, root_dir);
        sock_close(client);
    }

    sock_close(server_sock);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
