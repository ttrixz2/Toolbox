// From: Spicetify Installer
#include "pages.h"
#include <shellapi.h>

enum { ID_INSTALL = 100 };
static HWND about, install;

static void create(Page *p) {
    about = ui_label(p, L"Runs the official Spicetify install script in a PowerShell window.", F_BODY, C_TEXT);
    install = ui_button(p->hwnd, ID_INSTALL, L"Install\u2026", B_PRIMARY);
}
static void layout(Page *p, int w, int h) {
    (void)h;
    ui_card(p, 32, 104, w - 64, 112);
    ui_place(about, 48, 122, w - 96, 22);
    ui_place(install, 48, 160, 120, 38);
}
static void command(Page *p, int id, int code) {
    (void)p; (void)code;
    if (id == ID_INSTALL &&
        MessageBoxW(g_main, L"This downloads and runs the Spicetify install script from GitHub. Continue?",
                    L"Install Spicetify", MB_OKCANCEL | MB_ICONQUESTION) == IDOK)
        ShellExecuteW(g_main, L"open", L"powershell.exe",
                      L"-NoProfile -NoExit -ExecutionPolicy Bypass -Command \"iwr -useb "
                      L"https://raw.githubusercontent.com/spicetify/cli/main/install.ps1 | iex\"", NULL, SW_SHOWNORMAL);
}
Page page_spicetify = { .title = L"Spicetify", .subtitle = L"Customize the Spotify desktop app.",
    .create = create, .layout = layout, .command = command };
