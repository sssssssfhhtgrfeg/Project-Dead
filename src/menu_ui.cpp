#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "menu_ui.h"
#include "native_invoker.h"
#include "cheats.h"

// ---- RDR2 frontend controls (joaat of INPUT_FRONTEND_*) ----
static const uint32_t CTRL_RB     = 0x17BEC168u;  // R1
static const uint32_t CTRL_CANCEL = 0x156F7119u;  // O
static const uint32_t CTRL_UP     = 0x6319DB71u;
static const uint32_t CTRL_DOWN   = 0x05CA7C52u;
static const uint32_t CTRL_LEFT   = 0xA65EBAB4u;
static const uint32_t CTRL_RIGHT  = 0xDEB34313u;
static const uint32_t CTRL_ACCEPT = 0xC7B5340Au;  // X

// ---- drawing helpers ----
static void ui_draw_rect(float x, float y, float w, float h, int r, int g, int b, int a) {
    NCall(NAT_DRAW_RECT, fbits(x), fbits(y), fbits(w), fbits(h),
          (uint32_t)r, (uint32_t)g, (uint32_t)b, (uint32_t)a, (uint32_t)0, (uint32_t)1);
}

static void ui_escape_text(char *out, size_t capacity, const char *text) {
    size_t used = 0;
    if (!capacity) return;
    for (; *text; text++) {
        const char *escaped = 0;
        if (*text == '&') escaped = "&amp;";
        else if (*text == '<') escaped = "&lt;";
        else if (*text == '>') escaped = "&gt;";
        size_t len = escaped ? strlen(escaped) : 1;
        if (len >= capacity - used) break;
        memcpy(out + used, escaped ? escaped : text, len);
        used += len;
    }
    out[used] = '\0';
}

static void ui_draw_text(const char *text, float x, float y, int size,
                         const char *face, const char *hex, const char *align) {
    char escaped[384], buf[640];
    ui_escape_text(escaped, sizeof escaped, text ? text : "");
    snprintf(buf, sizeof buf,
             "<TEXTFORMAT INDENT='0' LEFTMARGIN='0' RIGHTMARGIN='0' LEADING='0'>"
             "<FONT FACE='$%s' COLOR='#%s' SIZE='%d'><P ALIGN='%s'>%s</P></FONT></TEXTFORMAT>",
             face, hex, size, align, escaped);
    uint64_t a1[3] = { 10, ptrbits("LITERAL_STRING"), ptrbits(buf) };
    const char *lit = (const char *)(uintptr_t)NCall(NAT_VAR_STRING, a1[0], a1[1], a1[2]);
    uint64_t a2[4] = { 42, ptrbits("COLOR_STRING"), 0, ptrbits(lit) };
    const char *col = (const char *)(uintptr_t)NCall(NAT_VAR_STRING, a2[0], a2[1], a2[2], a2[3]);
    NCall(NAT_BG_DISPLAY_TEXT, ptrbits(col), fbits(x), fbits(y));
}

static int ui_ctrl_pressed(uint32_t c) {
    return (int)NCall(NAT_IS_CONTROL_PRESSED, (uint32_t)0, c);
}
static int ui_ctrl_just_dis(uint32_t c) {
    return (int)NCall(NAT_IS_DISABLED_CONTROL_JUST_PRESSED, (uint32_t)0, c);
}
static int ui_ctrl_dis_pressed(uint32_t c) {
    return (int)NCall(NAT_IS_DISABLED_CONTROL_PRESSED, (uint32_t)0, c);
}
static void ui_disable_ctrl(uint32_t c) {
    NCall(NAT_DISABLE_CONTROL_ACTION, (uint32_t)0, c, (uint32_t)1);
}
static void ui_input_excl(uint32_t c) {
    NCall(NAT_SET_INPUT_EXCLUSIVE, (uint32_t)0, c);
}
static void ui_sound(const char *name) {
    NCall(NAT_PLAY_SOUND_FRONTEND, ptrbits(name), ptrbits("HUD_PLAYER_MENU"), (uint32_t)1, (uint32_t)0);
}

// ---- themes ----
struct UiTheme {
    int brand[4], banner[4], body[4], hot[4], help[4], toast[4];
    const char *brandText, *titleText, *rowText, *hotText, *noteText, *dimText;
};
static const UiTheme kThemes[] = {
    { {122,20,24,240}, {60,10,12,235}, {18,14,10,210}, {214,158,48,235}, {18,14,10,235}, {18,14,10,238},
      "F2E9D0", "E8D9B8", "D8C9A8", "1A1206", "E8D9B8", "B9A98A" },
    { {150,112,24,240}, {72,54,10,235}, {24,20,8,215}, {245,200,70,240}, {24,20,8,238}, {24,20,8,240},
      "FFF2C8", "F5E6B8", "EAD9A8", "1A1206", "FFE9A8", "C9B77F" },
    { {24,52,104,240}, {14,28,58,235}, {8,12,24,215}, {86,152,235,240}, {8,12,24,238}, {8,12,24,240},
      "E6F0FF", "CFE2FF", "B9CDEB", "06101F", "D6E6FF", "8FA6C8" },
    { {64,64,64,240}, {34,34,34,235}, {12,12,12,215}, {205,205,205,240}, {12,12,12,238}, {12,12,12,240},
      "F5F5F5", "EDEDED", "D8D8D8", "101010", "F0F0F0", "A8A8A8" },
};

static const UiTheme &ui_theme(void) {
    int t = g_feat.menu_theme;
    if (t < 0 || t >= (int)(sizeof kThemes / sizeof kThemes[0])) t = 0;
    return kThemes[t];
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ---- menu state ----
enum { UI_TOGGLE, UI_SUBMENU, UI_ACTION, UI_SCROLL_INT, UI_SCROLL_OPT };
#define UI_MAX_ITEMS 96
#define UI_MAX_DEPTH 8
#define UI_ROWS_PER_PAGE 12

struct UiItem {
    int kind;
    const char *label;
    int *state;
    void (*page)(void);
    void (*fn)(void);
    int lo, hi, step;
    const char *const *opts;
    int nopts;
};

static UiItem      s_items[UI_MAX_ITEMS];
static int         s_itemCount;
static const char *s_banner;

static void      (*s_root)(void);
static void      (*s_stack[UI_MAX_DEPTH])(void);
static const char *s_crumb[UI_MAX_DEPTH];
static int         s_savedCursor[UI_MAX_DEPTH];
static int         s_savedStart[UI_MAX_DEPTH];
static int         s_sp;
static int         s_cursor;

static int         s_open;
static int         s_comboPrev;
static int         s_justOpened;
static float       s_hotY = -1.0f;
static float       s_anim;
static char        s_noteMsg[128];
static int         s_noteTimer;

static char        s_debugLines[8][128];
static int         s_debugCount;

static const uint32_t s_nav[] = {
    CTRL_UP, CTRL_DOWN, CTRL_LEFT, CTRL_RIGHT, CTRL_ACCEPT, CTRL_CANCEL
};

// ---- public: lifecycle ----
bool ui_is_open(void) { return s_open != 0; }

void ui_set_root(void (*page)(void)) {
    s_root = page;
    s_stack[0] = page;
    s_crumb[0] = "Main";
    s_sp = 0;
    s_cursor = 0;
}

void ui_force_close(void) {
    s_open = 0;
    s_sp = 0;
    s_itemCount = 0;
    s_noteTimer = 0;
}

void ui_toggle_open_with_r1_o(void) {
    int combo = ui_ctrl_pressed(CTRL_RB) && ui_ctrl_pressed(CTRL_CANCEL);
    int fresh = combo && !s_comboPrev;
    s_comboPrev = combo;
    if (!fresh) return;
    s_open = !s_open;
    if (s_open) {
        s_sp = 0;
        s_cursor = 0;
        s_stack[0] = s_root;
        s_crumb[0] = "Main";
        s_justOpened = 1;
        s_anim = 0.0f;
        s_hotY = -1.0f;
        s_noteTimer = 0;
        ui_sound("MENU_ENTER");
    } else {
        ui_sound("MENU_CLOSE");
    }
}

// ---- public: item registration ----
void ui_title(const char *label) { s_banner = label; }

static UiItem *ui_push(int kind, const char *label) {
    if (s_itemCount >= UI_MAX_ITEMS) return 0;
    UiItem *it = &s_items[s_itemCount++];
    memset(it, 0, sizeof *it);
    it->kind = kind;
    it->label = label ? label : "";
    return it;
}
void ui_toggle(const char *label, int *state) {
    UiItem *it = ui_push(UI_TOGGLE, label); if (it) it->state = state;
}
void ui_submenu(const char *label, void (*page)(void)) {
    UiItem *it = ui_push(UI_SUBMENU, label); if (it) it->page = page;
}
void ui_action(const char *label, void (*fn)(void)) {
    UiItem *it = ui_push(UI_ACTION, label); if (it) it->fn = fn;
}
void ui_scroll_int(const char *label, int *val, int lo, int hi, int step) {
    UiItem *it = ui_push(UI_SCROLL_INT, label);
    if (it) { it->state = val; it->lo = lo; it->hi = hi; it->step = step ? step : 1; }
}
void ui_scroll_opt(const char *label, int *idx, const char *const *opts, int count) {
    UiItem *it = ui_push(UI_SCROLL_OPT, label);
    if (it) { it->state = idx; it->opts = opts; it->nopts = count; }
}
void ui_notify(const char *msg) {
    snprintf(s_noteMsg, sizeof s_noteMsg, "%s", msg ? msg : "");
    s_noteTimer = 150;
}

void ui_set_debug_line(int line, const char *text) {
    if (line < 0 || line >= 8) return;
    snprintf(s_debugLines[line], sizeof s_debugLines[line], "%s", text ? text : "");
    if (line + 1 > s_debugCount) s_debugCount = line + 1;
}
void ui_clear_debug_lines(void) {
    for (int i = 0; i < 8; i++) s_debugLines[i][0] = '\0';
    s_debugCount = 0;
}

// ---- drawing ----
static void ui_checkbox(float cx, float cy, int on, const UiTheme &th) {
    ui_draw_rect(cx, cy, 0.014f, 0.021f, 60, 48, 30, 240);
    ui_draw_rect(cx, cy, 0.010f, 0.015f, 18, 14, 10, 255);
    if (on) {
        ui_draw_rect(cx, cy, 0.007f, 0.010f, (th.hot[0] * 2 + 80) / 3, (th.hot[1] * 2 + 80) / 3,
                     (th.hot[2] * 2 + 60) / 3, 255);
    }
}

static void ui_draw_menu(void) {
    const UiTheme &th = ui_theme();
    const float MW = 0.236f;
    const int offX = clampi(g_feat.menu_x, 0, 30);
    const int offY = clampi(g_feat.menu_y, 0, 30);
    const float MX = 0.825f - (float)offX * 0.005f;
    const float OY = (float)offY * 0.004f;
    const float bannerY = 0.150f + OY, bannerH = 0.040f;
    const float rowH = 0.035f;
    const float firstRowY = bannerY + bannerH * 0.5f + rowH * 0.5f + 0.006f;
    const float textL = MX - MW * 0.5f + 0.012f;
    const float textR = MX + MW * 0.5f - 0.016f;
    const float dx = (1.0f - s_anim) * 0.10f;
    const float cx = 2.0f * (MX + dx) - 1.0f;

    // brand box
    const float brandH = 0.044f;
    const float brandY = bannerY - bannerH * 0.5f - brandH * 0.5f - 0.003f;
    ui_draw_rect(MX + dx, brandY, MW, brandH, th.brand[0], th.brand[1], th.brand[2], th.brand[3]);
    ui_draw_text("RDR2 OFFLINE SANDBOX", cx, brandY - 24 * 0.0004f, 24, "title", th.brandText, "CENTER");

    // breadcrumbs
    char crumbs[192];
    crumbs[0] = '\0';
    size_t used = 0;
    for (int i = 0; i <= s_sp && i < UI_MAX_DEPTH; i++) {
        const char *c = s_crumb[i] ? s_crumb[i] : "?";
        if (used + strlen(c) + 4 >= sizeof crumbs) break;
        if (i) { strcpy(crumbs + used, " > "); used += 3; }
        strcpy(crumbs + used, c); used += strlen(c);
    }
    ui_draw_text(crumbs, 0.02f, 0.030f + OY, 15, "body", th.dimText, "LEFT");

    // page title + counter
    int pageStart = (s_cursor / UI_ROWS_PER_PAGE) * UI_ROWS_PER_PAGE;
    int pageEnd = pageStart + UI_ROWS_PER_PAGE;
    if (pageEnd > s_itemCount) pageEnd = s_itemCount;
    char banner[160];
    if (s_itemCount > 0)
        snprintf(banner, sizeof banner, "%s   [ %d / %d ]", s_banner ? s_banner : "Menu", s_cursor + 1, s_itemCount);
    else
        snprintf(banner, sizeof banner, "%s", s_banner ? s_banner : "Menu");
    ui_draw_rect(MX + dx, bannerY, MW, bannerH, th.banner[0], th.banner[1], th.banner[2], th.banner[3]);
    ui_draw_text(banner, cx, bannerY - 21 * 0.0004f, 21, "body", th.titleText, "CENTER");

    if (s_itemCount <= 0) {
        ui_draw_text("Empty page", cx, firstRowY, 20, "body", th.dimText, "CENTER");
        return;
    }

    const int rowsOnPage = pageEnd - pageStart;
    const float bodyH = (float)rowsOnPage * rowH;
    const float bodyY = firstRowY + bodyH * 0.5f - rowH * 0.5f;
    ui_draw_rect(MX + dx, bodyY, MW, bodyH, th.body[0], th.body[1], th.body[2], th.body[3]);

    // highlight: snaps when the page changes, then eases toward the row
    float targetY = firstRowY + (float)(s_cursor - pageStart) * rowH;
    if (s_hotY < 0.0f || targetY < firstRowY - 0.001f || targetY > firstRowY + bodyH) s_hotY = targetY;
    else s_hotY += (targetY - s_hotY) * 0.35f;
    ui_draw_rect(MX + dx, s_hotY, MW, rowH, th.hot[0], th.hot[1], th.hot[2], th.hot[3]);

    for (int i = pageStart; i < pageEnd; i++) {
        float cy = firstRowY + (float)(i - pageStart) * rowH;
        int hot = (i == s_cursor);
        const char *hex = hot ? th.hotText : th.rowText;
        float ty = cy - 0.012f;
        UiItem *it = &s_items[i];
        char lb[160];
        if (it->kind == UI_SCROLL_INT) {
            snprintf(lb, sizeof lb, "%s:  [ %d ]", it->label, it->state ? *it->state : 0);
            ui_draw_text(lb, textL + dx, ty, 20, "body", hex, "LEFT");
        } else if (it->kind == UI_SCROLL_OPT) {
            int idx = it->state ? *it->state : 0;
            const char *v = (it->opts && idx >= 0 && idx < it->nopts) ? it->opts[idx] : "";
            snprintf(lb, sizeof lb, "%s:  [ %s ]", it->label, v);
            ui_draw_text(lb, textL + dx, ty, 20, "body", hex, "LEFT");
        } else {
            ui_draw_text(it->label, textL + dx, ty, 20, "body", hex, "LEFT");
            if (it->kind == UI_TOGGLE) ui_checkbox(textR + dx, cy, it->state && *it->state, th);
            else if (it->kind == UI_SUBMENU) ui_draw_text(">", textR + dx - 0.014f, ty, 20, "body", hex, "LEFT");
        }
    }

    // help box
    const UiItem *sel = &s_items[s_cursor];
    int scroller = sel->kind == UI_SCROLL_INT || sel->kind == UI_SCROLL_OPT;
    float helpY = firstRowY + (float)rowsOnPage * rowH + 0.008f;
    ui_draw_rect(MX + dx, helpY + 0.036f, MW, 0.072f, th.help[0], th.help[1], th.help[2], th.help[3]);
    char l1[128], l2[128];
    int pages = (s_itemCount + UI_ROWS_PER_PAGE - 1) / UI_ROWS_PER_PAGE;
    int pageNo = s_cursor / UI_ROWS_PER_PAGE + 1;
    snprintf(l1, sizeof l1, "%s  (%d/%d)",
             scroller ? "Left/Right: change (hold)" : "Up/Down: navigate (hold)", pageNo, pages);
    snprintf(l2, sizeof l2, "%s  O: %s",
             scroller ? "X: next value" : (sel->kind == UI_SUBMENU ? "X: open" : "X: select"),
             s_sp == 0 ? "close" : "back");
    ui_draw_text(l1, textL + dx, helpY + 0.001f, 14, "body", th.titleText, "LEFT");
    ui_draw_text(l2, textL + dx, helpY + 0.026f, 14, "body", th.titleText, "LEFT");
}

static void ui_draw_toast(void) {
    if (s_noteTimer <= 0 || !s_noteMsg[0]) return;
    const UiTheme &th = ui_theme();
    ui_draw_rect(0.5f, 0.910f, 0.42f, 0.044f, th.toast[0], th.toast[1], th.toast[2], th.toast[3]);
    ui_draw_text(s_noteMsg, 0.0f, 0.910f - 20 * 0.0004f, 19, "body", th.noteText, "CENTER");
}

void ui_draw_debug_overlay(void) {
    if (s_debugCount <= 0 || !s_debugLines[0][0]) return;
    const UiTheme &th = ui_theme();
    int lines = 0;
    for (int i = 0; i < s_debugCount && i < 8; i++) if (s_debugLines[i][0]) lines = i + 1;
    if (!lines) return;
    float top = 0.030f;
    float lineH = 0.026f;
    float h = (float)lines * lineH + 0.012f;
    ui_draw_rect(0.270f, top + h * 0.5f, 0.500f, h, 10, 10, 12, 170);
    for (int i = 0; i < lines; i++)
        ui_draw_text(s_debugLines[i], 0.025f, top + 0.004f + (float)i * lineH, 17, "body", th.titleText, "LEFT");
}

// ---- per-frame tick ----
struct HoldState { int frames; int prevHeld; };
static int read_hold(HoldState *h, uint32_t ctrl, int allowRepeat) {
    int held = ui_ctrl_dis_pressed(ctrl);
    int just = ui_ctrl_just_dis(ctrl);
    int trig = 0;
    if (held) {
        if (!h->prevHeld || just) {
            trig = 1;
            h->frames = 0;
        } else {
            h->frames++;
            if (allowRepeat && h->frames > 18 && ((h->frames - 18) % 4) == 0) trig = 1;
        }
    } else {
        h->frames = 0;
    }
    h->prevHeld = held;
    return trig;
}

void ui_tick(void) {
    if (!s_open) return;
    static HoldState hUp, hDown, hLeft, hRight;
    static int s_acceptPrev, s_cancelPrev;

    s_anim += (1.0f - s_anim) * 0.25f;
    if (s_noteTimer > 0) s_noteTimer--;

    for (unsigned i = 0; i < sizeof s_nav / sizeof s_nav[0]; i++) {
        ui_disable_ctrl(s_nav[i]);
        ui_input_excl(s_nav[i]);
    }

    int up = read_hold(&hUp, CTRL_UP, 1);
    int down = read_hold(&hDown, CTRL_DOWN, 1);
    int left = read_hold(&hLeft, CTRL_LEFT, 1);
    int right = read_hold(&hRight, CTRL_RIGHT, 1);
    int aNow = ui_ctrl_just_dis(CTRL_ACCEPT);
    int cNow = ui_ctrl_just_dis(CTRL_CANCEL);
    int accept = aNow && !s_acceptPrev; s_acceptPrev = aNow;
    int cancel = cNow && !s_cancelPrev; s_cancelPrev = cNow;

    if (s_justOpened) {
        s_justOpened = 0;
        up = down = left = right = accept = cancel = 0;
    }

    // build the current page
    s_itemCount = 0;
    s_banner = "Menu";
    void (*page)(void) = s_stack[s_sp];
    if (page) page();
    if (s_cursor >= s_itemCount) s_cursor = s_itemCount > 0 ? s_itemCount - 1 : 0;
    if (s_cursor < 0) s_cursor = 0;

    // back / close
    if (cancel) {
        if (s_sp == 0) {
            s_open = 0;
            ui_sound("MENU_CLOSE");
            return;
        }
        s_sp--;
        s_cursor = s_savedCursor[s_sp];
        s_hotY = -1.0f;
        ui_sound("BACK");
        return;
    }

    // cursor movement (clamped at ends, hold repeats)
    if (s_itemCount > 0) {
        int before = s_cursor;
        if (up)   s_cursor = (s_cursor <= 0) ? s_itemCount - 1 : s_cursor - 1;
        if (down) s_cursor = (s_cursor >= s_itemCount - 1) ? 0 : s_cursor + 1;
        if (before != s_cursor) {
            if ((before / UI_ROWS_PER_PAGE) != (s_cursor / UI_ROWS_PER_PAGE)) s_hotY = -1.0f;
            ui_sound("NAV_UP");
        }
    }

    // left/right adjust scrollers
    if ((left || right) && s_itemCount > 0) {
        UiItem *it = &s_items[s_cursor];
        if (it->kind == UI_SCROLL_INT && it->state) {
            *it->state += right ? it->step : -it->step;
            if (*it->state < it->lo) *it->state = it->lo;
            if (*it->state > it->hi) *it->state = it->hi;
            ui_sound("NAV_LEFT");
        } else if (it->kind == UI_SCROLL_OPT && it->state && it->nopts > 0) {
            *it->state = (*it->state + (right ? 1 : -1) + it->nopts) % it->nopts;
            ui_sound("NAV_LEFT");
        }
    }

    // select / toggle / push
    if (accept && s_itemCount > 0) {
        UiItem *it = &s_items[s_cursor];
        if (it->kind == UI_TOGGLE) {
            if (it->state) {
                *it->state = !*it->state;
                snprintf(s_noteMsg, sizeof s_noteMsg, "%s: %s", it->label, *it->state ? "ENABLED" : "DISABLED");
                s_noteTimer = 150;
            }
            ui_sound("SELECT");
        } else if (it->kind == UI_ACTION) {
            ui_notify(it->label);
            if (it->fn) it->fn();
            ui_sound("SELECT");
        } else if (it->kind == UI_SUBMENU) {
            if (it->page && s_sp < UI_MAX_DEPTH - 1) {
                s_savedCursor[s_sp] = s_cursor;
                s_savedStart[s_sp] = (s_cursor / UI_ROWS_PER_PAGE) * UI_ROWS_PER_PAGE;
                s_sp++;
                s_stack[s_sp] = it->page;
                s_crumb[s_sp] = it->label;
                s_cursor = 0;
                s_hotY = -1.0f;
                ui_sound("SELECT");
                return;
            }
        } else if (it->kind == UI_SCROLL_INT) {
            if (it->state) {
                *it->state += it->step;
                if (*it->state > it->hi) *it->state = it->lo;
            }
            ui_sound("SELECT");
        } else if (it->kind == UI_SCROLL_OPT) {
            if (it->state && it->nopts > 0) *it->state = (*it->state + 1) % it->nopts;
            ui_sound("SELECT");
        }
    }

    ui_draw_menu();
    ui_draw_toast();
}
