/* CCORE v1.1 - Apps/Third-party/snake.c : Snake. Arrow keys / WASD, P pause, Enter new game, Esc quit. */
#include "../../System/DWM.h"
#define GW 24
#define GH 16
#define CS 7
static struct { u8 x[GW * GH], y[GW * GH]; int len, dir, nd, fx, fy, score, best, over, pause; u32 last, seed; } g;
static int rnd(int n) { g.seed = g.seed * 1664525u + 1013904223u; return (g.seed >> 16) % n; }
static void food(void) { for (;;) { g.fx = rnd(GW); g.fy = rnd(GH); int ok = 1; for (int i = 0; i < g.len; i++) if (g.x[i] == g.fx && g.y[i] == g.fy) ok = 0; if (ok) return; } }
static void newgame(void) {
    int best = g.best; u32 s = g.seed; memset(&g, 0, sizeof g); g.best = best; g.seed = s ^ sys_ticks;
    g.len = 3; for (int i = 0; i < 3; i++) { g.x[i] = 10 - i; g.y[i] = 8; }
    g.dir = g.nd = 1; food(); g.last = sys_ticks;
}
static void tick(Window *w) {
    (void)w;
    if (g.over || g.pause || sys_ticks - g.last < (u32)(14 - (g.score > 80 ? 8 : g.score / 10))) return;
    g.last = sys_ticks; g.dir = g.nd;
    static const int dx[4] = { 0, 1, 0, -1 }, dy[4] = { -1, 0, 1, 0 };
    int nx = g.x[0] + dx[g.dir], ny = g.y[0] + dy[g.dir];
    if (nx < 0 || ny < 0 || nx >= GW || ny >= GH) { g.over = 1; return; }
    for (int i = 0; i < g.len - 1; i++) if (g.x[i] == nx && g.y[i] == ny) { g.over = 1; return; }
    int eat = nx == g.fx && ny == g.fy;
    if (eat) g.len++;
    for (int i = g.len - 1; i > 0; i--) { g.x[i] = g.x[i - 1]; g.y[i] = g.y[i - 1]; }
    g.x[0] = nx; g.y[0] = ny;
    if (eat) { g.score += 10; if (g.score > g.best) g.best = g.score; food(); spk_beep(660, 30); }
}
static void draw(Window *w) {
    (void)w; char b[24], *p;
    gfx_rect(0, 0, GW * CS + 4, GH * CS + 4, C_BLACK); gfx_frame(0, 0, GW * CS + 4, GH * CS + 4, C_DGRAY);
    gfx_rect(2 + g.fx * CS + 1, 2 + g.fy * CS + 1, CS - 2, CS - 2, C_RED);
    for (int i = 0; i < g.len; i++) gfx_rect(2 + g.x[i] * CS, 2 + g.y[i] * CS, CS - 1, CS - 1, i ? C_GREEN : C_LGREEN);
    p = fmt_str(b, "Score "); p = fmt_u(p, g.score); p = fmt_str(p, "  Best "); fmt_u(p, g.best); gfx_text(2, GH * CS + 8, b, C_BLACK);
    if (g.over) gfx_text(30, 50, "GAME OVER - Enter", C_YELLOW); else if (g.pause) gfx_text(60, 50, "PAUSED", C_YELLOW);
}
static void key(Window *w, int k) {
    if (k == KEY_ESC) { win_close(w); return; }
    if (k == KEY_ENTER) { newgame(); return; }
    if (k == 'p' || k == 'P') { g.pause = !g.pause; return; }
    int d = (k == KEY_UP || k == 'w') ? 0 : (k == KEY_RIGHT || k == 'd') ? 1 : (k == KEY_DOWN || k == 's') ? 2 : (k == KEY_LEFT || k == 'a') ? 3 : -1;
    if (d >= 0 && (d + 2) % 4 != g.dir) g.nd = d;
}
void snake_launch(void) {
    Window *w = win_find(APP_THIRD + 1);
    if (w) { win_focus(w); return; }
    w = win_create("Snake", APP_THIRD + 1, 60, 6, GW * CS + 4, GH * CS + 18, app_mem_kb(sizeof g));
    if (!w) return;
    newgame(); w->draw = draw; w->key = key; w->tick = tick;
}
TP_APP("Snake", TP_GAMES, snake_launch);
