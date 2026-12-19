/* CCORE v1.1 - Apps/Third-party/g2048.c : 2048. Arrow keys / WASD or the mouse (click left/right/top/bottom part of the board); Enter = new game. */
#include "../../System/DWM.h"
static struct { u16 t[4][4]; int score, best, over; u32 seed; } g;
static int rnd(int n) { g.seed = g.seed * 1664525u + 1013904223u; return (g.seed >> 16) % n; }
static void spawn(void) { int e[16], n = 0; for (int i = 0; i < 16; i++) if (!g.t[i / 4][i % 4]) e[n++] = i; if (n) { int i = e[rnd(n)]; g.t[i / 4][i % 4] = rnd(10) ? 2 : 4; } }
static void newgame(void) { int b = g.best; u32 s = g.seed; memset(&g, 0, sizeof g); g.best = b; g.seed = s ^ sys_ticks; spawn(); spawn(); }
static int slide(int d) {                                  /* d: 0 up 1 right 2 down 3 left; returns 1 if something moved */
    int moved = 0;
    for (int l = 0; l < 4; l++) {
        u16 v[4]; int n = 0;
        for (int i = 0; i < 4; i++) { int r = d & 1 ? l : (d == 0 ? i : 3 - i), c = d & 1 ? (d == 1 ? 3 - i : i) : l; if (g.t[r][c]) v[n++] = g.t[r][c]; }
        u16 o[4] = { 0, 0, 0, 0 }; int m = 0;
        for (int i = 0; i < n; i++) { if (i + 1 < n && v[i] == v[i + 1]) { o[m++] = v[i] * 2; g.score += v[i] * 2; i++; } else o[m++] = v[i]; }
        for (int i = 0; i < 4; i++) { int r = d & 1 ? l : (d == 0 ? i : 3 - i), c = d & 1 ? (d == 1 ? 3 - i : i) : l; if (g.t[r][c] != o[i]) moved = 1; g.t[r][c] = o[i]; }
    }
    return moved;
}
static void move(int d) {
    if (g.over || !slide(d)) return;
    spawn(); if (g.score > g.best) g.best = g.score;
    int can = 0; for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) if (!g.t[r][c] || (c < 3 && g.t[r][c] == g.t[r][c + 1]) || (r < 3 && g.t[r][c] == g.t[r + 1][c])) can = 1;
    if (!can) g.over = 1;
}
static void draw(Window *w) {
    (void)w; char b[24], *p;
    static const u8 col[] = { C_LGRAY, C_WHITE, C_YELLOW, C_LRED, C_LMAGENTA, C_LBLUE, C_LCYAN, C_LGREEN, C_GREEN, C_CYAN, C_MAGENTA, C_RED };
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) {
        int v = g.t[r][c], k = 0; while (v > 1) { v >>= 1; k++; }
        int x = 4 + c * 34, y = 4 + r * 34; gfx_rect(x, y, 32, 32, col[k > 11 ? 11 : k]); gfx_frame(x, y, 32, 32, C_DGRAY);
        if (g.t[r][c]) { fmt_u(b, g.t[r][c]); gfx_text(x + 16 - strlen(b) * 4, y + 12, b, C_BLACK); }
    }
    p = fmt_str(b, "Score "); p = fmt_u(p, g.score); gfx_text(4, 144, b, C_BLACK);
    p = fmt_str(b, "Best "); fmt_u(p, g.best); gfx_text(4, 154, b, C_BLUE);
    gfx_text(68, 154, g.over ? "No moves!" : "Enter=new", g.over ? C_RED : C_DGRAY);
}
static void key(Window *w, int k) {
    if (k == KEY_ESC) win_close(w); else if (k == KEY_ENTER) newgame();
    else if (k == KEY_UP || k == 'w') move(0); else if (k == KEY_RIGHT || k == 'd') move(1);
    else if (k == KEY_DOWN || k == 's') move(2); else if (k == KEY_LEFT || k == 'a') move(3);
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b; if (t != MOUSE_DOWN || x < 0 || y < 0 || x > 140 || y > 140) return;
    int dx = x - 70, dy = y - 70; if ((dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy)) move(dx > 0 ? 1 : 3); else move(dy > 0 ? 2 : 0);
}
void g2048_launch(void) {
    Window *w = win_find(APP_THIRD + 2);
    if (w) { win_focus(w); return; }
    w = win_create("2048", APP_THIRD + 2, 90, 6, 144, 166, app_mem_kb(sizeof g));
    if (!w) return;
    newgame(); w->draw = draw; w->key = key; w->mouse = mouse;
}
TP_APP("2048", TP_GAMES, g2048_launch);
