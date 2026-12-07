#include "http.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_parse_get_request(void) {
    const char *raw =
        "GET /index.html HTTP/1.1\r\n"
        "Host: localhost:8080\r\n"
        "Connection: keep-alive\r\n"
        "\r\n";

    HttpRequest req;
    assert(http_parse_request(raw, strlen(raw), &req) == 0);
    assert(strcmp(req.method, "GET") == 0);
    assert(strcmp(req.path, "/index.html") == 0);
    assert(strcmp(req.version, "HTTP/1.1") == 0);
    assert(req.keep_alive == 1);
}

static void test_parse_post_content_length(void) {
    const char *raw =
        "POST /api/data HTTP/1.1\r\n"
        "Content-Length: 42\r\n"
        "\r\n";

    HttpRequest req;
    assert(http_parse_request(raw, strlen(raw), &req) == 0);
    assert(strcmp(req.method, "POST") == 0);
    assert(strcmp(req.path, "/api/data") == 0);
    assert(req.content_length == 42);
}

static void test_parse_malformed_request(void) {
    HttpRequest req;
    assert(http_parse_request("BADREQUEST\r\n\r\n", 14, &req) == -1);
    assert(http_parse_request("GET / HTTP/1.1", 14, &req) == -1);
}

static void test_sanitize_path(void) {
    char out[256];
    assert(http_sanitize_path("/", out, sizeof(out)) == 0);
    assert(strcmp(out, "index.html") == 0);

    assert(http_sanitize_path("/style.css?v=123", out, sizeof(out)) == 0);
    assert(strcmp(out, "style.css") == 0);

    assert(http_sanitize_path("/../etc/passwd", out, sizeof(out)) == -1);
    assert(http_sanitize_path("/..\\secret", out, sizeof(out)) == -1);
}

static void test_mime_types(void) {
    assert(strstr(http_mime_type("index.html"), "text/html") != NULL);
    assert(strstr(http_mime_type("app.js"), "application/javascript") != NULL);
    assert(strstr(http_mime_type("data.json"), "application/json") != NULL);
    assert(strcmp(http_mime_type("firmware.bin"), "application/octet-stream") == 0);
}

int main(void) {
    test_parse_get_request();
    test_parse_post_content_length();
    test_parse_malformed_request();
    test_sanitize_path();
    test_mime_types();
    printf("All HTTP parser & utility tests passed!\n");
    return 0;
}
