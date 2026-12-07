#ifndef SERVER_H
#define SERVER_H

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

typedef void (*ServerLogFn)(const char *msg, void *ctx);

/* Initializes OS socket subsystem (required on Windows). Returns 0 on success. */
int server_net_init(void);

/* Cleans up OS socket subsystem. */
void server_net_cleanup(void);

/* Creates, binds, and listens on a TCP socket. Returns SOCK_INVALID on error. */
sock_t server_listen_socket(int port);

/* Handles a single accepted client connection and logs the request. */
void server_handle_client(sock_t client, const char *root_dir,
                          ServerLogFn log_fn, void *log_ctx);

#endif /* SERVER_H */
