/* CCORE v1.0 - games/reversi.c : Reversi (Othello) against the computer
 *   You play black and move first. Click a square to place a disc: every white disc between it and another
 *   black disc in a straight line is flipped. Yellow dots (Hint button) show your legal moves.
 *   A player with no legal move passes; the game ends when nobody can move. F2 : new game, Esc : close.  */
#include "../../System/DWM.h"

#define CS 16
#define BX 4
#define BY 12
enum { EMPTY, BLACK, WHITE };
static struct { u8 b[8][8]; int turn, over, hint; u32 ai_at; char msg[22]; } g;
static const int dr[8] = { -1, -1, -1, 0, 0, 1, 1, 1 }, dc[8] = { -1, 0, 1, -1, 1, -1, 0, 1 };
static const int wt[8][8] = {
    { 100, -20, 10,  5,  5, 10, -20, 100 }, { -20, -50, -2, -2, -2, -2, -50, -20 }, {  10,  -2, -1, -1, -1, -1,  -2,  10 }, {   5,  -2, -1, -1, -1, -1,  -2,   5 },
    {   5,  -2, -1, -1, -1, -1,  -2,   5 }, {  10,  -2, -1, -1, -1, -1,  -2,  10 }, { -20, -50, -2, -2, -2, -2, -50, -20 }, { 100, -20, 10,  5,  5, 10, -20, 100 } };
static const int hw[13] = { 2, 4, 5, 5, 6, 6, 6, 6, 6, 5, 5, 4, 2 };      /* half-widths of a 13px disc, row by row */

static int flips(int pl, int r, int c, int apply) {                       /* number of discs a move would flip (0 = illegal) */
    if (g.b[r][c] != EMPTY) return 0;
    int total = 0, op = pl == BLACK ? WHITE : BLACK;
    for (int d = 0; d < 8; d++) {
        int rr = r + dr[d], cc = c + dc[d], n = 0;
        while (rr >= 0 && rr < 8 && cc >= 0 && cc < 8 && g.b[rr][cc] == op) { rr += dr[d]; cc += dc[d]; n++; }
        if (n && rr >= 0 && rr < 8 && cc >= 0 && cc < 8 && g.b[rr][cc] == pl) {
            total += n;
            if (apply) for (int k = 1; k <= n; k++) g.b[r + dr[d] * k][c + dc[d] * k] = pl;
        }
    }
    if (apply && total) g.b[r][c] = pl;
    return total;
}
static int has_move(int pl) { for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) if (flips(pl, r, c, 0)) return 1; return 0; }
static int count(int pl) { int n = 0; for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) if (g.b[r][c] == pl) n++; return n; }
static void newgame(void) {
    memset(&g, 0, sizeof g);
    g.b[3][3] = WHITE; g.b[4][4] = WHITE; g.b[3][4] = BLACK; g.b[4][3] = BLACK; g.turn = BLACK;
    strcpy(g.msg, "Your move (black)");
}
static void after_move(int mover) {                                       /* decide who plays next, handle passes and the end */
    int next = mover == BLACK ? WHITE : BLACK;
    if (has_move(next)) { g.turn = next; strcpy(g.msg, next == BLACK ? "Your move (black)" : "Computer thinks..."); }
    else if (has_move(mover)) { g.turn = mover; strcpy(g.msg, next == BLACK ? "You pass - no move" : "Computer passes"); }
    else {
        g.over = 1; g.turn = 0;
        int b = count(BLACK), w = count(WHITE);
        strcpy(g.msg, b > w ? "You win!" : w > b ? "Computer wins" : "Draw");
    }
    if (g.turn == WHITE) g.ai_at = sys_ticks + 50;
}
static void ai_move(void) {
    int br = -1, bc = -1, best = -100000;
    for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
        int f = flips(WHITE, r, c, 0);
        if (!f) continue;
        int sc = wt[r][c] * 3 + f;
        if (sc > best) { best = sc; br = r; bc = c; }
    }
    if (br >= 0) { flips(WHITE, br, bc, 1); after_move(WHITE); }
}
static void disc(int cx, int cy, int pl) {
    for (int j = 0; j < 13; j++) {
        int h = hw[j];
        gfx_hline(cx - h, cy - 6 + j, 2 * h + 1, pl == BLACK ? C_BLACK : C_WHITE);
        if (pl == WHITE) { gfx_pixel(cx - h, cy - 6 + j, C_DGRAY); gfx_pixel(cx + h, cy - 6 + j, C_DGRAY); }
    }
}
static void draw(Window *w) {
    (void)w;
    char b[16], *p;
    p = fmt_str(b, "You "); fmt_u(p, count(BLACK)); gfx_text(BX, 2, b, C_BLACK);
    p = fmt_str(b, "CPU "); fmt_u(p, count(WHITE)); gfx_text(BX + 128 - 6 * 8, 2, b, C_BLACK);
    gfx_rect(BX - 1, BY - 1, 8 * CS + 2, 8 * CS + 2, C_BLACK);
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++) {
            int x = BX + c * CS, y = BY + r * CS;
            gfx_rect(x, y, CS, CS, C_GREEN);
            gfx_hline(x, y, CS, C_BLACK); gfx_vline(x, y, CS, C_BLACK);
            if (g.b[r][c]) disc(x + CS / 2, y + CS / 2, g.b[r][c]);
            else if (g.hint && g.turn == BLACK && flips(BLACK, r, c, 0)) gfx_rect(x + 6, y + 6, 4, 4, C_YELLOW);
        }
    gfx_text_n(BX, BY + 8 * CS + 3, g.msg, g.over ? C_RED : C_BLUE, 16);
    gfx_button(BX, BY + 8 * CS + 12, 40, 13, "New", 0); gfx_button(BX + 44, BY + 8 * CS + 12, 44, 13, "Hint", g.hint);
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b;
    if (t != MOUSE_DOWN) return;
    if (ui_in(x, y, BX, BY + 8 * CS + 12, 40, 13)) { newgame(); return; }
    if (ui_in(x, y, BX + 44, BY + 8 * CS + 12, 44, 13)) { g.hint = !g.hint; return; }
    if (g.over || g.turn != BLACK || !ui_in(x, y, BX, BY, 8 * CS, 8 * CS)) return;
    int c = (x - BX) / CS, r = (y - BY) / CS;
    if (flips(BLACK, r, c, 1)) after_move(BLACK);
    else strcpy(g.msg, "Not a legal move");
}
static void key(Window *w, int k) { if (k == KEY_F2) newgame(); else if (k == KEY_ESC) win_close(w); }
static void tick(Window *w) { (void)w; if (!g.over && g.turn == WHITE && sys_ticks >= g.ai_at) ai_move(); }
void reversi_launch(void) {
    Window *w = win_find(APP_REVERSI);
    if (w) { win_focus(w); return; }
    w = win_create("Reversi", APP_REVERSI, 90, 4, 136, 166, app_mem_kb(sizeof g));
    if (!w) return;
    newgame();
    w->draw = draw; w->mouse = mouse; w->key = key; w->tick = tick;
}
