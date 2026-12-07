# pico-httpd — C11 Lightweight HTTP/1.1 Server (CLI + Win32 GUI)

A lightweight, zero-dependency **HTTP/1.1 server** written in pure **C11** using low-level TCP sockets (`Winsock2` on Windows, `POSIX` sockets on Linux/macOS). Includes both a **headless CLI server** and a **native Win32 desktop GUI** (`pico_httpd_gui.exe`) with zero third-party libraries.

---

## Features

- **Pure C11 Standard Library + OS APIs:** Zero external dependencies; compiles cleanly under `-Wall -Wextra -Werror -std=c11 -O2`.
- **Native Windows GUI (`src/gui_win32.c`):**
  - Configure **Port** and **Root Folder** directly in the window.
  - **Start Server** / **Stop Server** controls running the TCP accept loop on a dedicated background thread (`CreateThread`).
  - **Open in Browser** button (`ShellExecuteA`).
  - Live thread-safe scrolling **Request Log** (`PostMessageA`).
- **Headless CLI Server (`src/main.c`):** Cross-platform console binary for Windows, Linux, and macOS.
- **HTTP/1.1 Request Parser (`src/http.c`):** Parses request method, URL path, protocol version, `Content-Length`, and `Connection` headers into fixed-size `HttpRequest` structs.
- **Static File Serving & Chunked Streaming:** Serves files from `www/` using fixed `4096`-byte buffers (`FILE_CHUNK_SIZE`) with `GET` and `HEAD` support.
- **Security & Bounds Checking:** Rejects directory traversal (`..`, `\`) with `403 Forbidden` and enforces `HTTP_PATH_MAX` / `HTTP_METHOD_MAX` limits.
- **Health Check Endpoint:** Built-in `GET /health` returning JSON status (`200 OK`).

---

## Project Structure

```text
pico-httpd/
├── include/
│   ├── http.h          # HTTP request struct, parser, and formatter APIs
│   └── server.h        # Cross-platform TCP socket & client-handling APIs
├── src/
│   ├── http.c          # HTTP/1.1 parser, path sanitizer, MIME resolver, header formatter
│   ├── server.c        # Shared TCP socket & request-dispatch implementation
│   ├── main.c          # Headless CLI server entry point
│   └── gui_win32.c     # Native Win32 desktop GUI entry point (Windows)
├── www/
│   └── index.html      # Default served web page
├── Makefile
├── .gitignore
└── README.md
```

---

## Build & Run

### 1. Build Both CLI & Win32 GUI (Windows / MinGW)

```powershell
# CLI server
gcc -Wall -Wextra -Werror -std=c11 -O2 -Iinclude src/http.c src/server.c src/main.c -o c_http_server.exe -lws2_32

# Native Win32 GUI
gcc -Wall -Wextra -Werror -std=c11 -O2 -Iinclude src/http.c src/server.c src/gui_win32.c -o pico_httpd_gui.exe -mwindows -lws2_32 -lshell32
```

Or using `make`:
```bash
make
```

### 2. Run

- **GUI Mode (Windows):** Double-click `pico_httpd_gui.exe` (or run `.\pico_httpd_gui.exe`), set port/root folder, and click **Start Server**.
- **CLI Mode:**
  ```bash
  ./c_http_server 8080 www
  ```

### 3. Build on Linux / macOS (CLI)

```bash
gcc -Wall -Wextra -Werror -std=c11 -O2 -Iinclude src/http.c src/server.c src/main.c -o c_http_server
./c_http_server 8080 www
```

---

## Author

**Banavathu Ramkumar**  
- GitHub: [banavathuramkumar](https://github.com/banavathuramkumar)  
- Email: `banavathuramkumar@gmail.com`
