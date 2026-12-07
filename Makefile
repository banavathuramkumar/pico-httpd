CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c11 -O2 -Iinclude

ifeq ($(OS),Windows_NT)
  LDFLAGS = -lws2_32
  EXE = .exe
else
  LDFLAGS =
  EXE =
endif

SRC = src/http.c src/main.c

all: c_http_server$(EXE)

c_http_server$(EXE): $(SRC) include/http.h
	$(CC) $(CFLAGS) $(SRC) -o c_http_server$(EXE) $(LDFLAGS)

clean:
	rm -f c_http_server c_http_server.exe
