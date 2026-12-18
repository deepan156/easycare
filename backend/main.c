#include "db.h"
#include "http.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <windows.h>

static volatile int g_running = 1;
static SOCKET g_listen_sock = INVALID_SOCKET;

static BOOL WINAPI console_ctrl_handler(DWORD ctrl_type) {
    if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_CLOSE_EVENT) {
        g_running = 0;
        if (g_listen_sock != INVALID_SOCKET) {
            closesocket(g_listen_sock);
            g_listen_sock = INVALID_SOCKET;
        }
        return TRUE;
    }
    return FALSE;
}

static int file_exists(const char *path) {
    DWORD attr = GetFileAttributesA(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

/* Finds the project folder containing frontend/index.html. */
static void resolve_project_paths(char *frontend_dir, size_t fsize, char *db_path, size_t dsize) {
    if (file_exists("frontend\\index.html")) {
        snprintf(frontend_dir, fsize, "frontend");
        snprintf(db_path, dsize, "hospital.db");
        return;
    }

    char exe_path[MAX_PATH] = {0};
    GetModuleFileNameA(NULL, exe_path, MAX_PATH);
    char *last_slash = strrchr(exe_path, '\\');
    if (last_slash) {
        *last_slash = '\0';
    }

    snprintf(frontend_dir, fsize, "%s\\frontend", exe_path);
    snprintf(db_path, dsize, "%s\\hospital.db", exe_path);
}

int main(int argc, char *argv[]) {
    int port = 8080;
    if (argc >= 2) {
        int p = atoi(argv[1]);
        if (p > 0 && p <= 65535) {
            port = p;
        }
    }

    char frontend_dir[MAX_PATH];
    char db_path[MAX_PATH];
    resolve_project_paths(frontend_dir, sizeof(frontend_dir), db_path, sizeof(db_path));

    if (!db_open(db_path)) {
        fprintf(stderr, "Error: Could not open database file '%s'.\n", db_path);
        return 1;
    }

    if (!db_init_schema_and_seed()) {
        fprintf(stderr, "Error: Could not initialize SQLite tables.\n");
        db_close();
        return 1;
    }

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "Error: Winsock initialization failed.\n");
        db_close();
        return 1;
    }

    g_listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (g_listen_sock == INVALID_SOCKET) {
        fprintf(stderr, "Error: Could not create server socket.\n");
        WSACleanup();
        db_close();
        return 1;
    }

    BOOL opt = TRUE;
    setsockopt(g_listen_sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); /* 127.0.0.1 */
    addr.sin_port = htons((u_short)port);

    if (bind(g_listen_sock, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        fprintf(stderr, "Error: Could not bind to port %d. Is another server already running?\n", port);
        closesocket(g_listen_sock);
        WSACleanup();
        db_close();
        return 1;
    }

    if (listen(g_listen_sock, 16) == SOCKET_ERROR) {
        fprintf(stderr, "Error: Could not listen on port %d.\n", port);
        closesocket(g_listen_sock);
        WSACleanup();
        db_close();
        return 1;
    }

    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);

    printf("=================================================\n");
    printf("  Easy Hospital Management System (C + SQLite)\n");
    printf("=================================================\n");
    printf("Database : %s\n", db_path);
    printf("Frontend : %s\n", frontend_dir);
    printf("Server   : http://localhost:%d\n", port);
    printf("Open the URL above in your browser.\n");
    printf("Press Ctrl+C to stop the server.\n\n");
    fflush(stdout);

    while (g_running) {
        struct sockaddr_in client_addr;
        int addr_len = sizeof(client_addr);
        SOCKET client_sock = accept(g_listen_sock, (struct sockaddr *)&client_addr, &addr_len);
        if (client_sock == INVALID_SOCKET) {
            if (!g_running) break;
            continue;
        }
        http_handle_client(client_sock, frontend_dir);
    }

    printf("\nShutting down Hospital Management Server...\n");
    if (g_listen_sock != INVALID_SOCKET) {
        closesocket(g_listen_sock);
    }
    WSACleanup();
    db_close();
    return 0;
}
