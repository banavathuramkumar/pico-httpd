# C11 Lightweight HTTP/1.1 Server

A lightweight, zero-dependency **HTTP/1.1 server** written in pure **C11** using low-level TCP sockets (`Winsock2` on Windows, `POSIX` sockets on Linux/macOS). Built for deterministic memory usage, strict buffer bounds checking, and clean modular separation.

---

## Features

- **Pure C11 Standard Library + OS Sockets:** Zero third-party libraries; compiles cleanly under `-Wall -Wextra -Werror -std=c11 -O2`.
- **HTTP/1.1 Request Parser (`src/http.c`):** Parses request method, URL path, protocol version, `Content-Length`, and `Connection` headers into fixed-size `HttpRequest` structs.
- **Static File Serving & Chunked Streaming:** Serves files from a configurable root directory (`www/` by default) using fixed `4096`-byte stack buffers (`FILE_CHUNK_SIZE`) with `GET` and `HEAD` support.
- **Security & Bounds Checking:**
  - Rejects directory traversal (`..`, `\`) with `403 Forbidden`.
  - Strips query strings/fragments cleanly and enforces `HTTP_PATH_MAX` / `HTTP_METHOD_MAX` limits.
- **MIME Type Resolution:** Automatically maps `.html`, `.css`, `.js`, `.json`, `.txt`, `.csv`, `.svg`, `.png`, and `.jpg` (defaults to `application/octet-stream`).
- **Health Check Endpoint:** Built-in `GET /health` returning JSON status (`200 OK`).
- **Automated Unit Tests:** Includes `tests/test_http.c` covering request parsing, malformed inputs, path sanitization, and MIME lookup.

---

## Project Structure

```text
c-http-server/
├── include/
│   └── http.h          # Public request struct, parser, and formatter APIs
├── src/
│   ├── http.c          # HTTP/1.1 parser, path sanitizer, MIME resolver, header formatter
│   └── main.c          # Cross-platform TCP socket server & connection loop
├── tests/
│   └── test_http.c     # Unit tests for parser, security, and MIME logic
├── www/
│   └── index.html      # Default served web page
├── Makefile
├── .gitignore
└── README.md
```

---

## Build & Run

### Build with `gcc`

**Windows (MinGW):**
```powershell
gcc -Wall -Wextra -Werror -std=c11 -O2 -Iinclude src/http.c src/main.c -o c_http_server.exe -lws2_32
```

**Linux / macOS:**
```bash
gcc -Wall -Wextra -Werror -std=c11 -O2 -Iinclude src/http.c src/main.c -o c_http_server
```

### Run the Server

```bash
./c_http_server 8080 www
```

Then test with `curl` or a browser:
```bash
curl http://localhost:8080/
curl http://localhost:8080/health
```

### Run Unit Tests

```bash
gcc -Wall -Wextra -Werror -std=c11 -O2 -Iinclude src/http.c tests/test_http.c -o test_http
./test_http
```

---

## Author

**Banavathu Ramkumar**  
- GitHub: [banavathuramkumar](https://github.com/banavathuramkumar)  
- Email: `banavathuramkumar@gmail.com`
