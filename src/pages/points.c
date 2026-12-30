// From: points
#include "pages.h"

enum { ID_SUB = 100, ID_ADD, ID_SPAM, ID_RESET };
static HWND score, sub, add, spam, reset;
static long long points = 100;

static void show(void) { ui_text(score, L"%lld", points); }
static void create(Page *p) {
    score = ui_label(p, L"100", F_HUGE, C_ACCENT);
    add = ui_button(p->hwnd, ID_ADD, L"Add 1", B_PRIMARY);
    sub = ui_button(p->hwnd, ID_SUB, L"Subtract 1", B_PLAIN);
    reset = ui_button(p->hwnd, ID_RESET, L"Reset", B_PLAIN);
    spam = ui_button(p->hwnd, ID_SPAM, L"Spam points forever", B_TOGGLE);
}
static void layout(Page *p, int w, int h) {
    (void)h;
    ui_card(p, 32, 104, w - 64, 232);
    ui_place(score, 48, 122, w - 96, 88);
    ui_place(add, 48, 226, 110, 38);
    ui_place(sub, 166, 226, 120, 38);
    ui_place(reset, 294, 226, 100, 38);
    ui_place(spam, 48, 284, 260, 32);
}
static void timer(Page *p) { (void)p; points++; show(); }
static void command(Page *p, int id, int code) {
    (void)code;
    if (id == ID_ADD) points++;
    else if (id == ID_SUB) points--;
    else if (id == ID_RESET) points = 100;
    else if (id == ID_SPAM) {
        bool on = !ui_is_on(spam);
        ui_set_on(spam, on);
        if (on) SetTimer(p->hwnd, 1, 15, NULL); else KillTimer(p->hwnd, 1);
    }
    show();
}
Page page_points = { .title = L"Points", .subtitle = L"You have 100 points. Do what you want with them.",
    .create = create, .layout = layout, .command = command, .timer = timer };
