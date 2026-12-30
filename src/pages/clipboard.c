// From: systemmodifers/clipmgr.c
#include "pages.h"
#include "../util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ID_REC = 100, ID_LIST, ID_COPY, ID_CLEAR };
#define MAX_HISTORY 50
static HWND rec, list, copy, clear, note;
static wchar_t *items[MAX_HISTORY]; // newest first
static int count;

static void rebuild(void) {
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < count; i++) {
        wchar_t line[200], info[64];
        const wchar_t *s = items[i];
        while (*s && wcschr(L" \t\r\n", *s)) s++;
        int n = 0;
        for (; s[n] && n < 199; n++) line[n] = wcschr(L"\t\r\n", s[n]) ? L' ' : s[n];
        line[n] = 0;
        swprintf(info, 64, L"%d characters", (int)wcslen(items[i]));
        ui_list_add(list, n ? line : L"(blank space)", info);
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, NULL, TRUE);
}

void clipboard_changed(void) {
    // Password managers set this to ask history tools not to record.
    static UINT skip;
    if (!skip) skip = RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    if (IsClipboardFormatAvailable(skip) || !IsClipboardFormatAvailable(CF_UNICODETEXT)) return;
    if (!OpenClipboard(g_main)) return;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const wchar_t *t = h ? GlobalLock(h) : NULL;
    wchar_t *s = t ? _wcsdup(t) : NULL;
    if (t) GlobalUnlock(h);
    CloseClipboard();
    if (!s || !*s) { free(s); return; }
    int at = 0;
    while (at < count && wcscmp(items[at], s)) at++;
    if (at < count) free(items[at]);                    // seen before: move to the top
    else if (count == MAX_HISTORY) free(items[at = count - 1]);
    else at = count++;
    memmove(items + 1, items, (size_t)at * sizeof *items);
    items[0] = s;
    rebuild();
}

void clipboard_hotkey(void) {
    app_show_page(&page_clipboard);
    if (IsIconic(g_main)) ShowWindow(g_main, SW_RESTORE);
    SetForegroundWindow(g_main);
    SetFocus(list);
}

static void create(Page *p) {
    rec = ui_button(p->hwnd, ID_REC, L"Record what I copy", B_TOGGLE);
    note = ui_label(p, L"Turn on recording, then copy some text. Ctrl+Alt+V opens this page.", F_SMALL, C_MUTED);
    list = ui_list(p, ID_LIST);
    copy = ui_button(p->hwnd, ID_COPY, L"Copy selected", B_PRIMARY);
    clear = ui_button(p->hwnd, ID_CLEAR, L"Clear history", B_PLAIN);
}
static void layout(Page *p, int w, int h) {
    ui_card(p, 32, 104, w - 64, h - 136);
    ui_place(rec, 48, 120, 240, 32);
    ui_place(note, 48, 158, w - 96, 20);
    ui_place(list, 48, 186, w - 96, h - 32 - 16 - 50 - 186);
    ui_place(copy, 48, h - 32 - 16 - 38, 140, 38);
    ui_place(clear, 196, h - 32 - 16 - 38, 130, 38);
}
static void command(Page *p, int id, int code) {
    (void)p;
    if (id == ID_REC) {
        bool on = !ui_is_on(rec);
        if (on) {
            AddClipboardFormatListener(g_main);
            bool hk = RegisterHotKey(g_main, HK_CLIP, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'V');
            ui_text(note, hk ? L"Recording, up to 50 items. Ctrl+Alt+V opens this page. History is gone when you close the app."
                             : L"Recording, up to 50 items. Another app is using Ctrl+Alt+V, so that shortcut is off.");
        } else {
            RemoveClipboardFormatListener(g_main);
            UnregisterHotKey(g_main, HK_CLIP);
            ui_text(note, L"Recording is off.");
        }
        ui_set_on(rec, on);
    } else if (id == ID_COPY || id == ID_ENTER || (id == ID_LIST && code == LBN_DBLCLK)) {
        int i = (int)SendMessageW(list, LB_GETCURSEL, 0, 0);
        if (i >= 0 && i < count) ui_text(note, copy_text(items[i]) ? L"Copied. Paste it with Ctrl+V." : L"Could not copy. Try again.");
    } else if (id == ID_CLEAR) {
        while (count) free(items[--count]);
        rebuild();
    }
}
Page page_clipboard = { .title = L"Clipboard history", .subtitle = L"Get back text you copied earlier.",
    .create = create, .layout = layout, .command = command };
