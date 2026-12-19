/* CCORE v1.1 - Apps/Third-party/pong.c : Pong against the computer. Drag the mouse or use Up/Down / W/S. First to 7 wins. Enter = restart. */
#include "../../System/DWM.h"
#define W_ 200
#define H_ 120
static struct { int px, ay, bx, by, vx, vy, ps, as, my; u32 last; } g;
static void serve(int dir) { g.bx = W_ / 2 * 16; g.by = H_ / 2 * 16; g.vx = 22 * dir; g.vy = (sys_ticks & 1 ? 12 : -12); }
static void newgame(void) { memset(&g, 0, sizeof g); g.px = g.ay = H_ / 2 - 12; serve(1); g.last = sys_ticks; }
static void tick(Window *w) {
    (void)w;
    if (g.ps >= 7 || g.as >= 7 || sys_ticks - g.last < 2) return;
    g.last = sys_ticks;
    g.bx += g.vx; g.by += g.vy;
    int x = g.bx / 16, y = g.by / 16;
    if (y < 2 || y > H_ - 4) { g.vy = -g.vy; g.by += g.vy; }
    if (g.vx < 0 && x <= 10 && x >= 4 && y >= g.px - 2 && y <= g.px + 26) { g.vx = -g.vx + 1; g.vy += (y - g.px - 12); spk_beep(440, 20); }
    if (g.vx > 0 && x >= W_ - 14 && x <= W_ - 6 && y >= g.ay - 2 && y <= g.ay + 26) { g.vx = -g.vx - 1; g.vy += (y - g.ay - 12); spk_beep(330, 20); }
    if (g.vy > 40) g.vy = 40;
    if (g.vy < -40) g.vy = -40;
    if (x < 0) { g.as++; serve(1); spk_beep(180, 80); } else if (x > W_) { g.ps++; serve(-1); spk_beep(880, 80); }
    int c = g.ay + 12; if (g.vx > 0) { if (y > c + 3 && g.ay < H_ - 26) g.ay++; else if (y < c - 3 && g.ay > 0) g.ay--; }
}
static void draw(Window *w) {
    (void)w; char b[8];
    gfx_rect(0, 0, W_, H_, C_BLACK); for (int y = 0; y < H_; y += 8) gfx_vline(W_ / 2, y, 4, C_DGRAY);
    gfx_rect(6, g.px, 4, 24, C_LGREEN); gfx_rect(W_ - 10, g.ay, 4, 24, C_LRED); gfx_rect(g.bx / 16 - 2, g.by / 16 - 2, 5, 5, C_WHITE);
    fmt_u(b, g.ps); gfx_text(W_ / 2 - 24, 4, b, C_LGREEN); fmt_u(b, g.as); gfx_text(W_ / 2 + 16, 4, b, C_LRED);
    if (g.ps >= 7 || g.as >= 7) gfx_text(36, 52, g.ps >= 7 ? "YOU WIN - Enter" : "CPU WINS - Enter", C_YELLOW);
    gfx_text(2, H_ + 4, "Drag mouse or W/S, Enter", C_BLACK);
}
static void mouse(Window *w, int t, int x, int y, int b) { (void)w; (void)x; (void)b; (void)t; g.px = y < 12 ? 0 : y > H_ - 12 ? H_ - 24 : y - 12; }
static void key(Window *w, int k) {
    if (k == KEY_ESC) win_close(w); else if (k == KEY_ENTER) newgame();
    else if ((k == KEY_UP || k == 'w') && g.px > 0) g.px -= 6; else if ((k == KEY_DOWN || k == 's') && g.px < H_ - 24) g.px += 6;
    if (g.px < 0) g.px = 0;
    if (g.px > H_ - 24) g.px = H_ - 24;
}
void pong_launch(void) {
    Window *w = win_find(APP_THIRD + 4);
    if (w) { win_focus(w); return; }
    w = win_create("Pong", APP_THIRD + 4, 50, 8, W_, H_ + 14, app_mem_kb(sizeof g));
    if (!w) return;
    newgame(); w->draw = draw; w->mouse = mouse; w->key = key; w->tick = tick;
}
TP_APP("Pong", TP_GAMES, pong_launch);
