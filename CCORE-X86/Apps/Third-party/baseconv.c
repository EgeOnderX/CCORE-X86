/* CCORE v1.1 - Apps/Third-party/baseconv.c : Base Converter. Type a number in decimal, hex, binary or octal; see it in all four (32-bit). */
#include "../../System/DWM.h"
static const char *const names[] = { "Dec", "Hex", "Bin", "Oct" };
static const int bases[] = { 10, 16, 2, 8 };
static struct { int sel; char in[34]; } s;
static u32 value(void) { u32 v = 0; for (int i = 0; s.in[i]; i++) { int d = s.in[i] <= '9' ? s.in[i] - '0' : (s.in[i] | 32) - 'a' + 10; v = v * bases[s.sel] + d; } return v; }
static char *conv(char *o, u32 v, int base, int group) {
    char t[34]; int n = 0; do { int d = v % base; t[n++] = d < 10 ? '0' + d : 'A' + d - 10; v /= base; } while (v);
    while (group && n % group) t[n++] = '0';
    for (int i = n - 1; i >= 0; i--) { *o++ = t[i]; if (group && i && i % group == 0) *o++ = ' '; }
    *o = 0; return o;
}
static void draw(Window *w) {
    (void)w; char b[48]; u32 v = value();
    for (int i = 0; i < 4; i++) gfx_button(4 + i * 54, 4, 50, 14, names[i], s.sel == i);
    gfx_text(8, 26, "Input:", C_BLACK); gfx_sunken(56, 23, 156, 12, C_WHITE); gfx_text_n(59, 25, s.in, C_BLACK, 19);
    gfx_text(8, 44, "Dec", C_BLUE); conv(b, v, 10, 0); gfx_text(48, 44, b, C_BLACK);
    gfx_text(8, 56, "Hex", C_BLUE); conv(b, v, 16, 0); gfx_text(48, 56, b, C_BLACK);
    gfx_text(8, 68, "Oct", C_BLUE); conv(b, v, 8, 0); gfx_text(48, 68, b, C_BLACK);
    gfx_text(8, 80, "Bin", C_BLUE); conv(b, v, 2, 4); gfx_text_n(48, 80, b, C_BLACK, 20); if (strlen(b) > 20) gfx_text_n(48, 90, b + 20, C_BLACK, 20);
    if (v >= 32 && v < 127) { b[0] = v; b[1] = 0; gfx_text(8, 106, "Char", C_BLUE); gfx_char(48, 106, v, C_BLACK); }
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b; if (t != MOUSE_DOWN) return;
    for (int i = 0; i < 4; i++) if (ui_in(x, y, 4 + i * 54, 4, 50, 14)) { u32 v = value(); s.sel = i; conv(s.in, v, bases[i], 0); }
}
static void key(Window *w, int k) {
    int l = strlen(s.in);
    if (k == KEY_ESC) win_close(w);
    else if (k == KEY_BS) { if (l) s.in[l - 1] = 0; }
    else {
        int d = (k >= '0' && k <= '9') ? k - '0' : ((k | 32) >= 'a' && (k | 32) <= 'f') ? (k | 32) - 'a' + 10 : 99;
        if (d < bases[s.sel] && l < 32 && !(s.sel == 0 && l >= 10)) { s.in[l] = k; s.in[l + 1] = 0; }
    }
}
void baseconv_launch(void) {
    Window *w = win_find(APP_THIRD + 7);
    if (w) { win_focus(w); return; }
    w = win_create("Base Converter", APP_THIRD + 7, 30, 8, 224, 124, app_mem_kb(sizeof s));
    if (!w) return;
    memset(&s, 0, sizeof s); strcpy(s.in, "255");
    w->draw = draw; w->mouse = mouse; w->key = key;
}
TP_APP("Base Converter", TP_PROGRAMS, baseconv_launch);
