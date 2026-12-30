// From: aesthingy
#include "pages.h"
#include "../util.h"
#include <stdio.h>
#include <stdlib.h>

enum { ID_BITS = 100, ID_GEN = 110, ID_COPY, ID_OUT };
static int bits = 1;
static HWND seg[3], label, out, gen, copy, status;

static void generate(void) {
    unsigned char k[32];
    wchar_t hex[65];
    int n = 16 + bits * 8;
    if (!random_bytes(k, n)) { ui_text(status, L"Windows could not make a key."); return; }
    for (int i = 0; i < n; i++) swprintf(hex + i * 2, 3, L"%02x", k[i]);
    SetWindowTextW(out, hex);
    ui_text(status, L"%d bytes, written as hex", n);
}
static void create(Page *p) {
    label = ui_label(p, L"Key size", F_SMALL, C_MUTED);
    seg[0] = ui_button(p->hwnd, ID_BITS, L"AES-128", B_SEGMENT);
    seg[1] = ui_button(p->hwnd, ID_BITS + 1, L"AES-192", B_SEGMENT);
    seg[2] = ui_button(p->hwnd, ID_BITS + 2, L"AES-256", B_SEGMENT);
    out = ui_edit(p, ID_OUT, NULL, F_MONO);
    SendMessageW(out, EM_SETREADONLY, TRUE, 0);
    gen = ui_button(p->hwnd, ID_GEN, L"New key", B_PRIMARY);
    copy = ui_button(p->hwnd, ID_COPY, L"Copy", B_PLAIN);
    status = ui_label(p, L"", F_BODY, C_MUTED);
    bits = 2;
    ui_select(p, ID_BITS, 3, bits);
    generate();
}
static void layout(Page *p, int w, int h) {
    (void)h;
    ui_card(p, 32, 104, w - 64, 206);
    ui_place(label, 48, 120, 200, 20);
    for (int i = 0; i < 3; i++) ui_place(seg[i], 48 + i * 98, 142, 90, 34);
    ui_place(out, 48, 192, w - 96, 44);
    ui_place(gen, 48, 252, 120, 38);
    ui_place(copy, 176, 252, 100, 38);
    ui_place(status, 292, 261, w - 340, 22);
}
static void command(Page *p, int id, int code) {
    (void)code;
    if (id >= ID_BITS && id < ID_BITS + 3) {
        bits = id - ID_BITS;
        ui_select(p, ID_BITS, 3, bits);
        generate();
    } else if (id == ID_GEN || id == ID_ENTER) generate();
    else if (id == ID_COPY) {
        wchar_t *s = get_text(out);
        if (copy_text(s)) ui_text(status, L"Copied");
        free(s);
    }
}
Page page_keygen = { .title = L"Key generator",
    .subtitle = L"Secure random keys from Windows\u2019 own generator.",
    .create = create, .layout = layout, .command = command };
