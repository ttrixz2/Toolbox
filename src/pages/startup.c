// From: systemmodifers/startupaudit.c
#include "pages.h"
#include <stdio.h>
#include <stdlib.h>

enum { ID_TAB = 100, ID_REFRESH = 110, ID_LIST };
static HWND seg[2], refresh, list, status;
static int tab;

static int add_run_key(HKEY root, const wchar_t *who, const wchar_t *sub, REGSAM view) {
    HKEY k;
    int n = 0;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ | view, &k) != ERROR_SUCCESS) return 0;
    for (DWORD i = 0;; i++) {
        static wchar_t name[16384], data[8193], detail[8300];
        DWORD nameLen = 16384, bytes = 8192 * sizeof(wchar_t), type;
        LONG e = RegEnumValueW(k, i, name, &nameLen, NULL, &type, (BYTE *)data, &bytes);
        if (e == ERROR_NO_MORE_ITEMS) break;
        if (e != ERROR_SUCCESS && e != ERROR_MORE_DATA) break;
        if (e == ERROR_MORE_DATA || (type != REG_SZ && type != REG_EXPAND_SZ)) wcscpy(data, L"(can't be shown)");
        else data[bytes / sizeof(wchar_t)] = 0;
        swprintf(detail, 8300, L"%ls  \u00B7  %ls", who, data);
        ui_list_add(list, *name ? name : L"(default)", detail);
        n++;
    }
    RegCloseKey(k);
    return n;
}

static int add_services(void) {
    SC_HANDLE m = OpenSCManagerW(NULL, NULL, SC_MANAGER_ENUMERATE_SERVICE);
    if (!m) return -1;
    DWORD need = 0, got = 0, resume = 0;
    BYTE *buf = NULL;
    int n = -1;
    EnumServicesStatusExW(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, NULL, 0, &need, &got, &resume, NULL);
    need += 16384; // room for services that start in between
    buf = malloc(need);
    DWORD size = need;
    resume = 0;
    if (buf && EnumServicesStatusExW(m, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, buf, size,
                                     &need, &got, &resume, NULL)) {
        ENUM_SERVICE_STATUS_PROCESSW *s = (void *)buf;
        for (n = 0; n < (int)got; n++) {
            wchar_t d[400];
            swprintf(d, 400, L"%.300ls  \u00B7  process %lu", s[n].lpServiceName, s[n].ServiceStatusProcess.dwProcessId);
            ui_list_add(list, s[n].lpDisplayName, d);
        }
    }
    free(buf);
    CloseServiceHandle(m);
    return n;
}

static void load(Page *p) {
    ui_select(p, ID_TAB, 2, tab);
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(list, LB_RESETCONTENT, 0, 0);
    int n;
    if (tab == 0) {
        const wchar_t *run = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
        const wchar_t *once = L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce";
        n = add_run_key(HKEY_CURRENT_USER, L"Just you", run, 0);
        n += add_run_key(HKEY_CURRENT_USER, L"Just you, once", once, 0);
        n += add_run_key(HKEY_LOCAL_MACHINE, L"All users", run, KEY_WOW64_64KEY);
        n += add_run_key(HKEY_LOCAL_MACHINE, L"All users, once", once, KEY_WOW64_64KEY);
        n += add_run_key(HKEY_LOCAL_MACHINE, L"All users, 32-bit", run, KEY_WOW64_32KEY);
        ui_text(status, n ? L"%d programs in the startup registry keys" : L"No startup programs found", n);
    } else {
        n = add_services();
        if (n < 0) ui_text(status, L"Windows wouldn\u2019t list the services.");
        else ui_text(status, L"%d services running", n);
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, NULL, TRUE);
}
static void create(Page *p) {
    seg[0] = ui_button(p->hwnd, ID_TAB, L"Startup programs", B_SEGMENT);
    seg[1] = ui_button(p->hwnd, ID_TAB + 1, L"Services", B_SEGMENT);
    refresh = ui_button(p->hwnd, ID_REFRESH, L"Refresh", B_PLAIN);
    status = ui_label(p, L"", F_BODY, C_MUTED);
    list = ui_list(p, ID_LIST);
    load(p);
}
static void layout(Page *p, int w, int h) {
    ui_card(p, 32, 104, w - 64, h - 136);
    ui_place(seg[0], 48, 120, 150, 34);
    ui_place(seg[1], 206, 120, 100, 34);
    ui_place(status, 322, 127, w - 48 - 100 - 330, 22);
    ui_place(refresh, w - 48 - 100, 120, 100, 34);
    ui_place(list, 48, 168, w - 96, h - 32 - 16 - 168);
}
static void command(Page *p, int id, int code) {
    (void)code;
    if (id == ID_TAB || id == ID_TAB + 1) { tab = id - ID_TAB; load(p); }
    else if (id == ID_REFRESH) load(p);
}
Page page_startup = { .title = L"Startup audit",
    .subtitle = L"See what starts with Windows and what is running. It only looks, it changes nothing.",
    .create = create, .layout = layout, .command = command };
