CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c11 -O2 -Iinclude

ifeq ($(OS),Windows_NT)
  LDFLAGS = -lws2_32
  EXE = .exe
else
  LDFLAGS =
  EXE =
endif

all: c_http_server$(EXE)

c_http_server$(EXE): src/http.c src/main.c include/http.h
	$(CC) $(CFLAGS) src/http.c src/main.c -o c_http_server$(EXE) $(LDFLAGS)

test: src/http.c tests/test_http.c include/http.h
	$(CC) $(CFLAGS) src/http.c tests/test_http.c -o test_http$(EXE)
	./test_http$(EXE)

clean:
	rm -f c_http_server c_http_server.exe test_http test_http.exe
