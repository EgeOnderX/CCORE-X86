/* CCORE v1.0 - clock.c : Clock, Calendar, Stopwatch and Timer
 *   Clock     analog + digital clock from the CMOS real-time clock, date, day of year, ISO week
 *   Calendar  month view (Monday first), previous / next month, Today, click a day for its details
 *   Stopwatch start / stop / lap / reset, 1/100 s resolution
 *   Timer     countdown up to 99:59, beeps through the PC speaker when it reaches zero                                 */
#include "../System/DWM.h"

enum { T_CLOCK, T_CAL, T_SW, T_TIMER };
static struct {
    int tab, cy, cm, sel_d, sel_m, sel_y;                       /* calendar: shown month, selected day */
    int sw_run, nlap; u32 sw_start, sw_acc, lap[8];
    int tm_set, tm_run, tm_rings; u32 tm_end, tm_left, tm_next;  /* timer (seconds / ticks) */
} c;
static const char *const month_name[12] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static const char *const mon3[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
static const char *const day_name[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };

/* ---------- calendar maths ---------- */
static int leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
static int dim(int y, int m) { static const u8 d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; return (m == 2 && leap(y)) ? 29 : d[m - 1]; }
static int dow(int y, int m, int d) { static const int t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 }; if (m < 3) y--; return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7; }   /* 0 = Sunday */
static int doy(int y, int m, int d) { int n = d; for (int i = 1; i < m; i++) n += dim(y, i); return n; }
static int weeks_in(int y) { int j1 = dow(y, 1, 1); return (j1 == 4 || (leap(y) && j1 == 3)) ? 53 : 52; }
static int iso_week(int y, int m, int d) {
    int wd = dow(y, m, d); if (wd == 0) wd = 7;
    int w = (doy(y, m, d) - wd + 10) / 7;
    if (w < 1) return weeks_in(y - 1);
    if (w > weeks_in(y)) return 1;
    return w;
}

/* ---------- drawing helpers ---------- */
static void hand(int cx, int cy, int a, int len, u8 col) {
    g3_line(cx, cy, cx + (g3_sin(a) * len >> 8), cy - (g3_cos(a) * len >> 8), col);
}
static void big_time(int x, int y, u32 cs, int hundredths) {   /* MM:SS or MM:SS.cc at scale 2 */
    char b[16], *p = fmt_2d(b, (cs / 6000) % 100); *p++ = ':'; p = fmt_2d(p, (cs / 100) % 60);
    if (hundredths) { *p++ = '.'; p = fmt_2d(p, cs % 100); }
    *p = 0; gfx_text_big(x, y, b, C_BLACK, 2);
}
static void draw_clock(void) {
    int h, m, s, y, mo, d; rtc_read(&h, &m, &s); rtc_date(&y, &mo, &d);
    int cx = 82, cy = 94;
    gfx_rect(cx - 59, cy - 59, 119, 119, C_LGRAY);
    for (int i = 0; i < 60; i++) {
        int a = i * 256 / 60, r0 = (i % 5 == 0) ? 49 : 54;
        g3_line(cx + (g3_sin(a) * r0 >> 8), cy - (g3_cos(a) * r0 >> 8), cx + (g3_sin(a) * 57 >> 8), cy - (g3_cos(a) * 57 >> 8), i % 5 == 0 ? C_BLACK : C_DGRAY);
    }
    gfx_text(cx - 8, cy - 46, "12", C_BLUE); gfx_text(cx + 38, cy - 4, "3", C_BLUE); gfx_text(cx - 4, cy + 38, "6", C_BLUE); gfx_text(cx - 44, cy - 4, "9", C_BLUE);
    hand(cx, cy, ((h % 12) * 60 + m) * 256 / 720, 28, C_BLACK); hand(cx + 1, cy, ((h % 12) * 60 + m) * 256 / 720, 28, C_BLACK);
    hand(cx, cy, (m * 60 + s) * 256 / 3600, 42, C_BLUE);
    hand(cx, cy, s * 256 / 60, 48, C_RED);
    gfx_rect(cx - 1, cy - 1, 3, 3, C_BLACK);
    char b[24], *p = fmt_2d(b, h); *p++ = ':'; p = fmt_2d(p, m); *p++ = ':'; fmt_2d(p, s);
    gfx_text_big(158, 38, b, C_BLACK, 2);
    gfx_text(158, 62, day_name[dow(y, mo, d)], C_BLUE);
    p = fmt_u(b, d); p = fmt_str(p, " "); p = fmt_str(p, mon3[mo - 1]); p = fmt_str(p, " "); fmt_u(p, y); gfx_text(158, 72, b, C_BLACK);
    p = fmt_str(b, "Day "); p = fmt_u(p, doy(y, mo, d)); p = fmt_str(p, " of "); fmt_u(p, leap(y) ? 366 : 365); gfx_text(158, 86, b, C_DGRAY);
    p = fmt_str(b, "Week "); fmt_u(p, iso_week(y, mo, d)); gfx_text(158, 95, b, C_DGRAY);
    u32 up = uptime_secs(); p = fmt_str(b, "Up "); p = fmt_u(p, up / 3600); p = fmt_str(p, "h "); p = fmt_u(p, (up / 60) % 60); p = fmt_str(p, "m "); p = fmt_u(p, up % 60); fmt_str(p, "s");
    gfx_text(158, 109, b, C_DGRAY);
    gfx_text(158, 126, "Clock: CMOS RTC", C_DGRAY);
}
static void draw_cal(void) {
    int ty, tm, td; rtc_date(&ty, &tm, &td);
    char b[32], *p;
    gfx_button(3, 19, 22, 13, "<", 0); gfx_button(27, 19, 22, 13, ">", 0); gfx_button(51, 19, 46, 13, "Today", 0);
    p = fmt_str(b, month_name[c.cm - 1]); p = fmt_str(p, " "); fmt_u(p, c.cy); gfx_text_n(104, 22, b, C_BLUE, 20);
    static const char *const wd[7] = { "Mo", "Tu", "We", "Th", "Fr", "Sa", "Su" };
    for (int i = 0; i < 7; i++) gfx_text(10 + i * 28 + 6, 37, wd[i], i >= 5 ? C_RED : C_DGRAY);
    int first = (dow(c.cy, c.cm, 1) + 6) % 7, n = dim(c.cy, c.cm);
    for (int dd = 1; dd <= n; dd++) {
        int cell = first + dd - 1, x = 10 + (cell % 7) * 28, y = 48 + (cell / 7) * 16;
        int today = (c.cy == ty && c.cm == tm && dd == td), sel = (c.cy == c.sel_y && c.cm == c.sel_m && dd == c.sel_d);
        if (today) gfx_rect(x, y, 26, 14, C_BLUE); else if (sel) { gfx_frame(x, y, 26, 14, C_RED); }
        p = fmt_u(b, dd); gfx_text(x + 13 - ((int)(p - b) * 8) / 2, y + 3, b, today ? C_WHITE : (cell % 7 >= 5 ? C_RED : C_BLACK));
    }
    int wdn = dow(c.sel_y, c.sel_m, c.sel_d);
    gfx_text(214, 38, "Selected", C_DGRAY);
    gfx_text_n(214, 50, day_name[wdn], C_BLACK, 10);
    p = fmt_u(b, c.sel_d); p = fmt_str(p, " "); fmt_str(p, mon3[c.sel_m - 1]); gfx_text(214, 60, b, C_BLACK);
    fmt_u(b, c.sel_y); gfx_text(214, 70, b, C_BLACK);
    p = fmt_str(b, "Day "); fmt_u(p, doy(c.sel_y, c.sel_m, c.sel_d)); gfx_text(214, 84, b, C_DGRAY);
    p = fmt_str(b, "Week "); fmt_u(p, iso_week(c.sel_y, c.sel_m, c.sel_d)); gfx_text(214, 93, b, C_DGRAY);
    gfx_text(214, 107, leap(c.sel_y) ? "Leap year" : "Not leap", C_DGRAY);
}
static u32 sw_now(void) { return c.sw_acc + (c.sw_run ? sys_ticks - c.sw_start : 0); }
static void draw_sw(void) {
    big_time(20, 28, sw_now(), 1);
    gfx_button(20, 52, 56, 14, c.sw_run ? "Stop" : "Start", c.sw_run); gfx_button(80, 52, 40, 14, "Lap", 0); gfx_button(124, 52, 50, 14, "Reset", 0);
    for (int i = 0; i < c.nlap; i++) {
        char b[24], *p = fmt_str(b, "Lap "); p = fmt_u(p, i + 1); p = fmt_str(p, "  "); p = fmt_2d(p, (c.lap[i] / 6000) % 100); *p++ = ':'; p = fmt_2d(p, (c.lap[i] / 100) % 60); *p++ = '.'; fmt_2d(p, c.lap[i] % 100);
        gfx_text(20, 74 + i * 10, b, C_BLACK);
    }
    if (!c.nlap) gfx_text(20, 74, "Press Lap to record a split", C_DGRAY);
}
static u32 tm_remaining(void) {                                  /* ticks left */
    if (!c.tm_run) return c.tm_left;
    return (int)(c.tm_end - sys_ticks) > 0 ? c.tm_end - sys_ticks : 0;
}
static void draw_timer(void) {
    u32 left = tm_remaining();
    int up = c.tm_run && left == 0;
    if (up && ((sys_ticks / 40) & 1)) gfx_text_big(20, 28, "TIME UP!", C_RED, 2); else big_time(20, 28, (left + 99) / 100 * 100, 0);
    gfx_button(20, 52, 42, 14, "+1m", 0); gfx_button(64, 52, 42, 14, "-1m", 0); gfx_button(108, 52, 42, 14, "+10s", 0); gfx_button(152, 52, 42, 14, "-10s", 0);
    gfx_button(20, 70, 70, 14, c.tm_run ? "Pause" : "Start", c.tm_run); gfx_button(94, 70, 50, 14, "Reset", 0);
    gfx_text(20, 92, c.tm_run ? (left ? "Counting down..." : "Press Reset to stop") : "Set the time, then Start", C_DGRAY);
    gfx_text(20, 104, "Beeps through the PC speaker", C_DGRAY);
}
static void draw(Window *w) {
    (void)w;
    static const char *const tn[4] = { "Clock", "Calendar", "Stopwatch", "Timer" };
    static const int tw[4] = { 54, 70, 78, 54 };
    int x = 3;
    for (int i = 0; i < 4; i++) { gfx_button(x, 3, tw[i], 13, tn[i], c.tab == i); x += tw[i] + 2; }
    switch (c.tab) { case T_CLOCK: draw_clock(); break; case T_CAL: draw_cal(); break; case T_SW: draw_sw(); break; default: draw_timer(); }
}
static void tick(Window *w) {
    (void)w;
    if (c.tm_run && tm_remaining() == 0) {                       /* ring: 3 beeps per second, 10 seconds */
        if ((int)(sys_ticks - c.tm_next) >= 0 && c.tm_rings < 30) { spk_beep(c.tm_rings % 3 == 2 ? 1320 : 880, 120); c.tm_rings++; c.tm_next = sys_ticks + 33; }
    }
}
static void cal_step(int dm) { c.cm += dm; if (c.cm < 1) { c.cm = 12; c.cy--; } if (c.cm > 12) { c.cm = 1; c.cy++; } if (c.cy < 2000) c.cy = 2000; if (c.cy > 2099) c.cy = 2099; }
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b;
    if (t != MOUSE_DOWN) return;
    static const int tw[4] = { 54, 70, 78, 54 };
    int bx = 3;
    for (int i = 0; i < 4; i++) { if (ui_in(x, y, bx, 3, tw[i], 13)) { c.tab = i; return; } bx += tw[i] + 2; }
    if (c.tab == T_CAL) {
        if (ui_in(x, y, 3, 19, 22, 13)) cal_step(-1);
        else if (ui_in(x, y, 27, 19, 22, 13)) cal_step(1);
        else if (ui_in(x, y, 51, 19, 46, 13)) { rtc_date(&c.cy, &c.cm, &c.sel_d); c.sel_y = c.cy; c.sel_m = c.cm; }
        else {
            int first = (dow(c.cy, c.cm, 1) + 6) % 7;
            for (int dd = 1; dd <= dim(c.cy, c.cm); dd++) { int cell = first + dd - 1; if (ui_in(x, y, 10 + (cell % 7) * 28, 48 + (cell / 7) * 16, 26, 14)) { c.sel_d = dd; c.sel_m = c.cm; c.sel_y = c.cy; } }
        }
    } else if (c.tab == T_SW) {
        if (ui_in(x, y, 20, 52, 56, 14)) { if (c.sw_run) { c.sw_acc += sys_ticks - c.sw_start; c.sw_run = 0; } else { c.sw_start = sys_ticks; c.sw_run = 1; } }
        else if (ui_in(x, y, 80, 52, 40, 14)) { if (c.nlap < 8 && (c.sw_run || c.sw_acc)) c.lap[c.nlap++] = sw_now(); }
        else if (ui_in(x, y, 124, 52, 50, 14)) { c.sw_run = 0; c.sw_acc = 0; c.nlap = 0; }
    } else if (c.tab == T_TIMER) {
        int adj = 0;
        if (ui_in(x, y, 20, 52, 42, 14)) adj = 60; else if (ui_in(x, y, 64, 52, 42, 14)) adj = -60;
        else if (ui_in(x, y, 108, 52, 42, 14)) adj = 10; else if (ui_in(x, y, 152, 52, 42, 14)) adj = -10;
        if (adj && !c.tm_run) { int v = (int)(c.tm_set) + adj; if (v < 0) v = 0; if (v > 5999) v = 5999; c.tm_set = v; c.tm_left = (u32)v * 100; c.tm_rings = 0; }
        if (ui_in(x, y, 20, 70, 70, 14)) {
            if (c.tm_run) { c.tm_left = tm_remaining(); c.tm_run = 0; }
            else if (c.tm_left) { c.tm_end = sys_ticks + c.tm_left; c.tm_run = 1; c.tm_rings = 0; c.tm_next = c.tm_end; }
        } else if (ui_in(x, y, 94, 70, 50, 14)) { c.tm_run = 0; c.tm_left = (u32)c.tm_set * 100; c.tm_rings = 99; spk_off(); }
    }
}
static void key(Window *w, int k) { if (k == KEY_ESC) win_close(w); else if (k == '1') c.tab = T_CLOCK; else if (k == '2') c.tab = T_CAL; else if (k == '3') c.tab = T_SW; else if (k == '4') c.tab = T_TIMER; }
void clock_launch(void) {
    Window *w = win_find(APP_CLOCK);
    if (w) { win_focus(w); return; }
    w = win_create("Clock", APP_CLOCK, 10, 4, 300, 166, app_mem_kb(sizeof c));
    if (!w) return;
    memset(&c, 0, sizeof c);
    rtc_date(&c.cy, &c.cm, &c.sel_d); c.sel_y = c.cy; c.sel_m = c.cm; c.tm_set = 300; c.tm_left = 30000; c.tm_rings = 99;
    w->draw = draw; w->mouse = mouse; w->key = key; w->tick = tick;
}
