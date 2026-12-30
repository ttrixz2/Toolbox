// From: Calculator, LearningC, something
#include "pages.h"
#include "../util.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { ID_EXPR = 100, ID_HIST, ID_KEY = 200 };
static const wchar_t *const KEYS[] = {
    L"C", L"(", L")", L"Del",
    L"7", L"8", L"9", L"\u00F7",
    L"4", L"5", L"6", L"\u00D7",
    L"1", L"2", L"3", L"\u2212",
    L"0", L".", L"=", L"+",
};
static const wchar_t *const INSERT = L"\0()\0" L"789/" L"456*" L"123-" L"0.\0+";
static HWND expr, result, hist, keys[20], histLabel;

// expression := term (+|- term)*   term := factor (*|/ factor)*   factor := -factor | value [^ factor]
typedef struct { const wchar_t *s; const wchar_t *err; } Parser;
static double parse_sum(Parser *p);
static wchar_t peek(Parser *p) { while (*p->s == L' ') p->s++; return *p->s; }

static double parse_value(Parser *p) {
    wchar_t c = peek(p);
    if (c == L'(') {
        p->s++;
        double v = parse_sum(p);
        if (peek(p) == L')') p->s++;
        else if (!p->err) p->err = L"Missing )";
        return v;
    }
    if ((c >= L'0' && c <= L'9') || c == L'.') {
        wchar_t *end;
        double v = wcstod(p->s, &end);
        if (end != p->s) { p->s = end; return v; }
    }
    if (!p->err) p->err = c ? L"That isn\u2019t a valid sum" : L"";
    return 0;
}
static double parse_factor(Parser *p) {
    if (peek(p) == L'-') { p->s++; return -parse_factor(p); }
    double v = parse_value(p);
    if (peek(p) == L'^') { p->s++; v = pow(v, parse_factor(p)); }
    return v;
}
static double parse_term(Parser *p) {
    double v = parse_factor(p);
    for (;;) {
        wchar_t c = peek(p);
        if (c != L'*' && c != L'/') return v;
        p->s++;
        double b = parse_factor(p);
        if (c == L'*') v *= b;
        else if (b != 0) v /= b;
        else if (!p->err) p->err = L"Cannot divide by zero";
    }
}
static double parse_sum(Parser *p) {
    double v = parse_term(p);
    for (;;) {
        wchar_t c = peek(p);
        if (c != L'+' && c != L'-') return v;
        p->s++;
        double b = parse_term(p);
        v = c == L'+' ? v + b : v - b;
    }
}

// Returns true and fills `out` when the sum is complete.
static bool evaluate(const wchar_t *s, wchar_t out[64], const wchar_t **err) {
    Parser p = { s, NULL };
    double v = parse_sum(&p);
    if (!p.err && peek(&p)) p.err = L"That isn\u2019t a valid sum";
    if (!p.err && !isfinite(v)) p.err = L"Too large to show";
    *err = p.err;
    if (p.err) return false;
    if (v == 0) v = 0; // no "-0"
    swprintf(out, 64, L"%.15g", v);
    return true;
}

static void create(Page *p) {
    expr = ui_edit(p, ID_EXPR, L"Type a sum, like (12 + 3) * 4", F_BIG);
    SendMessageW(expr, EM_LIMITTEXT, 200, 0);
    result = ui_label(p, L"", F_BIG, C_ACCENT);
    for (int i = 0; i < 20; i++)
        keys[i] = ui_button(p->hwnd, ID_KEY + i, KEYS[i], i == 18 ? B_PRIMARY : B_KEY);
    histLabel = ui_label(p, L"History (double-click to reuse)", F_SMALL, C_MUTED);
    hist = ui_list(p, ID_HIST);
}

static void layout(Page *p, int w, int h) {
    int histW = 240, cw = w - 64 - histW - 16, top = 104, ch = h - top - 32;
    ui_card(p, 32, top, cw, ch);
    ui_place(expr, 48, top + 16, cw - 32, 52);
    ui_place(result, 60, top + 78, cw - 56, 34);
    int gx = 48, gy = top + 124, kw = (cw - 32 - 24) / 4, kh = (ch - 124 - 16 - 32) / 5;
    for (int i = 0; i < 20; i++) ui_place(keys[i], gx + i % 4 * (kw + 8), gy + i / 4 * (kh + 8), kw, kh);
    ui_card(p, 32 + cw + 16, top, histW, ch);
    ui_place(histLabel, 32 + cw + 32, top + 16, histW - 32, 20);
    ui_place(hist, 32 + cw + 32, top + 42, histW - 32, ch - 58);
}

static void refresh(void) {
    wchar_t out[64];
    const wchar_t *err;
    wchar_t *s = get_text(expr);
    bool ok = evaluate(s, out, &err);
    ui_color(result, ok ? C_ACCENT : C_MUTED);
    if (ok) ui_text(result, L"= %ls", out);
    else ui_text(result, L"%ls", err);
    free(s);
}

static void equals(void) {
    wchar_t out[64], line[80];
    const wchar_t *err;
    wchar_t *s = get_text(expr);
    if (evaluate(s, out, &err)) {
        swprintf(line, 80, L"= %ls", out);
        ui_list_add(hist, s, line);
        int n = (int)SendMessageW(hist, LB_GETCOUNT, 0, 0);
        SendMessageW(hist, LB_SETTOPINDEX, n - 1, 0);
        SetWindowTextW(expr, out);
        SendMessageW(expr, EM_SETSEL, 200, 200);
    }
    free(s);
    SetFocus(expr);
}

static void command(Page *p, int id, int code) {
    (void)p;
    if (id == ID_EXPR && code == EN_CHANGE) refresh();
    else if (id == ID_ENTER) equals();
    else if (id == ID_HIST && code == LBN_DBLCLK) {
        int i = (int)SendMessageW(hist, LB_GETCURSEL, 0, 0);
        wchar_t row[400];
        if (i < 0 || SendMessageW(hist, LB_GETTEXTLEN, i, 0) >= 400) return;
        SendMessageW(hist, LB_GETTEXT, i, (LPARAM)row);
        wchar_t *tab = wcschr(row, L'\t');
        if (tab) *tab = 0;
        SetWindowTextW(expr, row);
        SetFocus(expr);
        SendMessageW(expr, EM_SETSEL, 200, 200);
    } else if (id >= ID_KEY && id < ID_KEY + 20) {
        int k = id - ID_KEY;
        if (k == 18) { equals(); return; }
        if (k == 0) SetWindowTextW(expr, L"");
        else if (k == 3) SendMessageW(expr, WM_CHAR, VK_BACK, 0);
        else {
            wchar_t s[2] = { INSERT[k], 0 };
            SendMessageW(expr, EM_REPLACESEL, TRUE, (LPARAM)s);
        }
        SetFocus(expr);
    }
}

Page page_calculator = { .group = L"Tools", .title = L"Calculator",
    .subtitle = L"Works out the answer as you type. Supports + - * / ^ and brackets.",
    .create = create, .layout = layout, .command = command };
