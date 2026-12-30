// From: somethingidk
#include "pages.h"
#include "../util.h"
#include <stdio.h>

enum { ID_NEW = 100, ID_COPY };
static HWND code, gen, copy, note;
static wchar_t current[5];

static void generate(void) {
    unsigned v;
    // Transponder digits only go from 0 to 7, so a code is four octal digits.
    do v = random_below(010000); while (v == 07500 || v == 07600 || v == 07700);
    swprintf(current, 5, L"%04o", v);
    SetWindowTextW(code, current);
}
static void create(Page *p) {
    code = ui_label(p, L"", F_HUGE, C_ACCENT);
    gen = ui_button(p->hwnd, ID_NEW, L"New code", B_PRIMARY);
    copy = ui_button(p->hwnd, ID_COPY, L"Copy", B_PLAIN);
    note = ui_label(p, L"Never gives 7500 (hijacking), 7600 (radio failure) or 7700 (emergency).", F_BODY, C_MUTED);
    generate();
}
static void layout(Page *p, int w, int h) {
    (void)h;
    ui_card(p, 32, 104, w - 64, 230);
    ui_place(code, 48, 122, 300, 88);
    ui_place(gen, 48, 226, 120, 38);
    ui_place(copy, 176, 226, 100, 38);
    ui_place(note, 48, 284, w - 96, 40);
}
static void command(Page *p, int id, int c) {
    (void)p; (void)c;
    if (id == ID_NEW || id == ID_ENTER) generate();
    else if (id == ID_COPY) copy_text(current);
}
Page page_squawk = { .title = L"Squawk code", .subtitle = L"Random transponder codes.",
    .create = create, .layout = layout, .command = command };
