#pragma once
#include <stdint.h>

// Scrollable on-screen menu drawn with the game's own DrawRect / _BG_DISPLAY_TEXT.
// 12 rows per page, cursor counter [x/N], breadcrumbs, hold-to-scroll, themes, XY offset.

void ui_set_root(void (*page)(void));
void ui_toggle_open_with_r1_o(void);
bool ui_is_open(void);
void ui_force_close(void);
void ui_tick(void);

// immediate-mode items, called from inside a page build function
void ui_title(const char *label);
void ui_toggle(const char *label, int *state);
void ui_submenu(const char *label, void (*page)(void));
void ui_action(const char *label, void (*fn)(void));
void ui_scroll_int(const char *label, int *val, int lo, int hi, int step);
void ui_scroll_opt(const char *label, int *idx, const char *const *opts, int count);
void ui_notify(const char *msg);

// debug overlay (top-left), drawn every frame while enabled
void ui_set_debug_line(int line, const char *text);
void ui_clear_debug_lines(void);
void ui_draw_debug_overlay(void);
