// From: FlightdeckV2. Shows the FlightDeck map inside the app using WebView2,
// the browser engine that comes with Windows.
#include "pages.h"
#include "../webview2.h"
#include <shellapi.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAP_URL L"https://www.tryflightdeck.com/map"
#define RUNTIME_URL L"https://developer.microsoft.com/microsoft-edge/webview2/consumer/"
#define ID_LOADER 100 // resource id, see app.rc

enum { ID_GET = 100, ID_BROWSER, ID_RETRY };
static enum { IDLE, LOADING, READY, FAILED } state;
static Page *page;
static HWND msg, detail, bGet, bBrowser, bRetry;
static WvController *controller;
static WebView *web;

static const IID IID_EnvDone  = { 0x4e8a3389, 0xc9d8, 0x4bd2, { 0xb6, 0xb5, 0x12, 0x4f, 0xee, 0x6c, 0xc1, 0x4d } };
static const IID IID_CtrlDone = { 0x6c4819f3, 0xc9b7, 0x4260, { 0x81, 0x27, 0xc9, 0xf5, 0xbd, 0xe7, 0xf6, 0x8c } };
static const IID IID_Failed   = { 0x79e0aea4, 0x990b, 0x42d9, { 0xaa, 0x1d, 0x0f, 0xcc, 0x2e, 0x5b, 0xc7, 0xf1 } };
static const IID IID_Ctrl2    = { 0xc979903e, 0xd4ca, 0x4228, { 0x92, 0xeb, 0x47, 0xee, 0x3f, 0xa9, 0x6e, 0xab } };
static const IID IID_Unk      = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };

static void set_state(int s) {
    state = s;
    bool failed = s == FAILED;
    HWND text[] = { page->lblTitle, page->lblSub, msg };
    HWND help[] = { detail, bGet, bBrowser, bRetry };
    for (int i = 0; i < 3; i++) ShowWindow(text[i], s == READY ? SW_HIDE : SW_SHOW);
    for (int i = 0; i < 4; i++) ShowWindow(help[i], failed ? SW_SHOW : SW_HIDE);
    RECT r;
    GetClientRect(page->hwnd, &r);
    SendMessageW(page->hwnd, WM_SIZE, 0, MAKELPARAM(r.right, r.bottom));
}

static void close_view(void) {
    if (web) web->v->Release(web);
    if (controller) {
        controller->v->Close(controller);
        controller->v->Release(controller);
    }
    web = NULL;
    controller = NULL;
}

static void fail(HRESULT hr) {
    close_view();
    if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
        ui_text(msg, L"This PC needs Microsoft WebView2");
        ui_text(detail, L"It\u2019s a free Microsoft download that shows web pages inside apps. "
                        L"Install it, then press Try again. Or open the map in your browser.");
    } else {
        ui_text(msg, L"The map could not start");
        ui_text(detail, L"Windows gave error 0x%08lX. Try again, or open the map in your browser.", (unsigned long)hr);
    }
    set_state(FAILED);
}

// ---- callbacks. The objects are static, so reference counting does nothing.

static HRESULT WINAPI h_query(Handler *h, REFIID iid, void **out) {
    if (!memcmp(iid, h->iid, sizeof(IID)) || !memcmp(iid, &IID_Unk, sizeof(IID))) { *out = h; return S_OK; }
    *out = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI h_ref(Handler *h) { (void)h; return 1; }

static HRESULT WINAPI on_failed(Handler *h, void *sender, void *args) {
    (void)h; (void)sender;
    int kind = -1;
    WvFailedArgs *a = args;
    a->v->get_ProcessFailedKind(a, &kind);
    if (kind == 0) PostMessageW(page->hwnd, WM_APP + 1, 0, 0);      // whole browser engine closed
    else if (kind == 1) PostMessageW(page->hwnd, WM_APP + 2, 0, 0); // just the page crashed
    return S_OK;
}
static const struct HandlerVtbl failed_v = { h_query, h_ref, h_ref, on_failed };
static Handler failed_h = { &failed_v, &IID_Failed };

static HRESULT WINAPI on_controller(Handler *h, void *result, void *obj) {
    (void)h;
    HRESULT hr = (HRESULT)(LONG_PTR)result;
    if (state != LOADING) return S_OK;
    if (FAILED(hr) || !obj) { fail(FAILED(hr) ? hr : E_FAIL); return S_OK; }
    controller = obj;
    controller->v->AddRef(controller);

    WvController *c2;
    if (SUCCEEDED(controller->v->QueryInterface(controller, &IID_Ctrl2, (void **)&c2))) {
        WvColor bg = { 255, GetRValue(C_BG), GetGValue(C_BG), GetBValue(C_BG) }; // no white flash
        c2->v->put_DefaultBackgroundColor(c2, bg);
        c2->v->Release(c2);
    }
    hr = controller->v->get_CoreWebView2(controller, &web);
    if (FAILED(hr)) { fail(hr); return S_OK; }
    INT64 token;
    web->v->add_ProcessFailed(web, &failed_h, &token);
    set_state(READY);
    flightdeck_update();
    hr = web->v->Navigate(web, MAP_URL);
    if (FAILED(hr)) fail(hr);
    return S_OK;
}
static const struct HandlerVtbl ctrl_v = { h_query, h_ref, h_ref, on_controller };
static Handler ctrl_h = { &ctrl_v, &IID_CtrlDone };

static HRESULT WINAPI on_env(Handler *h, void *result, void *obj) {
    (void)h;
    HRESULT hr = (HRESULT)(LONG_PTR)result;
    if (state != LOADING) return S_OK;
    WvEnv *env = obj;
    if (SUCCEEDED(hr)) hr = env ? env->v->CreateController(env, page->hwnd, &ctrl_h) : E_FAIL;
    if (FAILED(hr)) fail(hr);
    return S_OK;
}
static const struct HandlerVtbl env_v = { h_query, h_ref, h_ref, on_env };
static Handler env_h = { &env_v, &IID_EnvDone };

// ---- start-up

static bool same_file(const wchar_t *path, const void *data, DWORD size) {
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD got = 0;
    void *buf = malloc((size_t)size + 1);
    bool ok = buf && ReadFile(f, buf, size + 1, &got, NULL) && got == size && !memcmp(buf, data, size);
    free(buf);
    CloseHandle(f);
    return ok;
}

// Microsoft's small loader DLL is stored inside our exe, so there is only one file to share.
static HRESULT get_loader(const wchar_t *folder, CreateEnvFn *fn) {
    static CreateEnvFn cached;
    if (!cached) {
        wchar_t path[MAX_PATH + 40];
        HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(ID_LOADER), (LPCWSTR)RT_RCDATA);
        const void *data = r ? LockResource(LoadResource(NULL, r)) : NULL;
        if (!data) return HRESULT_FROM_WIN32(ERROR_RESOURCE_NOT_FOUND);
        DWORD size = SizeofResource(NULL, r), done = 0;
        swprintf(path, MAX_PATH + 40, L"%ls\\WebView2Loader.dll", folder);
        if (!same_file(path, data, size)) {
            HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
            if (f == INVALID_HANDLE_VALUE) return HRESULT_FROM_WIN32(GetLastError());
            BOOL ok = WriteFile(f, data, size, &done, NULL);
            CloseHandle(f);
            if (!ok || done != size) return HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
        }
        HMODULE dll = LoadLibraryW(path);
        if (!dll) { HRESULT hr = HRESULT_FROM_WIN32(GetLastError()); return FAILED(hr) ? hr : E_FAIL; }
        cached = (CreateEnvFn)(void *)GetProcAddress(dll, "CreateCoreWebView2EnvironmentWithOptions");
        if (!cached) return E_NOINTERFACE;
    }
    *fn = cached;
    return S_OK;
}

static void start(void) {
    wchar_t base[MAX_PATH], folder[MAX_PATH + 16], data[MAX_PATH + 32];
    CreateEnvFn create_env = NULL;
    ui_text(msg, L"Loading the map\u2026");
    set_state(LOADING);
    HRESULT hr = SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, base);
    if (SUCCEEDED(hr)) {
        swprintf(folder, MAX_PATH + 16, L"%ls\\Toolbox", base);
        swprintf(data, MAX_PATH + 32, L"%ls\\WebView2", folder);
        CreateDirectoryW(folder, NULL);
        hr = get_loader(folder, &create_env);
    }
    if (SUCCEEDED(hr)) hr = create_env(NULL, data, NULL, &env_h);
    if (FAILED(hr) && state == LOADING) fail(hr);
}

// Pauses the map while it can't be seen, so it doesn't use CPU in the background.
void flightdeck_update(void) {
    if (!controller) return;
    controller->v->put_IsVisible(controller, IsWindowVisible(page->hwnd) && !IsIconic(g_main));
}
void flightdeck_moved(void) {
    if (controller) controller->v->NotifyParentWindowPositionChanged(controller);
}
void flightdeck_shutdown(void) { state = IDLE; close_view(); }

static void create(Page *p) {
    page = p;
    msg = ui_label_on_bg(p, L"", F_BIG, C_TEXT);
    detail = ui_label_on_bg(p, L"", F_BODY, C_MUTED);
    bGet = ui_button(p->hwnd, ID_GET, L"Get WebView2", B_PRIMARY);
    bBrowser = ui_button(p->hwnd, ID_BROWSER, L"Open in browser", B_PLAIN);
    bRetry = ui_button(p->hwnd, ID_RETRY, L"Try again", B_PLAIN);
    HWND help[] = { detail, bGet, bBrowser, bRetry };
    for (int i = 0; i < 4; i++) ShowWindow(help[i], SW_HIDE);
}
static void layout(Page *p, int w, int h) {
    (void)h;
    if (controller) {
        RECT r;
        GetClientRect(p->hwnd, &r);
        controller->v->put_Bounds(controller, r);
    }
    ui_place(msg, 32, 120, w - 64, 36);
    ui_place(detail, 32, 164, w - 64 < 620 ? w - 64 : 620, 48);
    ui_place(bGet, 32, 224, 140, 38);
    ui_place(bBrowser, 180, 224, 150, 38);
    ui_place(bRetry, 338, 224, 110, 38);
}
static void shown(Page *p, bool visible) {
    (void)p;
    if (visible && state == IDLE) start(); // only loads the first time you open the page
    else if (controller) controller->v->put_IsVisible(controller, visible && !IsIconic(g_main));
}
static void command(Page *p, int id, int code) {
    (void)p; (void)code;
    if (id == ID_GET) ShellExecuteW(g_main, L"open", RUNTIME_URL, NULL, NULL, SW_SHOWNORMAL);
    else if (id == ID_BROWSER) ShellExecuteW(g_main, L"open", MAP_URL, NULL, NULL, SW_SHOWNORMAL);
    else if (id == ID_RETRY) start();
}
static void message(Page *p, UINT m, WPARAM w, LPARAM l) {
    (void)p; (void)w; (void)l;
    if (state != READY) return;
    if (m == WM_APP + 1) fail(E_FAIL);
    else if (m == WM_APP + 2 && web) web->v->Navigate(web, MAP_URL);
}
Page page_flightdeck = { .title = L"FlightDeck map", .subtitle = L"tryflightdeck.com",
    .create = create, .layout = layout, .command = command, .message = message, .shown = shown };
