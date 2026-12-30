#include "util.h"
#include "ui.h"
#include <bcrypt.h>
#include <stdlib.h>
#include <string.h>

bool random_bytes(void *buf, size_t n) {
    return BCryptGenRandom(NULL, buf, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}

unsigned random_below(unsigned limit) {
    unsigned v, max = 0xFFFFFFFFu - 0xFFFFFFFFu % limit;
    do {
        if (!random_bytes(&v, sizeof v)) abort();
    } while (v >= max);
    return v % limit;
}

wchar_t *get_text(HWND h) {
    int n = GetWindowTextLengthW(h);
    wchar_t *s = calloc((size_t)n + 1, sizeof *s);
    if (!s) abort();
    GetWindowTextW(h, s, n + 1);
    return s;
}

bool copy_text(const wchar_t *s) {
    size_t bytes = (wcslen(s) + 1) * sizeof *s;
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!mem) return false;
    memcpy(GlobalLock(mem), s, bytes);
    GlobalUnlock(mem);
    if (OpenClipboard(g_main)) {
        EmptyClipboard();
        bool ok = SetClipboardData(CF_UNICODETEXT, mem) != NULL;
        CloseClipboard();
        if (ok) return true; // Windows owns the memory now
    }
    GlobalFree(mem);
    return false;
}

char *to_utf8(const wchar_t *s, int *len) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL);
    char *out = malloc((size_t)n + 1);
    if (!out) abort();
    WideCharToMultiByte(CP_UTF8, 0, s, -1, out, n, NULL, NULL);
    out[n] = 0;
    if (len) *len = n - 1;
    return out;
}

wchar_t *from_utf8(const char *s, int len) {
    if (len == 0) return calloc(1, sizeof(wchar_t));
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, len, NULL, 0);
    if (n <= 0) return NULL;
    wchar_t *out = calloc((size_t)n + 1, sizeof *out);
    if (!out) abort();
    MultiByteToWideChar(CP_UTF8, 0, s, len, out, n);
    return out;
}
