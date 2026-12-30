// From: systemmodifers/tiler.c
#include "pages.h"
#include <dwmapi.h>

enum { ID_ENABLE = 100 };
enum { LEFT_HALF, RIGHT_HALF, MAXIMIZE, TOP_LEFT, TOP_RIGHT, BOTTOM_LEFT, BOTTOM_RIGHT, TILE_COUNT };
static const struct { UINT mods, vk; const wchar_t *keys, *what; } T[TILE_COUNT] = {
    { MOD_CONTROL | MOD_ALT, VK_LEFT,  L"Ctrl + Alt + Left",  L"Left half" },
    { MOD_CONTROL | MOD_ALT, VK_RIGHT, L"Ctrl + Alt + Right", L"Right half" },
    { MOD_CONTROL | MOD_ALT, VK_UP,    L"Ctrl + Alt + Up",    L"Maximize" },
    { MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_LEFT,  L"Ctrl + Alt + Shift + Left",  L"Top left quarter" },
    { MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_RIGHT, L"Ctrl + Alt + Shift + Right", L"Top right quarter" },
    { MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_DOWN,  L"Ctrl + Alt + Shift + Down",  L"Bottom left quarter" },
    { MOD_CONTROL | MOD_ALT | MOD_SHIFT, VK_UP,    L"Ctrl + Alt + Shift + Up",    L"Bottom right quarter" },
};
static HWND enable, status, keys[TILE_COUNT], what[TILE_COUNT];

void tiler_hotkey(int id) {
    int m = id - HK_TILE;
    HWND h = GetForegroundWindow();
    if (m < 0 || m >= TILE_COUNT || !h || h == GetShellWindow() ||
        !(GetWindowLongW(h, GWL_STYLE) & WS_THICKFRAME)) return;
    if (m == MAXIMIZE) { ShowWindow(h, SW_MAXIMIZE); return; }

    MONITORINFO mi = { .cbSize = sizeof mi };
    GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
    RECT r = mi.rcWork;
    int midX = (r.left + r.right) / 2, midY = (r.top + r.bottom) / 2;
    if (m == LEFT_HALF || m == TOP_LEFT || m == BOTTOM_LEFT) r.right = midX; else r.left = midX;
    if (m == TOP_LEFT || m == TOP_RIGHT) r.bottom = midY;
    if (m == BOTTOM_LEFT || m == BOTTOM_RIGHT) r.top = midY;

    ShowWindow(h, SW_RESTORE);
    // Windows have an invisible border; allow for it so tiles touch.
    RECT full, seen;
    GetWindowRect(h, &full);
    if (SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &seen, sizeof seen))) {
        r.left -= seen.left - full.left;
        r.top -= seen.top - full.top;
        r.right += full.right - seen.right;
        r.bottom += full.bottom - seen.bottom;
    }
    SetWindowPos(h, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER);
}
static void create(Page *p) {
    enable = ui_button(p->hwnd, ID_ENABLE, L"Turn on shortcuts", B_TOGGLE);
    status = ui_label(p, L"Shortcuts are off.", F_BODY, C_MUTED);
    for (int i = 0; i < TILE_COUNT; i++) {
        keys[i] = ui_label(p, T[i].keys, F_MONO, C_TEXT);
        what[i] = ui_label(p, T[i].what, F_BODY, C_MUTED);
    }
}
static void layout(Page *p, int w, int h) {
    (void)h;
    ui_card(p, 32, 104, w - 64, 108 + TILE_COUNT * 32);
    ui_place(enable, 48, 122, 220, 32);
    ui_place(status, 284, 128, w - 332, 22);
    for (int i = 0; i < TILE_COUNT; i++) {
        ui_place(keys[i], 48, 178 + i * 32, 250, 24);
        ui_place(what[i], 310, 178 + i * 32, 240, 24);
    }
}
static void command(Page *p, int id, int code) {
    (void)p; (void)code;
    if (id != ID_ENABLE) return;
    bool on = !ui_is_on(enable);
    int taken = 0;
    for (int i = 0; i < TILE_COUNT; i++) {
        if (!on) UnregisterHotKey(g_main, HK_TILE + i);
        else if (!RegisterHotKey(g_main, HK_TILE + i, T[i].mods | MOD_NOREPEAT, T[i].vk)) taken++;
    }
    ui_set_on(enable, on);
    ui_color(status, taken ? C_BAD : on ? C_GOOD : C_MUTED);
    if (taken) ui_text(status, L"%d shortcut(s) are already used by another app.", taken);
    else ui_text(status, on ? L"On. They work in any window." : L"Shortcuts are off.");
}
Page page_tiler = { .title = L"Window tiler", .subtitle = L"Snap the active window with the keyboard.",
    .create = create, .layout = layout, .command = command };
