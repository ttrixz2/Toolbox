// To add a tool: write a Page in its own file, declare it here,
// then add it to the list at the top of main.c.
#ifndef PAGES_H
#define PAGES_H
#include "../ui.h"

extern Page page_calculator, page_xor, page_keygen, page_http, page_clicker, page_clipboard,
    page_tiler, page_startup, page_spammer, page_squawk, page_temperature, page_points, page_spicetify,
    page_flightdeck;

void app_show_page(Page *p);

// Global hotkey id ranges
enum { HK_CLICK_TOGGLE = 1, HK_CLICK_STOP = 2, HK_CLIP = 10, HK_TILE = 20 };
void clicker_hotkey(int id);
void clicker_shutdown(void);
void clipboard_changed(void);
void clipboard_hotkey(void);
void tiler_hotkey(int id);
void flightdeck_update(void);
void flightdeck_moved(void);
void flightdeck_shutdown(void);
#endif
