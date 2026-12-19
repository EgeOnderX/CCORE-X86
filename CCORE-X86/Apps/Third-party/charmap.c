/* CCORE v1.1 - Apps/Third-party/charmap.c : Character Map. Every character of the 8x8 system font (32..255) with its code in decimal / hex / binary. */
#include "../../System/DWM.h"
static int sel = 65;
static void draw(Window *w) {
    (void)w; char b[24], *p;
    for (int c = 32; c < 128; c++) {
        int x = 4 + (c % 16) * 11, y = 4 + (c / 16 - 2) * 11;
        gfx_rect(x, y, 10, 10, c == sel ? C_BLUE : C_WHITE); gfx_frame(x, y, 10, 10, C_DGRAY);
        gfx_char(x + 1, y + 1, c, c == sel ? C_WHITE : C_BLACK);
    }
    gfx_sunken(190, 4, 50, 50, C_WHITE);
    gfx_char(211, 25, sel, C_BLACK); gfx_char(212, 25, sel, C_BLACK);
    p = fmt_str(b, "Dec "); fmt_u(p, sel); gfx_text(190, 62, b, C_BLACK);
    p = fmt_str(b, "Hex "); p = fmt_hex(p, sel, 2); *p = 0; gfx_text(190, 74, b, C_BLACK);
    for (int i = 0; i < 8; i++) b[i] = (sel >> (7 - i)) & 1 ? '1' : '0';
    b[8] = 0; gfx_text(190, 86, b, C_BLUE);
    gfx_text(190, 100, "Click or", C_DGRAY); gfx_text(190, 110, "arrows", C_DGRAY);
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b; if (t != MOUSE_DOWN) return;
    int c = ((y - 4) / 11 + 2) * 16 + (x - 4) / 11; if (x >= 4 && y >= 4 && x < 180 && c >= 32 && c < 128) sel = c;
}
static void key(Window *w, int k) {
    if (k == KEY_ESC) win_close(w);
    else if (k == KEY_LEFT && sel > 32) sel--; else if (k == KEY_RIGHT && sel < 127) sel++;
    else if (k == KEY_UP && sel >= 48) sel -= 16; else if (k == KEY_DOWN && sel <= 111) sel += 16;
}
void charmap_launch(void) {
    Window *w = win_find(APP_THIRD + 5);
    if (w) { win_focus(w); return; }
    w = win_create("Character Map", APP_THIRD + 5, 40, 8, 252, 124, app_mem_kb(0));
    if (!w) return;
    w->draw = draw; w->mouse = mouse; w->key = key;
}
TP_APP("Character Map", TP_PROGRAMS, charmap_launch);
