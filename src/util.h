#ifndef UTIL_H
#define UTIL_H
#include <windows.h>
#include <stdbool.h>
#include <stddef.h>

bool random_bytes(void *buf, size_t n);      // Windows' secure random generator
unsigned random_below(unsigned limit);
wchar_t *get_text(HWND h);                   // free() the result
bool copy_text(const wchar_t *s);
char *to_utf8(const wchar_t *s, int *len);   // free() the result
wchar_t *from_utf8(const char *s, int len);  // free() the result, NULL if not valid UTF-8
#endif
