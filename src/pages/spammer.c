// From: print spammer, baldi
#include "pages.h"
#include "../util.h"
#include <stdlib.h>
#include <string.h>

enum { ID_TEXT = 100, ID_GO, ID_BALDI, ID_OUT };
#define PER_TICK 5
#define KEEP 300
static HWND text, go, baldi, out, counter;
static bool on;
static unsigned long long total;
static int kept;

static void stop(Page *p) {
    KillTimer(p->hwnd, 1);
    on = false;
    SetWindowTextW(go, L"Start");
}
static void start(Page *p) {
    if (!GetWindowTextLengthW(text)) { ui_text(counter, L"Type something to spam first."); return; }
    SetWindowTextW(out, L"");
    total = 0;
    kept = 0;
    on = true;
    SetWindowTextW(go, L"Stop");
    SetTimer(p->hwnd, 1, 30, NULL);
}
static void timer(Page *p) {
    (void)p;
    wchar_t *s = get_text(text);
    size_t n = wcslen(s);
    wchar_t *chunk = calloc((n + 2) * PER_TICK + 1, sizeof *chunk);
    if (!chunk) abort();
    for (int i = 0; i < PER_TICK; i++) { wcscat(chunk, s); wcscat(chunk, L"\r\n"); }
    SendMessageW(out, WM_SETREDRAW, FALSE, 0);
    if (kept >= KEEP) { SetWindowTextW(out, L""); kept = 0; } // keeps memory use flat
    SendMessageW(out, EM_SETSEL, 0x7FFFFFFF, 0x7FFFFFFF);
    SendMessageW(out, EM_REPLACESEL, FALSE, (LPARAM)chunk);
    SendMessageW(out, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(out, NULL, TRUE);
    kept += PER_TICK;
    total += PER_TICK;
    ui_text(counter, L"%llu lines", total);
    free(chunk);
    free(s);
}
static void create(Page *p) {
    text = ui_edit(p, ID_TEXT, L"Text to spam", F_BODY);
    SendMessageW(text, EM_LIMITTEXT, 500, 0);
    go = ui_button(p->hwnd, ID_GO, L"Start", B_PRIMARY);
    baldi = ui_button(p->hwnd, ID_BALDI, L"Baldi", B_PLAIN);
    counter = ui_label(p, L"", F_BODY, C_MUTED);
    out = ui_memo(p, ID_OUT, true);
}
static void layout(Page *p, int w, int h) {
    ui_card(p, 32, 104, w - 64, h - 136);
    ui_place(text, 48, 120, w - 96 - 216, 42);
    ui_place(go, w - 48 - 208, 120, 100, 42);
    ui_place(baldi, w - 48 - 100, 120, 100, 42);
    ui_place(counter, 48, 174, w - 96, 22);
    ui_place(out, 48, 204, w - 96, h - 32 - 16 - 204);
}
static void command(Page *p, int id, int code) {
    (void)code;
    if (id == ID_GO || id == ID_ENTER) {
        if (on) stop(p);
        else { ui_color(out, C_TEXT); start(p); }
    } else if (id == ID_BALDI) {
        stop(p);
        SetWindowTextW(text, L"BALDI IS COMING");
        ui_color(out, C_BAD);
        start(p);
    }
}
Page page_spammer = { .group = L"Fun", .title = L"Text spammer", .subtitle = L"Prints a line over and over until you stop it.",
    .create = create, .layout = layout, .command = command, .timer = timer };
