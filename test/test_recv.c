#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ffplayer.h"

static volatile LONG g_open = 0;
static volatile LONG g_fail = 0;
static volatile LONG g_conn = 0;
static volatile LONG g_disc = 0;

static void log_cb(int level, const char *msg)
{
    if (msg) printf("[LOG %d] %s", level, msg);
}

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcA(h, m, w, l);
}

int main(int argc, char **argv)
{
    const char *url  = argc > 1 ? argv[1] : "avkcp://127.0.0.1:8000";
    const char *snap = argc > 2 ? argv[2] : "snap.jpg";
    int wait_ms      = argc > 3 ? atoi(argv[3]) : 8000;

    setvbuf(stdout, NULL, _IONBF, 0);
    printf("test_recv: url=%s snap=%s wait=%d\n", url, snap, wait_ms);

    player_set_log_level(48);
    player_set_log_callback(log_cb);

    WNDCLASSA wc;
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "FanRecvTestCls";
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassA(&wc);
    HWND hwnd = CreateWindowExA(0, wc.lpszClassName, "fanrecv_test",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 720, 480,
        NULL, NULL, wc.hInstance, NULL);
    if (!hwnd) { printf("CreateWindow failed err=%lu\n", GetLastError()); return 2; }
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    PLAYER_INIT_PARAMS params;
    memset(&params, 0, sizeof(params));
    params.init_timeout = 4000;
    params.open_autoplay = 0;

    void *player = player_open((char*)url, hwnd, &params);
    printf("player_open -> %p\n", player);
    if (!player) return 3;

    DWORD t0 = GetTickCount();
    DWORD last = 0;
    int played = 0, snap_done = 0;

    while (GetTickCount() - t0 < (DWORD)wait_ms + 4000) {
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == MSG_FANPLAYER) {
                int id = (int)msg.wParam;
                printf("MSG_FANPLAYER id=0x%X (%c%c%c%c) t=%lu\n", id,
                    (char)(id >> 24), (char)(id >> 16), (char)(id >> 8), (char)id,
                    GetTickCount() - t0);
                if (id == MSG_OPEN_DONE) {
                    InterlockedExchange(&g_open, 1);
                    if (!played) { player_play(player); played = 1; printf("player_play called\n"); }
                } else if (id == MSG_OPEN_FAILED) {
                    InterlockedExchange(&g_fail, 1);
                } else if (id == MSG_STREAM_CONNECTED) {
                    InterlockedExchange(&g_conn, 1);
                } else if (id == MSG_STREAM_DISCONNECT) {
                    InterlockedExchange(&g_disc, 1);
                }
            } else {
                TranslateMessage(&msg);
                DispatchMessageA(&msg);
            }
        }
        if (g_fail) { printf("open failed!\n"); break; }

        DWORD now = GetTickCount();
        if (now - last >= 1000) {
            last = now;
            int vw = 0, vh = 0, dr = 0;
            int64_t pos = 0;
            player_getparam(player, PARAM_VIDEO_WIDTH, &vw);
            player_getparam(player, PARAM_VIDEO_HEIGHT, &vh);
            player_getparam(player, PARAM_DATARATE_VALUE, &dr);
            player_getparam(player, PARAM_MEDIA_POSITION, &pos);
            printf("t=%lu open=%d played=%d conn=%d disc=%d vw=%d vh=%d datarate=%d pos=%lld\n",
                now - t0, (int)g_open, played, (int)g_conn, (int)g_disc, vw, vh, dr, (long long)pos);
        }

        if (g_open && played && !snap_done && now - t0 > 3500) {
            int r = player_snapshot(player, (char*)snap, 0, 0, 2000);
            printf("player_snapshot(%s) ret=%d t=%lu\n", snap, r, now - t0);
            snap_done = 1;
        }
        if (g_open && snap_done && now - t0 > (DWORD)wait_ms) break;
        Sleep(5);
    }

    printf("closing player...\n");
    player_close(player);
    printf("closed. open=%d fail=%d\n", (int)g_open, (int)g_fail);
    DestroyWindow(hwnd);
    return g_open ? 0 : 4;
}
