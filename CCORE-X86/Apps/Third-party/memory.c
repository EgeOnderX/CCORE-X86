/* CCORE v1.1 - Apps/Third-party/memory.c : Memory Match. Find the 8 pairs of symbols with as few tries as possible. */
#include "../../System/DWM.h"
static struct { u8 card[16], up[16], done[16]; int first, second, tries, pairs; u32 flip_at, seed; } g;
static int rnd(int n) { g.seed = g.seed * 1664525u + 1013904223u; return (g.seed >> 16) % n; }
static void newgame(void) {
    u32 s = g.seed; memset(&g, 0, sizeof g); g.seed = s ^ sys_ticks; g.first = g.second = -1;
    for (int i = 0; i < 16; i++) g.card[i] = i / 2;
    for (int i = 15; i > 0; i--) { int j = rnd(i + 1), t = g.card[i]; g.card[i] = g.card[j]; g.card[j] = t; }
}
static void pick(int i) {
    if (i < 0 || i > 15 || g.up[i] || g.done[i] || g.second >= 0) return;
    g.up[i] = 1; spk_beep(500 + g.card[i] * 60, 30);
    if (g.first < 0) { g.first = i; return; }
    g.second = i; g.tries++; g.flip_at = sys_ticks + 70;
}
static void tick(Window *w) {
    (void)w;
    if (g.second < 0 || sys_ticks < g.flip_at) return;
    if (g.card[g.first] == g.card[g.second]) { g.done[g.first] = g.done[g.second] = 1; g.pairs++; }
    g.up[g.first] = g.up[g.second] = 0; g.first = g.second = -1;
}
static void draw(Window *w) {
    (void)w; char b[28], *p;
    static const u8 col[8] = { C_RED, C_BLUE, C_GREEN, C_YELLOW, C_MAGENTA, C_CYAN, C_LRED, C_BLACK };
    for (int i = 0; i < 16; i++) {
        int x = 4 + (i % 4) * 36, y = 4 + (i / 4) * 30;
        if (g.up[i] || g.done[i]) {
            gfx_rect(x, y, 34, 28, g.done[i] ? C_LGRAY : C_WHITE); gfx_frame(x, y, 34, 28, C_DGRAY);
            int c = g.card[i], px = x + 11, py = y + 7;
            if (c < 4) gfx_rect(px, py, 12, 14, col[c]); else if (c < 6) { for (int r = 0; r < 14; r++) gfx_hline(px + 6 - r / 2, py + r, r + 1, col[c]); } else { gfx_frame(px, py, 12, 14, col[c]); gfx_frame(px + 3, py + 3, 6, 8, col[c]); }
        } else { gfx_rect(x, y, 34, 28, C_BLUE); gfx_frame(x, y, 34, 28, C_LBLUE); }
    }
    p = fmt_str(b, "Tries "); p = fmt_u(p, g.tries); p = fmt_str(p, "  Pairs "); p = fmt_u(p, g.pairs); fmt_str(p, "/8"); gfx_text(4, 128, b, C_BLACK);
    gfx_button(4, 142, 60, 14, "New", 0);
    if (g.pairs == 8) gfx_text(70, 145, "You win!", C_GREEN);
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b; if (t != MOUSE_DOWN) return;
    if (ui_in(x, y, 4, 142, 60, 14)) { newgame(); return; }
    if (x >= 4 && y >= 4 && x < 148 && y < 124) pick(((y - 4) / 30) * 4 + (x - 4) / 36);
}
static void key(Window *w, int k) { if (k == KEY_ESC) win_close(w); else if (k == KEY_ENTER) newgame(); }
void memory_launch(void) {
    Window *w = win_find(APP_THIRD + 3);
    if (w) { win_focus(w); return; }
    w = win_create("Memory Match", APP_THIRD + 3, 80, 6, 152, 160, app_mem_kb(sizeof g));
    if (!w) return;
    newgame(); w->draw = draw; w->mouse = mouse; w->key = key; w->tick = tick;
}
TP_APP("Memory Match", TP_GAMES, memory_launch);
