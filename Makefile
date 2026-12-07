CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c11 -O2 -Iinclude

ifeq ($(OS),Windows_NT)
  LDFLAGS = -lws2_32
  GUI_LDFLAGS = -mwindows -lws2_32 -lshell32
  EXE = .exe
  ALL_TARGETS = c_http_server$(EXE) pico_httpd_gui$(EXE)
else
  LDFLAGS =
  EXE =
  ALL_TARGETS = c_http_server$(EXE)
endif

SRC = src/http.c src/server.c src/main.c
GUI_SRC = src/http.c src/server.c src/gui_win32.c

all: $(ALL_TARGETS)

c_http_server$(EXE): $(SRC) include/http.h include/server.h
	$(CC) $(CFLAGS) $(SRC) -o c_http_server$(EXE) $(LDFLAGS)

pico_httpd_gui$(EXE): $(GUI_SRC) include/http.h include/server.h
	$(CC) $(CFLAGS) $(GUI_SRC) -o pico_httpd_gui$(EXE) $(GUI_LDFLAGS)

clean:
	rm -f c_http_server c_http_server.exe pico_httpd_gui.exe
