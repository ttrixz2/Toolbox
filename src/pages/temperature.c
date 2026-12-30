// From: idkwhattonamethis
#include "pages.h"
#include "../util.h"
#include <math.h>
#include <stdlib.h>

enum { ID_TEMP = 100 };
static HWND label, temp, verdict, celsius;

static void create(Page *p) {
    label = ui_label(p, L"Temperature in \u00B0F", F_SMALL, C_MUTED);
    temp = ui_edit(p, ID_TEMP, L"72", F_BIG);
    SendMessageW(temp, EM_LIMITTEXT, 8, 0);
    verdict = ui_label(p, L"", F_BIG, C_TEXT);
    celsius = ui_label(p, L"", F_BODY, C_MUTED);
}
static void layout(Page *p, int w, int h) {
    (void)h;
    ui_card(p, 32, 104, w - 64, 214);
    ui_place(label, 48, 120, 200, 20);
    ui_place(temp, 48, 144, 180, 52);
    ui_place(verdict, 48, 216, w - 96, 36);
    ui_place(celsius, 48, 260, w - 96, 24);
}
static void command(Page *p, int id, int code) {
    (void)p;
    if (id != ID_TEMP || code != EN_CHANGE) return;
    wchar_t *s = get_text(temp), *end;
    double t = wcstod(s, &end);
    while (*end == L' ') end++;
    if (end == s || *end || !isfinite(t)) {
        ui_text(verdict, L"");
        ui_text(celsius, *s ? L"Enter a number." : L"");
    } else {
        ui_color(verdict, t > 80 ? C_BAD : t < 60 ? RGB(120, 180, 250) : t == 80 ? C_ACCENT : C_GOOD);
        ui_text(verdict, L"%ls", t > 80 ? L"TURN ON YOUR AC FOR GOD SAKES" : t == 80 ? L"maybe its hot"
                                : t < 60 ? L"ITS SO COLD WEAR A COAT!" : L"nice out");
        ui_text(celsius, L"%.1f \u00B0C", (t - 32) * 5 / 9);
    }
    free(s);
}
Page page_temperature = { .title = L"Temperature", .subtitle = L"Is it hot or not?",
    .create = create, .layout = layout, .command = command };
