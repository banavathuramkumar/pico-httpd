#include "server.h"

#include <stdio.h>
#include <stdlib.h>

static void console_log(const char *msg, void *ctx) {
    (void)ctx;
    printf("%s\n", msg);
    fflush(stdout);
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

    if (server_net_init() != 0) {
        fprintf(stderr, "Network initialization failed.\n");
        return 1;
    }

    sock_t server_sock = server_listen_socket(port);
    if (server_sock == SOCK_INVALID) {
        fprintf(stderr, "Failed to bind/listen on port %d.\n", port);
        server_net_cleanup();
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
        server_handle_client(client, root_dir, console_log, NULL);
        sock_close(client);
    }

    sock_close(server_sock);
    server_net_cleanup();
    return 0;
}
