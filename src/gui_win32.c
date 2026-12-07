#ifdef _WIN32

#include "server.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IDC_PORT_EDIT   101
#define IDC_ROOT_EDIT   102
#define IDC_START_BTN   103
#define IDC_STOP_BTN    104
#define IDC_OPEN_BTN    105
#define IDC_STATUS_LBL  106
#define IDC_LOG_EDIT    107

#define WM_APP_LOG      (WM_APP + 1)

typedef struct {
    HWND hwnd;
    HWND port_edit;
    HWND root_edit;
    HWND start_btn;
    HWND stop_btn;
    HWND open_btn;
    HWND status_lbl;
    HWND log_edit;

    HANDLE thread;
    volatile LONG running;
    sock_t listen_sock;
    int port;
    char root_dir[512];
} GuiState;

static GuiState g_gui;

static void gui_post_log(const char *msg, void *ctx) {
    HWND hwnd = (HWND)ctx;
    if (!hwnd || !msg) {
        return;
    }
    size_t len = strlen(msg);
    char *copy = (char *)malloc(len + 1);
    if (copy) {
        memcpy(copy, msg, len + 1);
        if (!PostMessageA(hwnd, WM_APP_LOG, 0, (LPARAM)copy)) {
            free(copy);
        }
    }
}

static void append_log_text(HWND log_edit, const char *line) {
    int len = GetWindowTextLengthA(log_edit);
    if (len > 24000) {
        SetWindowTextA(log_edit, "");
        len = 0;
    }
    SendMessageA(log_edit, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessageA(log_edit, EM_REPLACESEL, FALSE, (LPARAM)line);
    SendMessageA(log_edit, EM_REPLACESEL, FALSE, (LPARAM)"\r\n");
}

static DWORD WINAPI server_thread_proc(LPVOID param) {
    (void)param;
    char msg[640];
    snprintf(msg, sizeof(msg), "Server listening on http://localhost:%d (root: %s)",
             g_gui.port, g_gui.root_dir);
    gui_post_log(msg, g_gui.hwnd);

    while (InterlockedCompareExchange(&g_gui.running, 1, 1) == 1) {
        struct sockaddr_in client_addr;
        int client_len = (int)sizeof(client_addr);
        sock_t client = accept(g_gui.listen_sock, (struct sockaddr *)&client_addr, &client_len);
        if (client == SOCK_INVALID) {
            break;
        }
        server_handle_client(client, g_gui.root_dir, gui_post_log, g_gui.hwnd);
        sock_close(client);
    }

    gui_post_log("Server stopped.", g_gui.hwnd);
    return 0;
}

static void start_server(void) {
    if (g_gui.running) {
        return;
    }

    char port_buf[16];
    GetWindowTextA(g_gui.port_edit, port_buf, sizeof(port_buf));
    int port = atoi(port_buf);
    if (port <= 0 || port > 65535) {
        MessageBoxA(g_gui.hwnd, "Please enter a valid port (1 - 65535).",
                    "Invalid Port", MB_ICONWARNING);
        return;
    }

    GetWindowTextA(g_gui.root_edit, g_gui.root_dir, sizeof(g_gui.root_dir));
    if (g_gui.root_dir[0] == '\0') {
        snprintf(g_gui.root_dir, sizeof(g_gui.root_dir), "www");
        SetWindowTextA(g_gui.root_edit, g_gui.root_dir);
    }

    g_gui.listen_sock = server_listen_socket(port);
    if (g_gui.listen_sock == SOCK_INVALID) {
        MessageBoxA(g_gui.hwnd, "Failed to bind port. It may already be in use.",
                    "Socket Error", MB_ICONERROR);
        return;
    }

    g_gui.port = port;
    InterlockedExchange(&g_gui.running, 1);
    g_gui.thread = CreateThread(NULL, 0, server_thread_proc, NULL, 0, NULL);
    if (!g_gui.thread) {
        InterlockedExchange(&g_gui.running, 0);
        sock_close(g_gui.listen_sock);
        g_gui.listen_sock = SOCK_INVALID;
        MessageBoxA(g_gui.hwnd, "Failed to start server thread.", "Error", MB_ICONERROR);
        return;
    }

    EnableWindow(g_gui.start_btn, FALSE);
    EnableWindow(g_gui.port_edit, FALSE);
    EnableWindow(g_gui.root_edit, FALSE);
    EnableWindow(g_gui.stop_btn, TRUE);
    EnableWindow(g_gui.open_btn, TRUE);

    char status[128];
    snprintf(status, sizeof(status), "Status: Running on http://localhost:%d", port);
    SetWindowTextA(g_gui.status_lbl, status);
}

static void stop_server(void) {
    if (!g_gui.running) {
        return;
    }

    InterlockedExchange(&g_gui.running, 0);
    if (g_gui.listen_sock != SOCK_INVALID) {
        sock_close(g_gui.listen_sock);
        g_gui.listen_sock = SOCK_INVALID;
    }
    if (g_gui.thread) {
        WaitForSingleObject(g_gui.thread, 2000);
        CloseHandle(g_gui.thread);
        g_gui.thread = NULL;
    }

    EnableWindow(g_gui.start_btn, TRUE);
    EnableWindow(g_gui.port_edit, TRUE);
    EnableWindow(g_gui.root_edit, TRUE);
    EnableWindow(g_gui.stop_btn, FALSE);
    EnableWindow(g_gui.open_btn, FALSE);
    SetWindowTextA(g_gui.status_lbl, "Status: Stopped");
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_gui.hwnd = hwnd;
            HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

            HWND lbl1 = CreateWindowA("STATIC", "Port:", WS_CHILD | WS_VISIBLE,
                                      16, 18, 40, 20, hwnd, NULL, NULL, NULL);
            g_gui.port_edit = CreateWindowA("EDIT", "8080",
                                            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER,
                                            60, 15, 70, 24, hwnd, (HMENU)IDC_PORT_EDIT, NULL, NULL);

            HWND lbl2 = CreateWindowA("STATIC", "Root Folder:", WS_CHILD | WS_VISIBLE,
                                      145, 18, 75, 20, hwnd, NULL, NULL, NULL);
            g_gui.root_edit = CreateWindowA("EDIT", "www",
                                            WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                                            225, 15, 220, 24, hwnd, (HMENU)IDC_ROOT_EDIT, NULL, NULL);

            g_gui.start_btn = CreateWindowA("BUTTON", "Start Server",
                                            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                            16, 52, 110, 28, hwnd, (HMENU)IDC_START_BTN, NULL, NULL);
            g_gui.stop_btn = CreateWindowA("BUTTON", "Stop Server",
                                           WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_DISABLED,
                                           136, 52, 110, 28, hwnd, (HMENU)IDC_STOP_BTN, NULL, NULL);
            g_gui.open_btn = CreateWindowA("BUTTON", "Open in Browser",
                                           WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_DISABLED,
                                           256, 52, 130, 28, hwnd, (HMENU)IDC_OPEN_BTN, NULL, NULL);

            g_gui.status_lbl = CreateWindowA("STATIC", "Status: Stopped", WS_CHILD | WS_VISIBLE,
                                             16, 90, 420, 20, hwnd, (HMENU)IDC_STATUS_LBL, NULL, NULL);

            g_gui.log_edit = CreateWindowA("EDIT", "",
                                           WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL |
                                           ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
                                           16, 116, 550, 230, hwnd, (HMENU)IDC_LOG_EDIT, NULL, NULL);

            HWND controls[] = {lbl1, g_gui.port_edit, lbl2, g_gui.root_edit,
                               g_gui.start_btn, g_gui.stop_btn, g_gui.open_btn,
                               g_gui.status_lbl, g_gui.log_edit};
            for (size_t i = 0; i < sizeof(controls) / sizeof(controls[0]); i++) {
                SendMessageA(controls[i], WM_SETFONT, (WPARAM)font, TRUE);
            }
            return 0;
        }

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case IDC_START_BTN:
                    start_server();
                    return 0;
                case IDC_STOP_BTN:
                    stop_server();
                    return 0;
                case IDC_OPEN_BTN: {
                    char url[128];
                    snprintf(url, sizeof(url), "http://localhost:%d/", g_gui.port);
                    ShellExecuteA(hwnd, "open", url, NULL, NULL, SW_SHOWNORMAL);
                    return 0;
                }
            }
            break;

        case WM_APP_LOG: {
            char *text = (char *)lParam;
            if (text) {
                append_log_text(g_gui.log_edit, text);
                free(text);
            }
            return 0;
        }

        case WM_DESTROY:
            stop_server();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;

    if (server_net_init() != 0) {
        MessageBoxA(NULL, "Winsock initialization failed.", "Error", MB_ICONERROR);
        return 1;
    }

    memset(&g_gui, 0, sizeof(g_gui));
    g_gui.listen_sock = SOCK_INVALID;

    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hInstance;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = "PicoHttpdGuiWnd";

    if (!RegisterClassA(&wc)) {
        server_net_cleanup();
        return 1;
    }

    HWND hwnd = CreateWindowExA(
        0, wc.lpszClassName, "pico-httpd — C11 HTTP/1.1 Server",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 598, 400,
        NULL, NULL, hInstance, NULL);

    if (!hwnd) {
        server_net_cleanup();
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    server_net_cleanup();
    return 0;
}

#endif /* _WIN32 */
