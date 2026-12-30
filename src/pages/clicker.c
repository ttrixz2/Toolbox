// From: untitled6 (AutoClicker)
#include "pages.h"
#include "../util.h"
#include <mmsystem.h>
#include <stdlib.h>

enum { ID_ENABLE = 100, ID_MS, ID_HK = 110 };
static HWND enable, lMs, ms, lKey, seg[4], state, help;
static int hotkey; // F6 + hotkey
static volatile LONG interval = 2;
static HANDLE thread, quit; // quit wakes the thread so stopping is instant

static DWORD WINAPI click_loop(void *arg) {
    (void)arg;
    INPUT in[2] = { { .type = INPUT_MOUSE, .mi.dwFlags = MOUSEEVENTF_LEFTDOWN },
                    { .type = INPUT_MOUSE, .mi.dwFlags = MOUSEEVENTF_LEFTUP } };
    timeBeginPeriod(1); // otherwise Windows rounds short sleeps up to ~15 ms
    do {
        POINT pt;
        // Never click inside Toolbox itself.
        if (GetCursorPos(&pt) && GetAncestor(WindowFromPoint(pt), GA_ROOT) != g_main)
            SendInput(2, in, sizeof *in);
    } while (WaitForSingleObject(quit, (DWORD)interval) == WAIT_TIMEOUT);
    timeEndPeriod(1);
    return 0;
}

static void show_state(void) {
    if (thread) { ui_color(state, C_GOOD); ui_text(state, L"Clicking"); }
    else if (ui_is_on(enable)) { ui_color(state, C_ACCENT); ui_text(state, L"Ready. Press F%d to start", 6 + hotkey); }
    else { ui_color(state, C_MUTED); ui_text(state, L"Off"); }
}
static void stop(void) {
    if (!thread) return;
    SetEvent(quit);
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
    thread = NULL;
    UnregisterHotKey(g_main, HK_CLICK_STOP);
}
static bool arm(void) {
    UnregisterHotKey(g_main, HK_CLICK_TOGGLE);
    return RegisterHotKey(g_main, HK_CLICK_TOGGLE, MOD_NOREPEAT, (UINT)(VK_F6 + hotkey));
}
void clicker_hotkey(int id) {
    if (thread || id == HK_CLICK_STOP) stop();
    else {
        if (!quit) quit = CreateEventW(NULL, TRUE, FALSE, NULL);
        ResetEvent(quit);
        thread = CreateThread(NULL, 0, click_loop, NULL, 0, NULL);
        if (thread) RegisterHotKey(g_main, HK_CLICK_STOP, 0, VK_ESCAPE);
    }
    show_state();
}
void clicker_shutdown(void) { stop(); }

static void create(Page *p) {
    enable = ui_button(p->hwnd, ID_ENABLE, L"Turn on the hotkey", B_TOGGLE);
    state = ui_label(p, L"Off", F_BIG, C_MUTED);
    lMs = ui_label(p, L"Milliseconds between clicks", F_SMALL, C_MUTED);
    ms = ui_edit(p, ID_MS, NULL, F_BODY);
    SetWindowLongW(ms, GWL_STYLE, GetWindowLongW(ms, GWL_STYLE) | ES_NUMBER);
    SendMessageW(ms, EM_LIMITTEXT, 6, 0);
    SetWindowTextW(ms, L"2");
    lKey = ui_label(p, L"Start and stop with", F_SMALL, C_MUTED);
    for (int i = 0; i < 4; i++) {
        wchar_t t[] = { L'F', (wchar_t)(L'6' + i), 0 };
        seg[i] = ui_button(p->hwnd, ID_HK + i, t, B_SEGMENT);
    }
    ui_select(p, ID_HK, 4, 0);
    help = ui_label(p, L"Esc always stops it. It won\u2019t click inside this window. "
                       L"2 ms is up to about 500 clicks a second.", F_BODY, C_MUTED);
}
static void layout(Page *p, int w, int h) {
    (void)h;
    ui_card(p, 32, 104, w - 64, 276);
    ui_place(enable, 48, 122, 240, 32);
    ui_place(state, 48, 168, w - 96, 36);
    ui_place(lMs, 48, 222, 200, 20);
    ui_place(ms, 48, 244, 180, 38);
    ui_place(lKey, 260, 222, 200, 20);
    for (int i = 0; i < 4; i++) ui_place(seg[i], 260 + i * 60, 244, 52, 38);
    ui_place(help, 48, 304, w - 96, 60);
}
static void command(Page *p, int id, int code) {
    if (id == ID_ENABLE) {
        bool on = !ui_is_on(enable);
        stop();
        if (on && !arm()) {
            ui_color(state, C_BAD);
            ui_text(state, L"Another app is using F%d. Pick a different key.", 6 + hotkey);
            return;
        }
        if (!on) UnregisterHotKey(g_main, HK_CLICK_TOGGLE);
        ui_set_on(enable, on);
        show_state();
    } else if (id == ID_MS && code == EN_CHANGE) {
        wchar_t *s = get_text(ms);
        long v = wcstol(s, NULL, 10);
        InterlockedExchange(&interval, v < 1 ? 1 : v);
        free(s);
    } else if (id >= ID_HK && id < ID_HK + 4) {
        stop();
        hotkey = id - ID_HK;
        ui_select(p, ID_HK, 4, hotkey);
        if (ui_is_on(enable) && !arm()) ui_set_on(enable, false);
        show_state();
    }
}
Page page_clicker = { .group = L"Windows", .title = L"Autoclicker",
    .subtitle = L"Left-clicks wherever your mouse is.",
    .create = create, .layout = layout, .command = command };
