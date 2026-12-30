// From: untitled1 and multitool's request sender. Uses WinHTTP, so no curl needed.
#include "pages.h"
#include "../util.h"
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ID_URL = 100, ID_SEND, ID_VIEW = 110, ID_BODY = 120 };
#define MSG_DONE (WM_APP + 1)
#define MAX_BODY (1024 * 1024)

typedef struct {
    HWND page;
    wchar_t *url, *headers;
    char *body;
    int len;
    DWORD status, error, ms;
    bool cut;
} Request;

static HWND url, sendBtn, seg[2], view, status;
static Request *last;
static int tab;

static void fetch(Request *r) {
    wchar_t host[256], path[2048];
    URL_COMPONENTS u = { .dwStructSize = sizeof u, .lpszHostName = host, .dwHostNameLength = 256,
                         .lpszUrlPath = path, .dwUrlPathLength = 2048 };
    HINTERNET s = NULL, c = NULL, q = NULL;
    if (!WinHttpCrackUrl(r->url, 0, 0, &u)) { r->error = GetLastError(); return; }
    s = WinHttpOpen(L"Toolbox/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0);
    if (s) WinHttpSetTimeouts(s, 10000, 10000, 15000, 15000);
    if (s) c = WinHttpConnect(s, host, u.nPort, 0);
    if (c) q = WinHttpOpenRequest(c, L"GET", path, NULL, NULL, NULL,
                                  u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (q && WinHttpSendRequest(q, NULL, 0, NULL, 0, 0, 0) && WinHttpReceiveResponse(q, NULL)) {
        DWORD n = sizeof r->status;
        WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &r->status, &n, NULL);
        n = 0;
        WinHttpQueryHeaders(q, WINHTTP_QUERY_RAW_HEADERS_CRLF, NULL, NULL, &n, NULL);
        r->headers = calloc(n + 2, 1);
        if (r->headers) WinHttpQueryHeaders(q, WINHTTP_QUERY_RAW_HEADERS_CRLF, NULL, r->headers, &n, NULL);
        r->body = malloc(MAX_BODY + 1);
        while (r->body) {
            DWORD got = 0;
            if (r->len == MAX_BODY) { r->cut = true; break; }
            if (!WinHttpReadData(q, r->body + r->len, MAX_BODY - r->len, &got)) { r->error = GetLastError(); break; }
            if (!got) break;
            r->len += (int)got;
        }
    } else r->error = GetLastError();
    if (q) WinHttpCloseHandle(q);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
}

static DWORD WINAPI worker(void *arg) {
    Request *r = arg;
    ULONGLONG t = GetTickCount64();
    fetch(r);
    r->ms = (DWORD)(GetTickCount64() - t);
    PostMessageW(r->page, MSG_DONE, 0, (LPARAM)r);
    return 0;
}

static void free_request(Request *r) {
    if (!r) return;
    free(r->url); free(r->headers); free(r->body); free(r);
}

// Edit boxes need \r\n line endings and stop at NUL characters.
static wchar_t *for_display(const char *b, int len) {
    int n = MultiByteToWideChar(CP_UTF8, 0, b, len, NULL, 0);
    wchar_t *w = calloc((size_t)n + 1, sizeof *w), *o = calloc((size_t)n * 2 + 1, sizeof *o);
    if (!w || !o) abort();
    if (n) MultiByteToWideChar(CP_UTF8, 0, b, len, w, n);
    int j = 0;
    for (int i = 0; i < n; i++) {
        if (w[i] == L'\n' && (i == 0 || w[i - 1] != L'\r')) o[j++] = L'\r';
        o[j++] = w[i] ? w[i] : L'\u00B7';
    }
    free(w);
    return o;
}

static void show(Page *p) {
    ui_select(p, ID_VIEW, 2, tab);
    if (!last) return;
    if (tab == 1) SetWindowTextW(view, last->headers ? last->headers : L"");
    else {
        wchar_t *s = for_display(last->body ? last->body : "", last->len);
        SetWindowTextW(view, s);
        free(s);
    }
}

static void create(Page *p) {
    url = ui_edit(p, ID_URL, L"https://example.com", F_BODY);
    SendMessageW(url, EM_LIMITTEXT, 2000, 0);
    sendBtn = ui_button(p->hwnd, ID_SEND, L"Send", B_PRIMARY);
    status = ui_label(p, L"Enter an address and press Send.", F_BODY, C_MUTED);
    seg[0] = ui_button(p->hwnd, ID_VIEW, L"Body", B_SEGMENT);
    seg[1] = ui_button(p->hwnd, ID_VIEW + 1, L"Headers", B_SEGMENT);
    view = ui_memo(p, ID_BODY, true);
    ui_select(p, ID_VIEW, 2, 0);
}
static void layout(Page *p, int w, int h) {
    ui_card(p, 32, 104, w - 64, h - 136);
    ui_place(url, 48, 120, w - 96 - 108, 42);
    ui_place(sendBtn, w - 48 - 100, 120, 100, 42);
    ui_place(seg[0], 48, 176, 90, 34);
    ui_place(seg[1], 146, 176, 90, 34);
    ui_place(status, 252, 183, w - 300, 22);
    ui_place(view, 48, 222, w - 96, h - 32 - 16 - 222);
}
static void start(Page *p) {
    wchar_t *s = get_text(url), *t = s;
    while (*t == L' ') t++;
    if (!*t || !IsWindowEnabled(sendBtn)) { free(s); return; }
    Request *r = calloc(1, sizeof *r);
    if (!r) abort();
    r->page = p->hwnd;
    r->url = calloc(wcslen(t) + 9, sizeof(wchar_t));
    if (!r->url) abort();
    if (!wcsstr(t, L"://")) wcscpy(r->url, L"https://");
    wcscat(r->url, t);
    free(s);
    HANDLE th = CreateThread(NULL, 0, worker, r, 0, NULL);
    if (!th) { free_request(r); return; }
    CloseHandle(th);
    EnableWindow(sendBtn, FALSE);
    SetWindowTextW(view, L"");
    ui_color(status, C_MUTED);
    ui_text(status, L"Sending\u2026");
}
static void message(Page *p, UINT m, WPARAM w, LPARAM l) {
    (void)w;
    if (m != MSG_DONE) return;
    free_request(last);
    last = (Request *)l;
    EnableWindow(sendBtn, TRUE);
    if (last->status) {
        ui_color(status, last->status < 400 ? C_GOOD : C_BAD);
        ui_text(status, L"Status %lu  \u00B7  %lu ms  \u00B7  %d bytes%ls", last->status, last->ms, last->len,
                last->cut ? L" (first 1 MB)" : last->error ? L" (connection dropped)" : L"");
    } else {
        const wchar_t *why = last->error == ERROR_WINHTTP_NAME_NOT_RESOLVED ? L"That site could not be found."
            : last->error == ERROR_WINHTTP_TIMEOUT ? L"The site took too long to answer."
            : last->error == ERROR_WINHTTP_CANNOT_CONNECT ? L"Could not connect to that site."
            : last->error == ERROR_WINHTTP_SECURE_FAILURE ? L"The site\u2019s security certificate has a problem."
            : last->error == ERROR_WINHTTP_INVALID_URL || last->error == ERROR_WINHTTP_UNRECOGNIZED_SCHEME
              ? L"That isn\u2019t a valid web address." : NULL;
        ui_color(status, C_BAD);
        if (why) ui_text(status, L"%ls", why);
        else ui_text(status, L"Request failed (error %lu).", last->error);
    }
    show(p);
}
static void command(Page *p, int id, int code) {
    (void)code;
    if (id == ID_SEND || id == ID_ENTER) start(p);
    else if (id == ID_VIEW || id == ID_VIEW + 1) { tab = id - ID_VIEW; show(p); }
}
Page page_http = { .title = L"HTTP request", .subtitle = L"Send a GET request and see what comes back.",
    .create = create, .layout = layout, .command = command, .message = message };
