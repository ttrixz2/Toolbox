// From: random XOR, randomshit
#include "pages.h"
#include "../util.h"
#include <commdlg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

enum { ID_MODE = 100, ID_ENC = 110, ID_DEC, ID_SWAP, ID_COPYKEY, ID_COPYOUT, ID_IN, ID_KEY, ID_OUT };
enum { TEXT_MODE, NUMBER_MODE, FILE_MODE };
#define MAX_FILE (256u * 1024 * 1024)
static int mode;
static HWND modes[3], lIn, lKey, lOut, in, key, out, bEnc, bDec, bSwap, bCopyKey, bCopyOut, status, fileHelp;

static void say(COLORREF c, const wchar_t *s) { ui_color(status, c); ui_text(status, L"%ls", s); }

static void set_mode(Page *p, int m) {
    mode = m;
    ui_select(p, ID_MODE, 3, m);
    HWND textual[] = { lIn, lKey, lOut, in, key, out, bSwap, bCopyKey, bCopyOut };
    for (int i = 0; i < 9; i++) ShowWindow(textual[i], m == FILE_MODE ? SW_HIDE : SW_SHOW);
    ShowWindow(fileHelp, m == FILE_MODE ? SW_SHOW : SW_HIDE);
    SetWindowTextW(bEnc, m == FILE_MODE ? L"Encrypt a file\u2026" : L"Encrypt");
    SetWindowTextW(bDec, m == FILE_MODE ? L"Decrypt a file\u2026" : L"Decrypt");
    SetWindowTextW(in, L""); SetWindowTextW(key, L""); SetWindowTextW(out, L"");
    say(C_MUTED, L"");
    RECT r;
    GetClientRect(p->hwnd, &r);
    SendMessageW(p->hwnd, WM_SIZE, 0, MAKELPARAM(r.right, r.bottom)); // file mode has its own layout
}

static void create(Page *p) {
    modes[0] = ui_button(p->hwnd, ID_MODE, L"Text", B_SEGMENT);
    modes[1] = ui_button(p->hwnd, ID_MODE + 1, L"Number", B_SEGMENT);
    modes[2] = ui_button(p->hwnd, ID_MODE + 2, L"File", B_SEGMENT);
    lIn = ui_label(p, L"Input: your message, or the encrypted result to decrypt", F_SMALL, C_MUTED);
    in = ui_memo(p, ID_IN, false);
    lKey = ui_label(p, L"Key: made for you when you encrypt, needed to decrypt", F_SMALL, C_MUTED);
    key = ui_edit(p, ID_KEY, NULL, F_MONO);
    SendMessageW(key, EM_LIMITTEXT, 0, 0);
    bEnc = ui_button(p->hwnd, ID_ENC, L"Encrypt", B_PRIMARY);
    bDec = ui_button(p->hwnd, ID_DEC, L"Decrypt", B_PLAIN);
    lOut = ui_label(p, L"Output", F_SMALL, C_MUTED);
    out = ui_memo(p, ID_OUT, true);
    bCopyKey = ui_button(p->hwnd, ID_COPYKEY, L"Copy key", B_PLAIN);
    bCopyOut = ui_button(p->hwnd, ID_COPYOUT, L"Copy output", B_PLAIN);
    bSwap = ui_button(p->hwnd, ID_SWAP, L"Use output as input", B_PLAIN);
    fileHelp = ui_label(p, L"Encrypting saves two new files next to the original: name.xor and name.xor.key. "
                           L"You need both to get the file back, so don\u2019t lose the key. "
                           L"The original file is never changed.", F_BODY, C_TEXT);
    status = ui_label(p, L"", F_BODY, C_MUTED);
    set_mode(p, TEXT_MODE);
}

static void layout(Page *p, int w, int h) {
    int cw = w - 64, x = 48, iw = cw - 32, top = 104, bottom = h - 32;
    for (int i = 0; i < 3; i++) ui_place(modes[i], x + i * 98, top + 16, 90, 34);
    if (mode == FILE_MODE) {
        ui_card(p, 32, top, cw, 230);
        ui_place(fileHelp, x, top + 66, iw < 620 ? iw : 620, 66);
        ui_place(bEnc, x, top + 142, 140, 38);
        ui_place(bDec, x + 148, top + 142, 140, 38);
        ui_place(status, x, top + 194, iw, 22);
        return;
    }
    ui_card(p, 32, top, cw, bottom - top);
    int box = (bottom - top - 306) / 2, y = top + 66;
    ui_place(lIn, x, y, iw, 20);
    ui_place(in, x, y + 22, iw, box);
    y += box + 34;
    ui_place(lKey, x, y, iw, 20);
    ui_place(key, x, y + 22, iw, 38);
    y += 74;
    ui_place(bEnc, x, y, 140, 38);
    ui_place(bDec, x + 148, y, 140, 38);
    ui_place(bCopyKey, x + 296, y, 110, 38);
    y += 50;
    ui_place(lOut, x, y, iw, 20);
    ui_place(out, x, y + 22, iw, box);
    y += box + 32;
    ui_place(bCopyOut, x, y, 120, 34);
    ui_place(bSwap, x + 128, y, 170, 34);
    ui_place(status, x + 312, y + 7, iw - 312, 22);
}

static void encrypt_text(void) {
    static const char set[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    int n;
    wchar_t *w = get_text(in);
    char *msg = to_utf8(w, &n);
    if (n == 0) say(C_BAD, L"Type a message first.");
    else {
        wchar_t *k = calloc((size_t)n + 1, sizeof *k), *hex = calloc((size_t)n * 3 + 1, sizeof *hex);
        if (!k || !hex) abort();
        for (int i = 0; i < n; i++) {
            k[i] = (wchar_t)set[random_below(62)];
            swprintf(hex + i * 3, 4, L"%02X ", (unsigned char)(msg[i] ^ (char)k[i]));
        }
        hex[n * 3 - 1] = 0;
        SetWindowTextW(key, k);
        SetWindowTextW(out, hex);
        say(C_GOOD, L"Encrypted. Keep the key.");
        free(k); free(hex);
    }
    free(w); free(msg);
}

static void decrypt_text(void) {
    int klen, n = 0;
    wchar_t *w = get_text(in), *kw = get_text(key);
    char *k = to_utf8(kw, &klen);
    unsigned char *raw = malloc(wcslen(w) + 1);
    if (!raw) abort();
    bool ok = true;
    int half = -1;
    for (wchar_t *c = w; *c && ok; c++) {
        int d = *c >= L'0' && *c <= L'9' ? *c - L'0'
              : *c >= L'a' && *c <= L'f' ? *c - L'a' + 10
              : *c >= L'A' && *c <= L'F' ? *c - L'A' + 10 : -1;
        if (d >= 0) {
            if (half < 0) half = d;
            else { raw[n++] = (unsigned char)(half << 4 | d); half = -1; }
        } else if (!wcschr(L" \r\n\t", *c) || half >= 0) ok = false;
    }
    if (!ok || half >= 0 || n == 0) say(C_BAD, L"The input should look like 1A 2B 3C.");
    else if (klen != n) ui_color(status, C_BAD), ui_text(status, L"Key is %d long, but %d is needed.", klen, n);
    else {
        for (int i = 0; i < n; i++) raw[i] ^= (unsigned char)k[i];
        wchar_t *msg = from_utf8((char *)raw, n);
        if (msg) { SetWindowTextW(out, msg); say(C_GOOD, L"Decrypted."); }
        else say(C_BAD, L"That key doesn\u2019t match this input.");
        free(msg);
    }
    free(w); free(kw); free(k); free(raw);
}

static bool read_number(HWND h, uint64_t *v) {
    wchar_t *s = get_text(h), *end;
    size_t len = wcslen(s);
    while (len && wcschr(L" \r\n\t", s[len - 1])) s[--len] = 0;
    errno = 0;
    *v = _wcstoui64(s, &end, 10);
    bool ok = s[0] >= L'0' && s[0] <= L'9' && !*end && errno == 0;
    free(s);
    return ok;
}

static void do_number(bool encrypt) {
    uint64_t n, k;
    if (!read_number(in, &n)) { say(C_BAD, L"The input must be a whole number."); return; }
    if (encrypt) {
        if (!random_bytes(&k, sizeof k)) return;
        ui_text(key, L"%llu", (unsigned long long)k);
    } else if (!read_number(key, &k)) { say(C_BAD, L"The key must be a whole number."); return; }
    ui_text(out, L"%llu", (unsigned long long)(n ^ k));
    say(C_GOOD, encrypt ? L"Encrypted. Keep the key." : L"Decrypted.");
}

static unsigned char *load(const wchar_t *path, size_t *n) {
    FILE *f = _wfopen(path, L"rb");
    if (!f) return NULL;
    _fseeki64(f, 0, SEEK_END);
    long long size = _ftelli64(f);
    rewind(f);
    unsigned char *d = size >= 0 && size <= MAX_FILE ? malloc((size_t)size + 1) : NULL;
    if (d && fread(d, 1, (size_t)size, f) != (size_t)size) { free(d); d = NULL; }
    fclose(f);
    *n = (size_t)size;
    return d;
}

// Refuses to replace a file that already exists.
static bool save(const wchar_t *path, const void *d, size_t n) {
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    DWORD done = 0;
    if (f == INVALID_HANDLE_VALUE) return false;
    bool ok = WriteFile(f, d, (DWORD)n, &done, NULL) && done == n;
    CloseHandle(f);
    if (!ok) DeleteFileW(path);
    return ok;
}

static void do_file(bool encrypt) {
    wchar_t path[MAX_PATH] = L"", a[MAX_PATH + 16], b[MAX_PATH + 16];
    OPENFILENAMEW o = { .lStructSize = sizeof o, .hwndOwner = g_main, .lpstrFile = path, .nMaxFile = MAX_PATH,
                        .lpstrFilter = encrypt ? L"All files\0*.*\0" : L"Encrypted files (*.xor)\0*.xor\0",
                        .Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR };
    if (!GetOpenFileNameW(&o)) return;
    size_t n = 0, kn = 0;
    unsigned char *k = NULL, *d = load(path, &n);
    if (!d) { say(C_BAD, L"Could not read that file (the limit is 256 MB)."); return; }
    if (encrypt) {
        swprintf(a, MAX_PATH + 16, L"%ls.xor", path);
        swprintf(b, MAX_PATH + 16, L"%ls.xor.key", path);
        k = malloc(n + 1);
        if (!k || !random_bytes(k, n)) say(C_BAD, L"Could not make a key.");
        else {
            for (size_t i = 0; i < n; i++) d[i] ^= k[i];
            if (!save(b, k, n)) say(C_BAD, L"Could not save. Does a .xor.key file already exist?");
            else if (!save(a, d, n)) { DeleteFileW(b); say(C_BAD, L"Could not save. Does a .xor file already exist?"); }
            else say(C_GOOD, L"Saved the .xor file and its key.");
        }
    } else {
        swprintf(b, MAX_PATH + 16, L"%ls.key", path);
        k = load(b, &kn);
        size_t len = wcslen(path);
        wcscpy(a, path);
        if (len > 4 && !_wcsicmp(a + len - 4, L".xor")) a[len - 4] = 0;
        // photo.png.xor -> photo.decrypted.png
        wchar_t *slash = wcsrchr(a, L'\\'), *dot = wcsrchr(a, L'.'), ext[MAX_PATH] = L"";
        if (dot && (!slash || dot > slash)) { wcscpy(ext, dot); *dot = 0; }
        wcscat(a, L".decrypted");
        wcscat(a, ext);
        if (!k) say(C_BAD, L"Its .key file isn\u2019t in the same folder.");
        else if (kn != n) say(C_BAD, L"That key doesn\u2019t belong to this file.");
        else {
            for (size_t i = 0; i < n; i++) d[i] ^= k[i];
            if (save(a, d, n)) {
                slash = wcsrchr(a, L'\\');
                ui_color(status, C_GOOD);
                ui_text(status, L"Saved %ls", slash ? slash + 1 : a);
            } else say(C_BAD, L"Could not save. Was it already decrypted?");
        }
    }
    free(d); free(k);
}

static void command(Page *p, int id, int code) {
    (void)code;
    if (id >= ID_MODE && id < ID_MODE + 3) { set_mode(p, id - ID_MODE); return; }
    if (id == ID_ENC || id == ID_DEC) {
        bool e = id == ID_ENC;
        if (mode == FILE_MODE) do_file(e);
        else if (mode == NUMBER_MODE) do_number(e);
        else if (e) encrypt_text();
        else decrypt_text();
    } else if (id == ID_COPYKEY || id == ID_COPYOUT) {
        wchar_t *s = get_text(id == ID_COPYKEY ? key : out);
        if (*s && copy_text(s)) say(C_GOOD, L"Copied.");
        free(s);
    } else if (id == ID_SWAP) {
        wchar_t *s = get_text(out);
        if (*s) { SetWindowTextW(in, s); SetWindowTextW(out, L""); say(C_MUTED, L""); }
        free(s);
    }
}

Page page_xor = { .title = L"XOR cipher",
    .subtitle = L"Scramble text, a number or a file with a random key.",
    .create = create, .layout = layout, .command = command };
