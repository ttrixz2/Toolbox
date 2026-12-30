#include "ui.h"
#include "pages/pages.h"
#include <dwmapi.h>
#include <objbase.h>

static Page *const g_pages[] = {
    &page_calculator, &page_xor, &page_keygen, &page_http, &page_flightdeck,
    &page_clicker, &page_clipboard, &page_tiler, &page_startup,
    &page_spammer, &page_squawk, &page_temperature, &page_points, &page_spicetify,
};
#define PAGE_COUNT ((int)(sizeof g_pages / sizeof *g_pages))
#define SIDEBAR_W 212
#define ID_NAV 1000

HWND g_main;
static Page *g_current;
static HWND g_focus; // control to return to when the window is activated again

static void layout(void) {
    RECT r;
    GetClientRect(g_main, &r);
    if (!r.right || !g_current) return;
    int side = ui_scale(SIDEBAR_W), y = 16;
    for (int i = 0; i < PAGE_COUNT; i++) {
        if (g_pages[i]->group) y += 30;
        ui_place(g_pages[i]->nav, 12, y, SIDEBAR_W - 24, 32);
        y += 34;
        if (i + 1 < PAGE_COUNT && g_pages[i + 1]->group) y += 6;
    }
    MoveWindow(g_current->hwnd, side, 0, r.right - side, r.bottom, TRUE);
}

void app_show_page(Page *p) {
    if (g_current == p) return;
    Page *old = g_current;
    if (old) {
        RECT r;
        GetClientRect(g_main, &r);
        r.left = ui_scale(SIDEBAR_W);
        ui_fade_from(g_main, r, old == &page_flightdeck); // the map can't be copied this way
    }
    g_current = p;
    for (int i = 0; i < PAGE_COUNT; i++) ui_set_on(g_pages[i]->nav, g_pages[i] == p);
    layout();
    ShowWindow(p->hwnd, SW_SHOW);
    if (old) ShowWindow(old->hwnd, SW_HIDE);
    RedrawWindow(p->hwnd, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN); // be ready before the fade starts
    ui_fade_start();
}

static void paint_sidebar(HWND h) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT r;
    GetClientRect(h, &r);
    r.right = ui_scale(SIDEBAR_W);
    SetDCBrushColor(dc, C_SIDEBAR);
    FillRect(dc, &r, GetStockObject(DC_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, C_MUTED);
    HGDIOBJ old = SelectObject(dc, ui_font(F_SMALL));
    int y = 16;
    for (int i = 0; i < PAGE_COUNT; i++) {
        if (g_pages[i]->group) {
            RECT t = { ui_scale(26), ui_scale(y), r.right, ui_scale(y + 26) };
            DrawTextW(dc, g_pages[i]->group, -1, &t, DT_SINGLELINE | DT_VCENTER);
            y += 30;
        }
        y += 34;
        if (i + 1 < PAGE_COUNT && g_pages[i + 1]->group) y += 6;
    }
    SelectObject(dc, old);
    EndPaint(h, &ps);
}

static LRESULT CALLBACK main_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
        case WM_SIZE:
            layout();
            flightdeck_update();
            RedrawWindow(h, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN); // keep up with the window edge
            return 0;
        case WM_MOVE: flightdeck_moved(); return 0;
        case WM_ACTIVATE:
            if (LOWORD(w) == WA_INACTIVE) g_focus = GetFocus();
            else if (g_focus && IsWindowVisible(g_focus)) SetFocus(g_focus);
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: paint_sidebar(h); return 0;
        case WM_DRAWITEM: return ui_draw_item((DRAWITEMSTRUCT *)l);
        case WM_GETMINMAXINFO:
            ((MINMAXINFO *)l)->ptMinTrackSize = (POINT){ ui_scale(940), ui_scale(690) };
            return 0;
        case WM_DPICHANGED: {
            const RECT *r = (const RECT *)l;
            ui_set_dpi(HIWORD(w));
            ui_page_refresh_fonts(h);
            SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            layout();
            RedrawWindow(h, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
            return 0;
        }
        case WM_COMMAND: {
            int id = LOWORD(w);
            if (id >= ID_NAV && id < ID_NAV + PAGE_COUNT && HIWORD(w) == BN_CLICKED) {
                app_show_page(g_pages[id - ID_NAV]);
            } else if (id == ID_ENTER) {
                HWND f = GetFocus();
                if (f && SendMessageW(f, WM_GETDLGCODE, 0, 0) & DLGC_BUTTON) SendMessageW(f, BM_CLICK, 0, 0);
                else SendMessageW(g_current->hwnd, WM_COMMAND, ID_ENTER, 0);
            }
            return 0;
        }
        case WM_HOTKEY:
            if (w == HK_CLICK_TOGGLE || w == HK_CLICK_STOP) clicker_hotkey((int)w);
            else if (w == HK_CLIP) clipboard_hotkey();
            else if (w >= HK_TILE) tiler_hotkey((int)w);
            return 0;
        case WM_CLIPBOARDUPDATE: clipboard_changed(); return 0;
        case WM_DESTROY:
            clicker_shutdown();
            flightdeck_shutdown();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    (void)prev; (void)cmd;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); // needed by the map
    ui_init();
    ui_set_dpi((int)GetDpiForSystem());

    WNDCLASSEXW wc = { .cbSize = sizeof wc, .lpfnWndProc = main_proc, .hInstance = inst,
                       .lpszClassName = L"ToolboxMain",
                       .hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW),
                       .hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)) };
    RegisterClassExW(&wc);
    g_main = CreateWindowExW(WS_EX_CONTROLPARENT, L"ToolboxMain", L"Toolbox",
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                             ui_scale(1040), ui_scale(740), NULL, NULL, inst, NULL);
    if (!g_main) return 1;
    int dpi = (int)GetDpiForWindow(g_main);
    ui_set_dpi(dpi);

    BOOL dark = TRUE;
    COLORREF caption = C_SIDEBAR;
    DwmSetWindowAttribute(g_main, 20, &dark, sizeof dark);       // dark title bar
    DwmSetWindowAttribute(g_main, 35, &caption, sizeof caption); // its colour, Windows 11 only

    for (int i = 0; i < PAGE_COUNT; i++) {
        g_pages[i]->nav = ui_button(g_main, ID_NAV + i, g_pages[i]->title, B_NAV);
    }
    for (int i = 0; i < PAGE_COUNT; i++) ui_page_create(g_pages[i], g_main);
    // Only show focus outlines once the keyboard is used.
    SendMessageW(g_main, WM_CHANGEUISTATE, MAKEWPARAM(UIS_INITIALIZE, 0), 0);
    app_show_page(g_pages[0]);
    ShowWindow(g_main, show);
    SetFocus(GetNextDlgTabItem(g_pages[0]->hwnd, NULL, FALSE));

    MSG msg;
    for (;;) {
        if (!PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (ui_animate()) continue;
            if (GetMessageW(&msg, NULL, 0, 0) <= 0) break;
        }
        if (msg.message == WM_QUIT) break;
        if (!IsDialogMessageW(g_main, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return (int)msg.wParam;
}
