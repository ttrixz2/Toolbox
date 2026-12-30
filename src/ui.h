// Small UI toolkit: theme, fonts, custom-drawn buttons and page layout.
// All sizes passed to ui_* functions are in 96-DPI units and get scaled.
#ifndef UI_H
#define UI_H

#include <windows.h>
#include <stdbool.h>

#define C_BG      RGB(24, 27, 33)
#define C_SIDEBAR RGB(18, 20, 25)
#define C_CARD    RGB(32, 36, 44)
#define C_FIELD   RGB(21, 24, 30)
#define C_LINE    RGB(52, 58, 70)
#define C_TEXT    RGB(234, 236, 240)
#define C_MUTED   RGB(158, 167, 182)
#define C_ACCENT  RGB(242, 169, 59)
#define C_ONACC   RGB(32, 22, 4)
#define C_GOOD    RGB(112, 200, 140)
#define C_BAD     RGB(245, 124, 112)

enum { F_BODY, F_BOLD, F_SMALL, F_TITLE, F_BIG, F_HUGE, F_MONO, F_COUNT };
enum { B_PRIMARY, B_PLAIN, B_SEGMENT, B_TOGGLE, B_NAV, B_KEY };

#define MAX_CARDS 4
#define ID_ENTER IDOK // sent to a page when Enter is pressed

typedef struct Page Page;
struct Page {
    const wchar_t *group;    // sidebar heading, NULL = same group as previous
    const wchar_t *title;
    const wchar_t *subtitle;
    void (*create)(Page *p);
    void (*layout)(Page *p, int w, int h); // w/h of the area below the header
    void (*command)(Page *p, int id, int code);
    void (*timer)(Page *p);
    void (*shown)(Page *p, bool visible); // the page was opened or left
    void (*message)(Page *p, UINT msg, WPARAM w, LPARAM l);
    // filled in by the toolkit
    HWND hwnd, nav, lblTitle, lblSub;
    RECT cards[MAX_CARDS];
    int cardCount;
};

extern HWND g_main;

void ui_init(void);
void ui_set_dpi(int dpi);
bool ui_animate(void); // draws one animation frame, false when nothing is moving
// Page change: call ui_fade_from before swapping and ui_fade_start after.
// `blank` fades from the plain background instead of what's on screen.
void ui_fade_from(HWND parent, RECT area, bool blank);
void ui_fade_start(void);
int  ui_scale(int v);
HFONT ui_font(int font);
void ui_page_create(Page *p, HWND parent);
void ui_page_refresh_fonts(HWND parent);

HWND ui_label(Page *p, const wchar_t *text, int font, COLORREF color);
HWND ui_label_on_bg(Page *p, const wchar_t *text, int font, COLORREF color);
HWND ui_button(HWND parent, int id, const wchar_t *text, int kind);
HWND ui_edit(Page *p, int id, const wchar_t *placeholder, int font);
HWND ui_memo(Page *p, int id, bool readOnly);
HWND ui_list(Page *p, int id);

void ui_place(HWND h, int x, int y, int w, int hgt);
void ui_card(Page *p, int x, int y, int w, int h);

void ui_color(HWND label, COLORREF color);
void ui_text(HWND h, const wchar_t *fmt, ...);
void ui_set_on(HWND button, bool on);
bool ui_is_on(HWND button);
void ui_select(Page *p, int firstId, int count, int selected);
void ui_list_add(HWND list, const wchar_t *title, const wchar_t *detail);

bool ui_draw_item(const DRAWITEMSTRUCT *d);
#endif
