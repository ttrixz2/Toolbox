#include "ui.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { K_LABEL, K_BUTTON, K_EDIT, K_MEMO, K_LIST };

// Things that glide between 0 and 1 instead of switching instantly.
// A_ON is also the focus outline of edits and lists, and the colour change of labels.
enum { A_HOVER, A_ON, A_PRESS, A_COUNT };

// Extra data attached to every control the toolkit creates.
typedef struct Ctl Ctl;
struct Ctl {
    int kind, font, style;
    COLORREF color, back, from; // from = the colour a label is fading away from
    bool hover, on;
    RECT frame; // rounded box drawn behind edits and lists
    HWND hwnd;
    double pos[A_COUNT], goal[A_COUNT];
    bool moving;
    Ctl *next; // next control that is moving
};

static int g_dpi = 96;
static HFONT g_fonts[F_COUNT];
static HBRUSH g_brBg, g_brCard, g_brField;

static Ctl *ctl(HWND h) { return (Ctl *)GetWindowLongPtrW(h, GWLP_USERDATA); }

int ui_scale(int v) { return MulDiv(v, g_dpi, 96); }
HFONT ui_font(int f) { return g_fonts[f]; }

void ui_set_dpi(int dpi) {
    static const struct { int size, weight; const wchar_t *face; } spec[F_COUNT] = {
        [F_BODY]  = { 15, FW_NORMAL,   L"Segoe UI" },
        [F_BOLD]  = { 15, FW_SEMIBOLD, L"Segoe UI" },
        [F_SMALL] = { 13, FW_NORMAL,   L"Segoe UI" },
        [F_TITLE] = { 28, FW_SEMIBOLD, L"Segoe UI" },
        [F_BIG]   = { 24, FW_NORMAL,   L"Segoe UI" },
        [F_HUGE]  = { 72, FW_SEMIBOLD, L"Consolas" },
        [F_MONO]  = { 15, FW_NORMAL,   L"Consolas" },
    };
    g_dpi = dpi;
    for (int i = 0; i < F_COUNT; i++) {
        if (g_fonts[i]) DeleteObject(g_fonts[i]);
        g_fonts[i] = CreateFontW(-ui_scale(spec[i].size), 0, 0, 0, spec[i].weight, 0, 0, 0,
                                 DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, spec[i].face);
    }
}

// ---------------------------------------------------------------- animation

#define FADE_MS 160.0
static Ctl *g_moving;
static HWND g_fade;       // picture of the previous page, fading out over the new one
static double g_fadeLeft; // 1 = just started, 0 = done
static LONGLONG g_lastStep;
static UINT_PTR g_timer;

static LONGLONG ticks(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }

// Starts and stops softly.
static double ease(double t) { return t * t * (3 - 2 * t); }

// Follows "Animation effects" in Windows settings.
static bool animations_on(void) {
    BOOL on = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
    return on;
}

static void redraw(Ctl *c) {
    if (c->kind >= K_EDIT) InvalidateRect(GetParent(c->hwnd), &c->frame, FALSE); // the page draws the outline
    else InvalidateRect(c->hwnd, NULL, FALSE);
}

static void set_fade(double left) {
    BLENDFUNCTION b = { AC_SRC_OVER, 0, (BYTE)(255 * ease(left)), 0 };
    UpdateLayeredWindow(g_fade, NULL, NULL, NULL, NULL, NULL, 0, &b, ULW_ALPHA);
}

static void step(void) {
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    LONGLONG now = ticks();
    double ms = (double)(now - g_lastStep) * 1000 / (double)freq.QuadPart;
    g_lastStep = now;
    for (Ctl **at = &g_moving; *at;) {
        Ctl *c = *at;
        bool busy = false;
        for (int i = 0; i < A_COUNT; i++) {
            // Reacts quickly, settles slowly.
            double d = ms / (i == A_ON ? 180 : c->goal[i] > c->pos[i] ? 90 : 200);
            if (c->pos[i] < c->goal[i]) c->pos[i] = fmin(c->pos[i] + d, c->goal[i]);
            else c->pos[i] = fmax(c->pos[i] - d, c->goal[i]);
            if (c->pos[i] != c->goal[i]) busy = true;
        }
        redraw(c);
        if (busy) at = &c->next;
        else { *at = c->next; c->moving = false; }
    }
    if (g_fadeLeft > 0) {
        g_fadeLeft -= ms / FADE_MS;
        if (g_fadeLeft > 0) set_fade(g_fadeLeft);
        else ShowWindow(g_fade, SW_HIDE);
    }
    if (!g_moving && g_fadeLeft <= 0 && g_timer) { KillTimer(NULL, g_timer); g_timer = 0; }
}

static void CALLBACK on_timer(HWND h, UINT m, UINT_PTR id, DWORD t) {
    (void)h; (void)m; (void)id; (void)t;
    step();
}

static void wake(void) {
    if (g_timer) return;
    g_lastStep = ticks();
    // The main loop does the frames. The timer covers message boxes and window
    // dragging, when Windows runs its own loop instead of ours.
    g_timer = SetTimer(NULL, 0, 15, on_timer);
}

bool ui_animate(void) {
    if (!g_moving && g_fadeLeft <= 0) return false;
    if (FAILED(DwmFlush())) Sleep(10); // waits for the screen's next frame
    step();
    return true;
}

static void glide(Ctl *c, int what, double goal) {
    if (c->goal[what] == goal && c->pos[what] == goal) return;
    c->goal[what] = goal;
    if (!IsWindowVisible(c->hwnd) || !animations_on()) {
        c->pos[what] = goal;
        redraw(c);
    } else if (!c->moving) {
        wake();
        c->moving = true;
        c->next = g_moving;
        g_moving = c;
    }
}

void ui_fade_from(HWND parent, RECT area, bool blank) {
    int w = area.right - area.left, h = area.bottom - area.top;
    if (w <= 0 || h <= 0 || !IsWindowVisible(parent) || IsIconic(parent) || !animations_on()) return;
    if (!g_fade) // WS_EX_TRANSPARENT lets clicks through to the new page
        g_fade = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOPARENTNOTIFY, L"ToolboxPage", L"",
                                 WS_CHILD | WS_DISABLED, 0, 0, 0, 0, parent, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_fade) return;
    HDC dc = GetDCEx(parent, NULL, DCX_CACHE); // unlike GetDC, this one includes child windows
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    if (blank) {
        RECT all = { 0, 0, w, h };
        FillRect(mem, &all, g_brBg);
    } else BitBlt(mem, 0, 0, w, h, dc, area.left, area.top, SRCCOPY);
    SetWindowPos(g_fade, HWND_TOP, area.left, area.top, w, h, SWP_NOACTIVATE);
    SIZE size = { w, h };
    POINT zero = { 0, 0 };
    BLENDFUNCTION b = { AC_SRC_OVER, 0, 255, 0 };
    BOOL ok = UpdateLayeredWindow(g_fade, NULL, NULL, &size, mem, &zero, 0, &b, ULW_ALPHA);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(parent, dc);
    if (!ok) { ShowWindow(g_fade, SW_HIDE); g_fadeLeft = 0; return; }
    SetWindowPos(g_fade, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    wake();
    g_fadeLeft = 1;
}

void ui_fade_start(void) {
    if (g_fadeLeft <= 0) return;
    SetWindowPos(g_fade, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    g_lastStep = ticks(); // time spent opening the page doesn't eat into the fade
}

// ---------------------------------------------------------------- drawing

// Off-screen copy of an area. Drawing there first avoids flicker.
typedef struct { HDC to, dc; RECT r; HBITMAP bmp; HGDIOBJ oldBmp, oldFont; } Buffer;

static HDC buffer_begin(Buffer *b, HDC to, RECT r) {
    b->to = to;
    b->r = r;
    b->dc = CreateCompatibleDC(to);
    b->bmp = CreateCompatibleBitmap(to, r.right - r.left, r.bottom - r.top);
    b->oldBmp = SelectObject(b->dc, b->bmp);
    b->oldFont = GetCurrentObject(b->dc, OBJ_FONT);
    SetWindowOrgEx(b->dc, r.left, r.top, NULL); // same coordinates as the real thing
    return b->dc;
}
static void buffer_end(Buffer *b) {
    BitBlt(b->to, b->r.left, b->r.top, b->r.right - b->r.left, b->r.bottom - b->r.top,
           b->dc, b->r.left, b->r.top, SRCCOPY);
    SelectObject(b->dc, b->oldFont);
    SelectObject(b->dc, b->oldBmp);
    DeleteObject(b->bmp);
    DeleteDC(b->dc);
}

static COLORREF mix(COLORREF a, COLORREF b, double t) {
    return RGB((int)(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t),
               (int)(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t),
               (int)(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t));
}

static void fill(HDC dc, int l, int t, int r, int b, COLORREF c) {
    RECT rc = { l, t, r, b };
    SetDCBrushColor(dc, c);
    FillRect(dc, &rc, GetStockObject(DC_BRUSH));
}

// Filled rounded rectangle with smooth corners. `under` is the colour behind it.
static void round_fill(HDC dc, RECT r, int rad, COLORREF c, COLORREF under) {
    int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) return;
    if (rad > w / 2) rad = w / 2;
    if (rad > h / 2) rad = h / 2;
    fill(dc, r.left, r.top + rad, r.right, r.bottom - rad, c);
    for (int y = 0; y < rad; y++) {
        int x = 0;
        for (; x < rad; x++) {
            double dx = rad - x - 0.5, dy = rad - y - 0.5;
            double cover = rad + 0.5 - sqrt(dx * dx + dy * dy);
            if (cover <= 0) continue; // outside the curve
            if (cover >= 1) break;    // the rest of the row is solid
            COLORREF px = mix(under, c, cover);
            SetPixelV(dc, r.left + x, r.top + y, px);
            SetPixelV(dc, r.right - 1 - x, r.top + y, px);
            SetPixelV(dc, r.left + x, r.bottom - 1 - y, px);
            SetPixelV(dc, r.right - 1 - x, r.bottom - 1 - y, px);
        }
        fill(dc, r.left + x, r.top + y, r.right - x, r.top + y + 1, c);
        fill(dc, r.left + x, r.bottom - 1 - y, r.right - x, r.bottom - y, c);
    }
}

static void round_box(HDC dc, RECT r, int rad, COLORREF c, COLORREF line, COLORREF under) {
    int t = ui_scale(1);
    round_fill(dc, r, rad, line, under);
    InflateRect(&r, -t, -t);
    round_fill(dc, r, rad - t, c, line);
}

static COLORREF parent_back(HWND h) { Ctl *c = ctl(h); return c->back; }

static void draw_button(const DRAWITEMSTRUCT *d, Ctl *c) {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    wchar_t text[128];
    bool down = d->itemState & ODS_SELECTED, off = d->itemState & ODS_DISABLED;
    bool focus = (d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT);
    COLORREF under = parent_back(d->hwndItem), bg = C_CARD, fg = C_TEXT, line = C_LINE;
    int rad = ui_scale(7), font = F_BODY;
    UINT align = DT_CENTER;
    if (down) c->pos[A_PRESS] = 1; // even the quickest click shows
    glide(c, A_PRESS, down);
    double hover = ease(c->pos[A_HOVER]), on = ease(c->pos[A_ON]), press = ease(c->pos[A_PRESS]);

    GetWindowTextW(d->hwndItem, text, 128);
    fill(dc, r.left, r.top, r.right, r.bottom, under);

    switch (c->style) {
        case B_PRIMARY:
            bg = mix(mix(C_ACCENT, RGB(255, 255, 255), 0.15 * hover), mix(C_ACCENT, 0, 0.15), press);
            fg = C_ONACC; line = bg; font = !wcscmp(text, L"=") ? F_BIG : F_BOLD;
            break;
        case B_NAV:
            bg = mix(mix(C_SIDEBAR, C_CARD, 0.6 * hover), C_CARD, on);
            fg = mix(C_MUTED, C_TEXT, on); line = bg; align = DT_LEFT;
            font = c->on ? F_BOLD : F_BODY;
            break;
        case B_SEGMENT:
            bg = mix(mix(C_CARD, C_LINE, 0.5 * hover), mix(C_CARD, C_ACCENT, 0.18), on);
            fg = mix(C_MUTED, C_ACCENT, on); line = mix(C_LINE, C_ACCENT, on);
            font = c->on ? F_BOLD : F_BODY;
            break;
        case B_TOGGLE: {
            int h = ui_scale(22), w = ui_scale(40), pad = ui_scale(3);
            int top = (r.top + r.bottom - h) / 2;
            RECT track = { r.left + ui_scale(2), top, r.left + ui_scale(2) + w, top + h };
            COLORREF tc = mix(mix(C_LINE, C_MUTED, 0.4 * hover), C_ACCENT, on);
            if (focus) {
                RECT ring = track;
                InflateRect(&ring, ui_scale(2), ui_scale(2));
                round_fill(dc, ring, h, C_TEXT, under);
                under = C_TEXT;
            }
            round_fill(dc, track, h / 2, tc, under);
            int k = h - 2 * pad, kx = track.left + pad + (int)lround((w - 2 * pad - k) * on);
            RECT knob = { kx, top + pad, kx + k, top + pad + k };
            round_fill(dc, knob, k / 2, mix(C_TEXT, C_ONACC, on), tc);
            r.left = track.right + ui_scale(12);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, C_TEXT);
            SelectObject(dc, ui_font(F_BODY));
            DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
            return;
        }
        default:
            bg = mix(mix(C_CARD, C_LINE, 0.4 + 0.4 * hover), C_FIELD, press);
            if (c->style == B_KEY) font = F_BIG;
            break;
    }
    if (off) { fg = mix(fg, bg, 0.55); }
    if (focus) line = C_TEXT;
    round_box(dc, r, rad, bg, line, under);
    if (c->style == B_NAV && on > 0) { // the marker grows out from the middle
        int mid = (r.top + r.bottom) / 2, half = (int)lround(((r.bottom - r.top) / 2 - ui_scale(9)) * on);
        fill(dc, r.left, mid - half, r.left + ui_scale(3), mid + half, C_ACCENT);
    }
    if (align == DT_LEFT) r.left += ui_scale(14);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, fg);
    SelectObject(dc, ui_font(font));
    DrawTextW(dc, text, -1, &r, align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

// List rows are stored as "title\tdetail".
static void draw_row(const DRAWITEMSTRUCT *d) {
    RECT r = d->rcItem;
    bool sel = d->itemState & ODS_SELECTED;
    COLORREF bg = sel ? mix(C_FIELD, C_ACCENT, 0.18) : C_FIELD;
    fill(d->hDC, r.left, r.top, r.right, r.bottom, bg);
    if (d->itemID == (UINT)-1) return;
    LRESULT len = SendMessageW(d->hwndItem, LB_GETTEXTLEN, d->itemID, 0);
    wchar_t *s = len >= 0 ? malloc((len + 1) * sizeof *s) : NULL;
    if (!s) return;
    SendMessageW(d->hwndItem, LB_GETTEXT, d->itemID, (LPARAM)s);
    wchar_t *detail = wcschr(s, L'\t');
    if (detail) *detail++ = 0;
    UINT f = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
    int mid = (r.top + r.bottom) / 2;
    RECT a = { r.left + ui_scale(10), r.top + ui_scale(4), r.right - ui_scale(10), mid + ui_scale(1) };
    RECT b = { a.left, mid, a.right, r.bottom - ui_scale(4) };
    SetBkMode(d->hDC, TRANSPARENT);
    SelectObject(d->hDC, ui_font(F_BODY));
    SetTextColor(d->hDC, C_TEXT);
    DrawTextW(d->hDC, s, -1, &a, f);
    if (detail) {
        SelectObject(d->hDC, ui_font(F_SMALL));
        SetTextColor(d->hDC, C_MUTED);
        DrawTextW(d->hDC, detail, -1, &b, f);
    }
    fill(d->hDC, r.left, r.bottom - 1, r.right, r.bottom, C_CARD);
    free(s);
}

bool ui_draw_item(const DRAWITEMSTRUCT *d) {
    Ctl *c = ctl(d->hwndItem);
    if (!c) return false;
    Buffer b;
    DRAWITEMSTRUCT copy = *d;
    copy.hDC = buffer_begin(&b, d->hDC, d->rcItem);
    if (d->CtlType == ODT_LISTBOX) draw_row(&copy);
    else draw_button(&copy, c);
    buffer_end(&b);
    return true;
}

// ---------------------------------------------------------------- controls

static LRESULT CALLBACK button_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    Ctl *c = (Ctl *)ref;
    (void)id;
    switch (m) {
        case WM_MOUSEMOVE:
            if (!c->hover) {
                TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h, 0 };
                TrackMouseEvent(&t);
                c->hover = true;
                glide(c, A_HOVER, 1);
            }
            break;
        case WM_MOUSELEAVE:
            c->hover = false;
            glide(c, A_HOVER, 0);
            break;
        case WM_LBUTTONDBLCLK: // fast clicking counts as separate clicks
            m = WM_LBUTTONDOWN;
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_HAND));
            return TRUE;
    }
    return DefSubclassProc(h, m, w, l);
}

// Labels draw themselves in one go, so text that changes often doesn't flicker.
static LRESULT CALLBACK label_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    Ctl *c = (Ctl *)ref;
    (void)id;
    switch (m) {
        case WM_SETTEXT: { // the normal handler would erase and draw straight away
            LRESULT ok = DefWindowProcW(h, m, w, l);
            InvalidateRect(h, NULL, FALSE);
            return ok;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            wchar_t text[1024];
            RECT r;
            HDC to = BeginPaint(h, &ps);
            GetClientRect(h, &r);
            if (r.right && r.bottom) {
                Buffer b;
                HDC dc = buffer_begin(&b, to, r);
                GetWindowTextW(h, text, 1024);
                fill(dc, 0, 0, r.right, r.bottom, c->back);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, mix(c->from, c->color, ease(c->pos[A_ON])));
                SelectObject(dc, ui_font(c->font));
                DrawTextW(dc, text, -1, &r, DT_WORDBREAK | DT_EXPANDTABS | DT_NOPREFIX);
                buffer_end(&b);
            }
            EndPaint(h, &ps);
            return 0;
        }
    }
    return DefSubclassProc(h, m, w, l);
}

// Rows cover their own background, so only the empty space below them is erased.
static LRESULT CALLBACK list_proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR ref) {
    (void)id; (void)ref;
    if (m == WM_ERASEBKGND) {
        RECT all, last;
        GetClientRect(h, &all);
        int n = (int)SendMessageW(h, LB_GETCOUNT, 0, 0);
        if (n > 0 && SendMessageW(h, LB_GETITEMRECT, n - 1, (LPARAM)&last) != LB_ERR) all.top = last.bottom;
        if (all.top < all.bottom) FillRect((HDC)w, &all, g_brField);
        return 1;
    }
    return DefSubclassProc(h, m, w, l);
}

static HWND make(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style, int id, Ctl proto) {
    Ctl *c = malloc(sizeof *c);
    if (!c) abort();
    *c = proto;
    HWND h = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0,
                             parent, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    c->hwnd = h;
    SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)c);
    SendMessageW(h, WM_SETFONT, (WPARAM)ui_font(c->font), 0);
    return h;
}

HWND ui_label(Page *p, const wchar_t *text, int font, COLORREF color) {
    HWND h = make(p->hwnd, L"STATIC", text, SS_NOPREFIX, 0,
                  (Ctl){ .kind = K_LABEL, .font = font, .color = color, .from = color, .back = C_CARD });
    SetWindowSubclass(h, label_proc, 1, (DWORD_PTR)ctl(h));
    return h;
}

HWND ui_label_on_bg(Page *p, const wchar_t *text, int font, COLORREF color) {
    HWND h = ui_label(p, text, font, color);
    ctl(h)->back = C_BG;
    return h;
}

HWND ui_button(HWND parent, int id, const wchar_t *text, int kind) {
    HWND h = make(parent, L"BUTTON", text, WS_TABSTOP | BS_OWNERDRAW, id,
                  (Ctl){ .kind = K_BUTTON, .font = F_BODY, .style = kind,
                         .back = kind == B_NAV ? C_SIDEBAR : C_CARD });
    SetWindowSubclass(h, button_proc, 1, (DWORD_PTR)ctl(h));
    return h;
}

HWND ui_edit(Page *p, int id, const wchar_t *placeholder, int font) {
    HWND h = make(p->hwnd, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, id,
                  (Ctl){ .kind = K_EDIT, .font = font, .color = C_TEXT, .back = C_FIELD });
    if (placeholder) SendMessageW(h, EM_SETCUEBANNER, TRUE, (LPARAM)placeholder);
    return h;
}

HWND ui_memo(Page *p, int id, bool readOnly) {
    HWND h = make(p->hwnd, L"EDIT", L"",
                  WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL |
                  (readOnly ? ES_READONLY : ES_WANTRETURN), id,
                  (Ctl){ .kind = K_MEMO, .font = F_MONO, .color = C_TEXT, .back = C_FIELD });
    SetWindowTheme(h, L"DarkMode_Explorer", NULL);
    SendMessageW(h, EM_LIMITTEXT, 0, 0);
    return h;
}

HWND ui_list(Page *p, int id) {
    HWND h = make(p->hwnd, L"LISTBOX", L"",
                  WS_TABSTOP | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS |
                  LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, id,
                  (Ctl){ .kind = K_LIST, .font = F_BODY, .color = C_TEXT, .back = C_FIELD });
    SetWindowTheme(h, L"DarkMode_Explorer", NULL);
    SendMessageW(h, LB_SETITEMHEIGHT, 0, ui_scale(48));
    SetWindowSubclass(h, list_proc, 1, 0);
    return h;
}

static HDWP g_batch; // while a page is laid out, its controls all move together

void ui_place(HWND h, int x, int y, int w, int hgt) {
    Ctl *c = ctl(h);
    if (w < 0) w = 0;
    if (hgt < 0) hgt = 0;
    RECT r = { ui_scale(x), ui_scale(y), ui_scale(x + w), ui_scale(y + hgt) };
    c->frame = r;
    if (c->kind == K_EDIT) {
        // Centre the single text line inside its box.
        HDC dc = GetDC(h);
        TEXTMETRICW tm;
        HGDIOBJ old = SelectObject(dc, ui_font(c->font));
        GetTextMetricsW(dc, &tm);
        SelectObject(dc, old);
        ReleaseDC(h, dc);
        InflateRect(&r, -ui_scale(12), 0);
        r.top += (r.bottom - r.top - tm.tmHeight) / 2;
        r.bottom = r.top + tm.tmHeight;
    } else if (c->kind == K_MEMO) {
        InflateRect(&r, -ui_scale(4), -ui_scale(8));
        r.left += ui_scale(8);
    } else if (c->kind == K_LIST) {
        InflateRect(&r, -ui_scale(4), -ui_scale(4));
    }
    RECT now;
    GetWindowRect(h, &now);
    MapWindowPoints(NULL, GetParent(h), (POINT *)&now, 2);
    if (EqualRect(&now, &r)) return; // already there, no need to redraw
    UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS;
    if (g_batch) g_batch = DeferWindowPos(g_batch, h, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, flags);
    else SetWindowPos(h, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, flags);
}

void ui_card(Page *p, int x, int y, int w, int h) {
    if (p->cardCount < MAX_CARDS)
        p->cards[p->cardCount++] = (RECT){ ui_scale(x), ui_scale(y), ui_scale(x + w), ui_scale(y + h) };
}

void ui_color(HWND h, COLORREF color) {
    Ctl *c = ctl(h);
    if (c->color == color) return;
    if (c->kind == K_LABEL) {
        c->from = mix(c->from, c->color, ease(c->pos[A_ON]));
        c->color = color;
        c->pos[A_ON] = 0;
        glide(c, A_ON, 1);
    } else {
        c->color = color;
        InvalidateRect(h, NULL, TRUE);
    }
}

void ui_text(HWND h, const wchar_t *fmt, ...) {
    wchar_t buf[1024];
    va_list a;
    va_start(a, fmt);
    _vsnwprintf(buf, 1023, fmt, a);
    va_end(a);
    buf[1023] = 0;
    SetWindowTextW(h, buf);
}

void ui_set_on(HWND h, bool on) {
    if (ctl(h)->on == on) return;
    ctl(h)->on = on;
    glide(ctl(h), A_ON, on);
}
bool ui_is_on(HWND h) { return ctl(h)->on; }

void ui_select(Page *p, int firstId, int count, int selected) {
    for (int i = 0; i < count; i++) ui_set_on(GetDlgItem(p->hwnd, firstId + i), i == selected);
}

void ui_list_add(HWND list, const wchar_t *title, const wchar_t *detail) {
    size_t n = wcslen(title) + wcslen(detail) + 2;
    wchar_t *s = malloc(n * sizeof *s);
    if (!s) return;
    wcscpy(s, title);
    for (wchar_t *c = s; *c; c++) if (*c == L'\t') *c = L' ';
    wcscat(s, L"\t");
    wcscat(s, detail);
    SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)s);
    free(s);
}

// ---------------------------------------------------------------- pages

static void paint_page(Page *p, HWND h) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT r = ps.rcPaint, hit; // only the part that changed
    if (IsRectEmpty(&r)) { EndPaint(h, &ps); return; }
    Buffer b;
    HDC mem = buffer_begin(&b, dc, r);
    fill(mem, r.left, r.top, r.right, r.bottom, C_BG);
    for (int i = 0; i < p->cardCount; i++) round_fill(mem, p->cards[i], ui_scale(12), C_CARD, C_BG);
    for (HWND c = GetWindow(h, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        Ctl *k = ctl(c);
        if (!k || k->kind < K_EDIT || !(GetWindowLongW(c, GWL_STYLE) & WS_VISIBLE)) continue;
        if (!IntersectRect(&hit, &k->frame, &r)) continue;
        round_box(mem, k->frame, ui_scale(7), C_FIELD, mix(C_LINE, C_ACCENT, ease(k->pos[A_ON])), C_CARD);
    }
    buffer_end(&b);
    EndPaint(h, &ps);
}

static LRESULT CALLBACK page_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Page *p = (Page *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!p) return DefWindowProcW(h, m, w, l);
    switch (m) {
        case WM_SIZE: {
            if (!LOWORD(l)) return 0;
            int cw = MulDiv(LOWORD(l), 96, g_dpi), ch = MulDiv(HIWORD(l), 96, g_dpi);
            p->cardCount = 0;
            g_batch = BeginDeferWindowPos(24);
            ui_place(p->lblTitle, 32, 24, cw - 64, 38);
            ui_place(p->lblSub, 32, 64, cw - 64, 22);
            p->layout(p, cw, ch);
            HDWP batch = g_batch;
            g_batch = NULL;
            if (batch) EndDeferWindowPos(batch);
            InvalidateRect(h, NULL, FALSE);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: paint_page(p, h); return 0;
        case WM_DRAWITEM: return ui_draw_item((DRAWITEMSTRUCT *)l);
        case WM_MEASUREITEM: ((MEASUREITEMSTRUCT *)l)->itemHeight = ui_scale(48); return TRUE;
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            Ctl *c = ctl((HWND)l);
            if (!c) return (LRESULT)g_brField;
            SetTextColor((HDC)w, c->color);
            SetBkColor((HDC)w, c->back);
            return (LRESULT)(c->back == C_BG ? g_brBg : c->back == C_CARD ? g_brCard : g_brField);
        }
        case WM_COMMAND: {
            Ctl *c = l ? ctl((HWND)l) : NULL;
            int code = HIWORD(w);
            if (c && ((c->kind == K_LIST && (code == LBN_SETFOCUS || code == LBN_KILLFOCUS)) ||
                      (c->kind != K_LIST && (code == EN_SETFOCUS || code == EN_KILLFOCUS) && c->kind != K_BUTTON))) {
                glide(c, A_ON, code == (c->kind == K_LIST ? LBN_SETFOCUS : EN_SETFOCUS));
                return 0;
            }
            if (c && c->kind == K_BUTTON && code != BN_CLICKED) return 0;
            if (p->command) p->command(p, LOWORD(w), code);
            return 0;
        }
        case WM_SHOWWINDOW: if (p->shown) p->shown(p, w); break;
        case WM_TIMER: if (p->timer) p->timer(p); return 0;
    }
    if (m >= WM_APP && p->message) { p->message(p, m, w, l); return 0; }
    return DefWindowProcW(h, m, w, l);
}

void ui_init(void) {
    INITCOMMONCONTROLSEX ic = { sizeof ic, ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&ic);
    g_brBg = CreateSolidBrush(C_BG);
    g_brCard = CreateSolidBrush(C_CARD);
    g_brField = CreateSolidBrush(C_FIELD);
    WNDCLASSW wc = { .lpfnWndProc = page_proc, .hInstance = GetModuleHandleW(NULL),
                     .lpszClassName = L"ToolboxPage", .hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW) };
    RegisterClassW(&wc);
}

void ui_page_create(Page *p, HWND parent) {
    p->hwnd = CreateWindowExW(WS_EX_CONTROLPARENT, L"ToolboxPage", L"", WS_CHILD | WS_CLIPCHILDREN,
                              0, 0, 0, 0, parent, NULL, GetModuleHandleW(NULL), NULL);
    p->lblTitle = ui_label_on_bg(p, p->title, F_TITLE, C_TEXT);
    p->lblSub = ui_label_on_bg(p, p->subtitle, F_BODY, C_MUTED);
    p->create(p);
    SetWindowLongPtrW(p->hwnd, GWLP_USERDATA, (LONG_PTR)p);
}

static BOOL CALLBACK refont(HWND h, LPARAM l) {
    (void)l;
    wchar_t cls[32];
    GetClassNameW(h, cls, 32);
    if (!wcscmp(cls, L"ToolboxPage")) return TRUE;
    Ctl *c = ctl(h);
    if (c) {
        SendMessageW(h, WM_SETFONT, (WPARAM)ui_font(c->font), TRUE);
        if (c->kind == K_LIST) SendMessageW(h, LB_SETITEMHEIGHT, 0, ui_scale(48));
    }
    return TRUE;
}
void ui_page_refresh_fonts(HWND parent) { EnumChildWindows(parent, refont, 0); }
