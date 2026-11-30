/* CCORE v1.0 - games/minesweeper.c : Minesweeper (Easy 9x9 / Medium 12x12 / Hard 16x12)
 *   left click  : open a cell (first click is always safe)     right click : flag / unflag
 *   left click on an opened number whose flags match it : open all its neighbours (chord)
 *   face button / F2 : new game      Esc : close                                                          */
#include "../../System/DWM.h"

#define CELL 11
#define MAXW 16
#define MAXH 12
enum { F_MINE = 1, F_OPEN = 2, F_FLAG = 4 };
enum { S_READY, S_PLAY, S_WON, S_LOST };
static const struct { int w, h, m; const char *name; } lv[3] = { { 9, 9, 10, "Easy" }, { 12, 12, 24, "Medium" }, { 16, 12, 35, "Hard" } };
static struct { u8 c[MAXH][MAXW]; int level, w, h, mines, state, opened, flags, boom; u32 t0, tend, seed; } g;
static const u8 ncol[9] = { 0, C_BLUE, C_GREEN, C_RED, C_MAGENTA, C_BROWN, C_CYAN, C_BLACK, C_DGRAY };

static u32 rnd(void) { g.seed = g.seed * 1664525u + 1013904223u; return g.seed >> 8; }
static int inb_(int r, int c) { return r >= 0 && r < g.h && c >= 0 && c < g.w; }
static int near_mines(int r, int c) {
    int n = 0;
    for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++)
        if ((dr || dc) && inb_(r + dr, c + dc) && (g.c[r + dr][c + dc] & F_MINE)) n++;
    return n;
}
static int near_flags(int r, int c) {
    int n = 0;
    for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++)
        if ((dr || dc) && inb_(r + dr, c + dc) && (g.c[r + dr][c + dc] & F_FLAG)) n++;
    return n;
}
static void reset(int level) {
    u32 sd = g.seed ^ sys_ticks;
    memset(&g, 0, sizeof g);
    g.seed = sd * 2654435761u + 12345u; g.level = level; g.w = lv[level].w; g.h = lv[level].h; g.mines = lv[level].m; g.state = S_READY; g.boom = -1;
}
static void place_mines(int sr, int sc) {                           /* never on or next to the first click */
    int placed = 0;
    while (placed < g.mines) {
        int r = rnd() % g.h, c = rnd() % g.w;
        if (g.c[r][c] & F_MINE) continue;
        if (r >= sr - 1 && r <= sr + 1 && c >= sc - 1 && c <= sc + 1) continue;
        g.c[r][c] |= F_MINE; placed++;
    }
}
static void lose(void) {
    g.state = S_LOST; g.tend = sys_ticks;
    for (int r = 0; r < g.h; r++) for (int c = 0; c < g.w; c++) if (g.c[r][c] & F_MINE) g.c[r][c] |= F_OPEN;
}
static void open_cell(int r, int c) {                               /* flood fill with an explicit stack */
    static int stk[MAXW * MAXH * 4]; int sp = 0;
    stk[sp++] = r * MAXW + c;
    while (sp) {
        int v = stk[--sp], rr = v / MAXW, cc = v % MAXW;
        u8 *p = &g.c[rr][cc];
        if (*p & (F_OPEN | F_FLAG)) continue;
        if (*p & F_MINE) { g.boom = v; lose(); return; }
        *p |= F_OPEN; g.opened++;
        if (near_mines(rr, cc) == 0)
            for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++)
                if ((dr || dc) && inb_(rr + dr, cc + dc) && !(g.c[rr + dr][cc + dc] & (F_OPEN | F_FLAG)) && sp < MAXW * MAXH * 4 - 1) stk[sp++] = (rr + dr) * MAXW + cc + dc;
    }
    if (g.state == S_PLAY && g.opened == g.w * g.h - g.mines) {     /* every safe cell is open */
        g.state = S_WON; g.tend = sys_ticks;
        for (int a = 0; a < g.h; a++) for (int b = 0; b < g.w; b++) if ((g.c[a][b] & F_MINE) && !(g.c[a][b] & F_FLAG)) { g.c[a][b] |= F_FLAG; g.flags++; }
    }
}
static int grid_x(void) { return (184 - g.w * CELL) / 2; }
static const int GY = 19;
static void led(int x, int v) {
    char b[8], t[8]; if (v < 0) v = 0; if (v > 999) v = 999;
    char *p = fmt_u(t, v); int l = (int)(p - t), i = 0;
    for (; i < 3 - l; i++) b[i] = '0';
    memcpy(b + i, t, l); b[3] = 0;
    gfx_rect(x, 3, 28, 12, C_BLACK); gfx_text(x + 2, 5, b, C_LRED);
}
static void draw(Window *w) {
    (void)w;
    int gx = grid_x();
    u32 el = (g.state == S_READY ? 0 : ((g.state == S_PLAY ? sys_ticks : g.tend) - g.t0)) / 100;
    led(4, g.mines - g.flags); led(184 - 4 - 28, (int)el);
    gfx_button(84, 2, 16, 14, g.state == S_WON ? "B)" : g.state == S_LOST ? ":(" : ":)", 0);
    gfx_sunken(gx - 2, GY - 2, g.w * CELL + 4, g.h * CELL + 4, C_LGRAY);
    for (int r = 0; r < g.h; r++)
        for (int c = 0; c < g.w; c++) {
            int x = gx + c * CELL, y = GY + r * CELL; u8 f = g.c[r][c];
            if (!(f & F_OPEN)) {
                gfx_bevel(x, y, CELL, CELL, 1);
                if (f & F_FLAG) {
                    if (g.state == S_LOST && !(f & F_MINE)) { gfx_text(x + 2, y + 2, "x", C_RED); continue; }
                    gfx_rect(x + 3, y + 2, 4, 3, C_RED); gfx_vline(x + 6, y + 2, 7, C_BLACK); gfx_hline(x + 3, y + 8, 6, C_BLACK);
                }
            } else {
                gfx_rect(x, y, CELL, CELL, (g.boom == r * MAXW + c) ? C_RED : C_LGRAY);
                gfx_hline(x, y, CELL, C_DGRAY); gfx_vline(x, y, CELL, C_DGRAY);
                if (f & F_MINE) { gfx_rect(x + 3, y + 3, 5, 5, C_BLACK); gfx_pixel(x + 4, y + 4, C_WHITE); }
                else { int n = near_mines(r, c); if (n) { char t[2] = { '0' + n, 0 }; gfx_text(x + 2, y + 2, t, ncol[n]); } }
            }
        }
    for (int i = 0; i < 3; i++) gfx_button(4 + i * 58, 154, i == 1 ? 56 : 44, 12, lv[i].name, g.level == i);
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w;
    if (t != MOUSE_DOWN) return;
    if (ui_in(x, y, 84, 2, 16, 14)) { reset(g.level); return; }
    for (int i = 0; i < 3; i++) if (ui_in(x, y, 4 + i * 58, 154, i == 1 ? 56 : 44, 12)) { reset(i); return; }
    int gx = grid_x();
    if (!ui_in(x, y, gx, GY, g.w * CELL, g.h * CELL) || g.state >= S_WON) return;
    int c = (x - gx) / CELL, r = (y - GY) / CELL;
    u8 *p = &g.c[r][c];
    if (b == BTN_R) {
        if (g.state == S_READY || (*p & F_OPEN)) return;
        if (*p & F_FLAG) { *p &= ~F_FLAG; g.flags--; } else { *p |= F_FLAG; g.flags++; }
        return;
    }
    if (g.state == S_READY) { place_mines(r, c); g.state = S_PLAY; g.t0 = sys_ticks; }
    if (*p & F_OPEN) {                                              /* chord */
        int n = near_mines(r, c);
        if (n && near_flags(r, c) == n)
            for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++)
                if ((dr || dc) && inb_(r + dr, c + dc) && g.state == S_PLAY) open_cell(r + dr, c + dc);
        return;
    }
    open_cell(r, c);
}
static void key(Window *w, int k) { if (k == KEY_F2) reset(g.level); else if (k == KEY_ESC) win_close(w); }
void minesweeper_launch(void) {
    Window *w = win_find(APP_MINES);
    if (w) { win_focus(w); return; }
    w = win_create("Minesweeper", APP_MINES, 60, 2, 184, 166, app_mem_kb(sizeof g));
    if (!w) return;
    g.seed = sys_ticks; reset(0);
    w->draw = draw; w->mouse = mouse; w->key = key;
}
