/* CCORE v1.0 - notepad.c : text editor with ATA-backed Save / Load
 *
 *  Editing   : selection (Shift+arrows, mouse drag, Ctrl+A), Ctrl+C / Ctrl+X / Ctrl+V (shared clipboard), Ctrl+Z undo,
 *              Ctrl+S save, Ctrl+O load, Ctrl+N new, Ctrl+F find (F5 = next), Tab inserts two spaces
 *  Style     : "Style" button - text color, background color, font size 1x/2x, bold, line numbers, word wrap, status bar.
 *              The choices are saved per user (\USERS\<name>\<name>.CFG).
 *  Protected files ask for the admin password when saving.                                                          */
#include "../System/DWM.h"

#define NP_MAX 4000
enum { MD_TEXT, MD_NAME, MD_FIND };
static struct {
    char text[NP_MAX + 1], fname[NAME_MAX_LEN + 1], find[NAME_MAX_LEN + 1], status[24];
    int len, cur, sel, hassel, top, left, namelen, nfind, mode, dirty, panel, dragging, last_kind;
    u32 last_edit;
} n;
static char undo_t[NP_MAX + 1];
static int undo_len, undo_cur, undo_ok;

/* ---------- geometry (client 304 x 160): every x below stays < 304 ---------- */
static int sc(void) { return cfg.np_scale == 2 ? 2 : 1; }
static int wrap_on(void) { return (cfg.np_flags & NPF_WRAP) != 0; }
static int gutter(void) { return (cfg.np_flags & NPF_LINES) ? 36 : 0; }
static int status_on(void) { return (cfg.np_flags & NPF_STATUS) != 0; }
static int ncols(void) { int w = (286 - gutter()) / (8 * sc()); return w < 4 ? 4 : w; }
static int area_h(void) { return (status_on() || n.mode == MD_FIND) ? 96 : 124; }
static int nrows(void) { int r = (area_h() - 4) / (8 * sc()); return r < 1 ? 1 : r; }
#define AX 3
#define AY 33
#define AW 290

static void np_pos(int idx, int *row, int *col) {
    int r = 0, c = 0, cw = ncols(), wr = wrap_on();
    for (int i = 0; i < idx; i++) {
        if (n.text[i] == '\n') { r++; c = 0; }
        else if (++c >= cw && wr) { r++; c = 0; }
    }
    *row = r; *col = c;
}
static int np_index(int row, int col) {
    int r = 0, c = 0, best = -1, cw = ncols(), wr = wrap_on();
    for (int i = 0; i <= n.len; i++) {
        if (r == row) { if (c <= col) best = i; else break; }
        else if (r > row) break;
        if (i < n.len) {
            if (n.text[i] == '\n') { r++; c = 0; }
            else if (++c >= cw && wr) { r++; c = 0; }
        }
    }
    return best < 0 ? n.len : best;
}
static void set_status(const char *s) { str_ncpy(n.status, s, 24); }

/* ---------- selection / editing primitives ---------- */
static void sel_range(int *lo, int *hi) {
    if (!n.hassel || n.sel == n.cur) { *lo = *hi = n.cur; return; }
    *lo = n.sel < n.cur ? n.sel : n.cur; *hi = n.sel < n.cur ? n.cur : n.sel;
}
static void snap(int kind) {                                    /* remember the text for Ctrl+Z (typing runs are grouped) */
    if (n.last_kind != kind || sys_ticks - n.last_edit > 100) { memcpy(undo_t, n.text, n.len + 1); undo_len = n.len; undo_cur = n.cur; undo_ok = 1; }
    n.last_kind = kind; n.last_edit = sys_ticks;
}
static void del_range(int lo, int hi) { memmove(&n.text[lo], &n.text[hi], n.len - hi + 1); n.len -= hi - lo; n.cur = lo; n.hassel = 0; n.dirty = 1; }
static int del_sel(void) { int lo, hi; sel_range(&lo, &hi); if (lo == hi) return 0; del_range(lo, hi); return 1; }
static void insert_str(const char *s, int l) {
    del_sel();
    int k = 0;
    for (; k < l && n.len < NP_MAX; k++) {
        char ch = s[k]; if (ch == '\r') continue; if (ch == '\t') ch = ' ';
        memmove(&n.text[n.cur + 1], &n.text[n.cur], n.len - n.cur + 1);
        n.text[n.cur++] = ch; n.len++;
    }
    n.dirty = 1; n.hassel = 0;
    if (k < l) set_status("Buffer full");
}
static void insert_ch(char ch) { snap(0); insert_str(&ch, 1); }
static void move_to(int pos, int shift) {
    if (shift) { if (!n.hassel) { n.sel = n.cur; n.hassel = 1; } } else n.hassel = 0;
    n.cur = pos < 0 ? 0 : pos > n.len ? n.len : pos;
}
static void do_copy(int cut) {
    int lo, hi; sel_range(&lo, &hi);
    if (lo == hi) return;
    clip_set(&n.text[lo], hi - lo);
    if (cut) { snap(2); del_range(lo, hi); }
    set_status(cut ? "Cut" : "Copied");
}
static void do_paste(void) { if (!clip_len) { set_status("Clipboard empty"); return; } snap(2); insert_str(clip_buf, clip_len); }
static void do_undo(void) {
    if (!undo_ok) { set_status("Nothing to undo"); return; }
    char tmp[NP_MAX + 1]; int tl = n.len, tc = n.cur;
    memcpy(tmp, n.text, n.len + 1);
    memcpy(n.text, undo_t, undo_len + 1); n.len = undo_len; n.cur = undo_cur; n.hassel = 0; n.dirty = 1;
    memcpy(undo_t, tmp, tl + 1); undo_len = tl; undo_cur = tc;                 /* Ctrl+Z again redoes */
    n.last_kind = -1; set_status("Undo");
}
static void do_find(int from) {
    int m = n.nfind;
    if (!m) { set_status("Type text to find"); return; }
    for (int s = 0; s <= n.len; s++) {
        int i = (from + s) % (n.len + 1), k = 0;
        while (k < m && i + k < n.len && (n.text[i + k] | 32) == (n.find[k] | 32)) k++;
        if (k == m) { n.sel = i; n.cur = i + m; n.hassel = 1; set_status("Found"); return; }
    }
    set_status("Not found");
}
static void do_new(void) { n.len = n.cur = n.top = n.left = n.dirty = n.hassel = 0; n.text[0] = 0; undo_ok = 0; strcpy(n.fname, "UNTITLED.TXT"); n.namelen = strlen(n.fname); set_status("New document"); }
static void do_save(void) {
    if (!n.namelen) { set_status("No file name"); return; }
    int i = fs_find(n.fname);
    if (i < 0) i = fs_create(n.fname);
    if (i == -1) { set_status("Dir full"); return; }
    if (i < 0) { set_status("Bad name/disk"); return; }
    int wr = fs_write(i, n.text, n.len);
    if (wr == -5) {                                                           /* protected file: ask for the admin password */
        int sv;
        if (!dwm_sudo_enter("Save a protected file", &sv)) { set_status("Cancelled"); return; }
        wr = fs_write(i, n.text, n.len); dwm_sudo_leave(sv);
    }
    if (wr == -6) { set_status("Blocked by antivirus"); return; }
    if (wr) { set_status("Write failed"); return; }
    n.dirty = 0;
    char b[24], *p = fmt_str(b, "Saved "); p = fmt_u(p, n.len); fmt_str(p, " B"); set_status(b);
}
static void do_load(void) {
    int i = fs_find(n.fname);
    if (i < 0) { set_status("Not found"); return; }
    int r = fs_read(i, n.text, NP_MAX);
    if (r == -6) { set_status("Quarantined (AV)"); return; }
    if (r < 0) { set_status("Read failed"); return; }
    int j = 0;
    for (int k = 0; k < r; k++) { char ch = n.text[k]; if (ch == '\r') continue; if (ch == '\t') ch = ' '; n.text[j++] = ch; }
    n.len = j; n.text[j] = 0; n.cur = n.top = n.left = n.dirty = n.hassel = 0; undo_ok = 0;
    char b[24], *p = fmt_str(b, "Loaded "); p = fmt_u(p, n.len); fmt_str(p, " B"); set_status(b);
}

/* ---------- drawing ---------- */
static void put(int x, int y, char ch, u8 col) {
    char s[2] = { ch, 0 };
    if (sc() == 2) { gfx_text_big(x, y, s, col, 2); if (cfg.np_flags & NPF_BOLD) gfx_text_big(x + 1, y, s, col, 2); }
    else { gfx_char(x, y, ch, col); if (cfg.np_flags & NPF_BOLD) gfx_char(x + 1, y, ch, col); }
}
static void swatches(int y, int which) {                                       /* 16 colors, 13 px pitch: x 44 .. 252 */
    for (int i = 0; i < 16; i++) {
        int x = 44 + i * 13;
        gfx_rect(x, y, 11, 11, i); gfx_frame(x, y, 11, 11, (which ? cfg.np_bg : cfg.np_fg) == i ? C_RED : C_DGRAY);
    }
}
static void draw_panel(void) {
    gfx_rect(AX, AY, AW + 11, 96, C_LGRAY); gfx_frame(AX, AY, AW + 11, 96, C_DGRAY);
    gfx_text(8, 38, "Text", C_BLACK); swatches(36, 0);
    gfx_text(8, 53, "Back", C_BLACK); swatches(51, 1);
    gfx_text(8, 69, "Size", C_BLACK);
    gfx_button(44, 66, 30, 13, "1x", sc() == 1); gfx_button(76, 66, 30, 13, "2x", sc() == 2);
    gfx_text(8, 86, "Show", C_BLACK);
    gfx_button(44, 83, 46, 13, "Bold", (cfg.np_flags & NPF_BOLD) != 0);
    gfx_button(92, 83, 54, 13, "Lines", (cfg.np_flags & NPF_LINES) != 0);
    gfx_button(148, 83, 46, 13, "Wrap", wrap_on());
    gfx_button(196, 83, 58, 13, "Status", status_on());
    gfx_button(44, 102, 54, 13, "Reset", 0); gfx_button(100, 102, 54, 13, "Close", 0);
    gfx_rect(170, 100, 124, 17, cfg.np_bg); gfx_frame(170, 100, 124, 17, C_BLACK);
    if (sc() == 1) { gfx_text(174, 104, "Sample text", cfg.np_fg); if (cfg.np_flags & NPF_BOLD) gfx_text(175, 104, "Sample text", cfg.np_fg); }
    else gfx_text(174, 104, "Sample", cfg.np_fg);
}
static void draw(Window *w) {
    (void)w;
    gfx_button(3, 3, 30, 13, "New", 0); gfx_button(35, 3, 38, 13, "Load", 0); gfx_button(75, 3, 38, 13, "Save", 0);
    gfx_button(115, 3, 46, 13, "Style", n.panel); gfx_button(163, 3, 38, 13, "Find", n.mode == MD_FIND); gfx_button(203, 3, 38, 13, "Undo", 0);
    gfx_text(3, 21, "File:", C_BLACK);
    gfx_sunken(46, 18, 255, 13, n.mode == MD_NAME ? C_YELLOW : C_WHITE);
    gfx_text_n(49, 21, n.fname, C_BLACK, 19);
    if (n.mode == MD_NAME && (sys_ticks / 50) & 1) gfx_vline(49 + n.namelen * 8, 20, 9, C_BLACK);
    int ah = area_h(), s8 = 8 * sc(), cw = ncols(), rw = nrows(), gx = gutter();
    u8 fg = cfg.np_fg, bg = cfg.np_bg, selbg = bg == C_BLUE ? C_DGRAY : C_BLUE;
    if (n.panel) draw_panel();
    else {
        gfx_sunken(AX, AY, AW, ah, bg);
        int crow, ccol; np_pos(n.cur, &crow, &ccol);
        if (crow < n.top) n.top = crow;
        if (crow >= n.top + rw) n.top = crow - rw + 1;
        if (wrap_on()) n.left = 0; else { if (ccol < n.left) n.left = ccol; if (ccol >= n.left + cw) n.left = ccol - cw + 1; }
        int x0 = AX + 3 + gx, y0 = AY + 3, lo, hi, r = 0, c = 0, line = 1;
        sel_range(&lo, &hi);
        if (gx) { gfx_vline(AX + 3 + gx - 3, AY + 1, ah - 2, C_DGRAY); }
        for (int i = 0; i <= n.len; i++) {
            int vis = r >= n.top && r < n.top + rw;
            if (gx && vis && c == 0 && (i == 0 || n.text[i - 1] == '\n')) {          /* line number at the start of a logical line */
                char b[8], *p = fmt_u(b, line); int l = (int)(p - b); if (l > 4) l = 4;
                gfx_text_n(AX + 3 + (4 - l) * 8, y0 + (r - n.top) * s8 + (sc() == 2 ? 4 : 0), b, C_DGRAY, l);
            }
            if (i == n.len) break;
            char ch = n.text[i];
            if (ch == '\n') { line++; r++; c = 0; continue; }
            if (vis && c >= n.left && c < n.left + cw) {
                int x = x0 + (c - n.left) * s8, y = y0 + (r - n.top) * s8;
                if (i >= lo && i < hi) gfx_rect(x, y, s8, s8, selbg);
                put(x, y, ch, (i >= lo && i < hi) ? C_WHITE : fg);
            }
            if (++c >= cw && wrap_on()) { r++; c = 0; }
        }
        if (n.mode == MD_TEXT && ((sys_ticks / 50) & 1) && ccol >= n.left && ccol <= n.left + cw && crow >= n.top && crow < n.top + rw)
            gfx_rect(x0 + (ccol - n.left) * s8, y0 + (crow - n.top) * s8, 2, s8, fg);
        int lr, lc; np_pos(n.len, &lr, &lc);
        gfx_vscroll(AX + AW + 1, AY, 10, ah, n.top, lr + 1, rw);
    }
    char b[40], *p;
    if (n.mode == MD_FIND) {                                                     /* find bar replaces the status line */
        gfx_text(3, 136, "Find:", C_BLACK); gfx_sunken(46, 133, 255, 13, C_WHITE); gfx_text_n(49, 136, n.find, C_BLACK, 19);
        if ((sys_ticks / 50) & 1) gfx_vline(49 + n.nfind * 8, 135, 9, C_BLACK);
        gfx_text_n(3, 149, n.status, C_BLUE, 24);
    } else if (status_on()) {
        int crow, ccol, lo, hi; np_pos(n.cur, &crow, &ccol); sel_range(&lo, &hi);
        p = fmt_str(b, "Ln "); p = fmt_u(p, crow + 1); p = fmt_str(p, " Col "); p = fmt_u(p, ccol + 1);
        if (hi > lo) { p = fmt_str(p, " Sel "); p = fmt_u(p, hi - lo); }
        if (n.dirty) fmt_str(p, " *");
        gfx_text_n(3, 135, b, C_BLACK, 24);                                       /* left part: max 24 chars = 192 px */
        gfx_text_n(3, 146, n.status, C_BLUE, 24);
        p = fmt_u(b, n.len); p = fmt_str(p, "/"); fmt_u(p, NP_MAX); gfx_text_n(304 - 3 - (int)strlen(b) * 8, 135, b, C_DGRAY, 12);
    }
}

/* ---------- input ---------- */
static void panel_click(int x, int y) {
    for (int i = 0; i < 16; i++) {
        if (ui_in(x, y, 44 + i * 13, 36, 11, 11)) { cfg.np_fg = i; settings_save(); return; }
        if (ui_in(x, y, 44 + i * 13, 51, 11, 11)) { cfg.np_bg = i; settings_save(); return; }
    }
    if (ui_in(x, y, 44, 66, 30, 13)) { cfg.np_scale = 1; n.top = 0; settings_save(); }
    else if (ui_in(x, y, 76, 66, 30, 13)) { cfg.np_scale = 2; n.top = 0; settings_save(); }
    else if (ui_in(x, y, 44, 83, 46, 13)) { cfg.np_flags ^= NPF_BOLD; settings_save(); }
    else if (ui_in(x, y, 92, 83, 54, 13)) { cfg.np_flags ^= NPF_LINES; settings_save(); }
    else if (ui_in(x, y, 148, 83, 46, 13)) { cfg.np_flags ^= NPF_WRAP; settings_save(); }
    else if (ui_in(x, y, 196, 83, 58, 13)) { cfg.np_flags ^= NPF_STATUS; settings_save(); }
    else if (ui_in(x, y, 44, 102, 54, 13)) { cfg.np_fg = C_BLACK; cfg.np_bg = C_WHITE; cfg.np_scale = 1; cfg.np_flags = NPF_WRAP | NPF_STATUS; settings_save(); }
    else if (ui_in(x, y, 100, 102, 54, 13)) n.panel = 0;
}
static int hit_text(int x, int y) {
    int col = (x - (AX + 3 + gutter())) / (8 * sc()), row = n.top + (y - (AY + 3)) / (8 * sc());
    return np_index(row < 0 ? 0 : row, (col < 0 ? 0 : col) + n.left);
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b;
    if (t == MOUSE_UP) { n.dragging = 0; return; }
    if (t == MOUSE_MOVE) {
        if (n.dragging) { int p = hit_text(x, y); if (p != n.cur) { n.hassel = 1; n.cur = p; } }
        return;
    }
    if (t != MOUSE_DOWN) return;
    if (ui_in(x, y, 3, 3, 30, 13)) do_new();
    else if (ui_in(x, y, 35, 3, 38, 13)) do_load();
    else if (ui_in(x, y, 75, 3, 38, 13)) do_save();
    else if (ui_in(x, y, 115, 3, 46, 13)) n.panel = !n.panel;
    else if (ui_in(x, y, 163, 3, 38, 13)) n.mode = n.mode == MD_FIND ? MD_TEXT : MD_FIND;
    else if (ui_in(x, y, 203, 3, 38, 13)) do_undo();
    else if (ui_in(x, y, 46, 18, 255, 13)) n.mode = MD_NAME;
    else if (n.panel) { if (ui_in(x, y, AX, AY, AW + 11, 96)) panel_click(x, y); }
    else if (ui_in(x, y, AX, AY, AW, area_h())) {
        if (n.mode == MD_NAME) n.mode = MD_TEXT;
        n.cur = hit_text(x, y); n.sel = n.cur; n.hassel = 0; n.dragging = 1;
    }
}
static void key(Window *w, int k) {
    (void)w;
    if (n.mode == MD_NAME) {
        if (k == KEY_ENTER || k == KEY_ESC || k == KEY_TAB) n.mode = MD_TEXT;
        else if (k == KEY_BS) { if (n.namelen) n.fname[--n.namelen] = 0; }
        else if (k == KEY_CTRL('v')) { for (int i = 0; i < clip_len && n.namelen < NAME_MAX_LEN && clip_buf[i] > 32 && clip_buf[i] < 127; i++) { char ch = clip_buf[i]; n.fname[n.namelen++] = (ch >= 'a' && ch <= 'z') ? ch - 32 : ch; n.fname[n.namelen] = 0; } }
        else if (k > 32 && k < 127 && n.namelen < NAME_MAX_LEN) { n.fname[n.namelen++] = (k >= 'a' && k <= 'z') ? k - 32 : k; n.fname[n.namelen] = 0; }
        return;
    }
    if (n.mode == MD_FIND) {
        if (k == KEY_ESC) n.mode = MD_TEXT;
        else if (k == KEY_ENTER || k == KEY_F5) { int lo, hi; sel_range(&lo, &hi); do_find(hi); }
        else if (k == KEY_BS) { if (n.nfind) n.find[--n.nfind] = 0; }
        else if (k >= 32 && k < 127 && n.nfind < NAME_MAX_LEN) { n.find[n.nfind++] = k; n.find[n.nfind] = 0; }
        return;
    }
    int row, col, sh = (kbd_mods & MOD_SHIFT) != 0;
    switch (k) {
    case KEY_LEFT: move_to(n.cur - 1, sh); break;
    case KEY_RIGHT: move_to(n.cur + 1, sh); break;
    case KEY_UP: np_pos(n.cur, &row, &col); if (row > 0) move_to(np_index(row - 1, col), sh); break;
    case KEY_DOWN: np_pos(n.cur, &row, &col); move_to(np_index(row + 1, col), sh); break;
    case KEY_HOME: np_pos(n.cur, &row, &col); move_to(np_index(row, 0), sh); break;
    case KEY_END: np_pos(n.cur, &row, &col); move_to(np_index(row, 9999), sh); break;
    case KEY_PGUP: np_pos(n.cur, &row, &col); move_to(np_index(row > nrows() ? row - nrows() : 0, col), sh); break;
    case KEY_PGDN: np_pos(n.cur, &row, &col); move_to(np_index(row + nrows(), col), sh); break;
    case KEY_BS:
        snap(1);
        if (!del_sel() && n.cur > 0) del_range(n.cur - 1, n.cur);
        break;
    case KEY_DEL:
        snap(1);
        if (!del_sel() && n.cur < n.len) del_range(n.cur, n.cur + 1);
        break;
    case KEY_ENTER: insert_ch('\n'); break;
    case KEY_TAB: snap(0); insert_str("  ", 2); break;
    case KEY_CTRL('c'): do_copy(0); break;
    case KEY_CTRL('x'): do_copy(1); break;
    case KEY_CTRL('v'): do_paste(); break;
    case KEY_CTRL('a'): n.sel = 0; n.cur = n.len; n.hassel = 1; break;
    case KEY_CTRL('z'): do_undo(); break;
    case KEY_CTRL('s'): do_save(); break;
    case KEY_CTRL('o'): do_load(); break;
    case KEY_CTRL('n'): do_new(); break;
    case KEY_CTRL('f'): n.mode = MD_FIND; break;
    case KEY_F5: { int lo, hi; sel_range(&lo, &hi); do_find(hi); break; }       /* find next */
    default: if (k >= 32 && k < 127) insert_ch(k);
    }
}
static void tick(Window *w) {
    char b[32], *p = fmt_str(b, "Notepad - "); p = fmt_str(p, n.fname); if (n.dirty) fmt_str(p, " *");
    str_ncpy(w->title, b, 32);
}
void notepad_launch(void) {
    Window *w = win_find(APP_NOTEPAD);
    if (w) { win_focus(w); return; }
    w = win_create("Notepad", APP_NOTEPAD, 8, 6, 304, 160, app_mem_kb(sizeof n + sizeof undo_t));
    if (!w) return;
    memset(&n, 0, sizeof n); do_new();
    w->draw = draw; w->mouse = mouse; w->key = key; w->tick = tick;
}
void notepad_open_file(const char *name) {
    notepad_launch();
    str_ncpy(n.fname, name, NAME_MAX_LEN + 1); n.namelen = strlen(n.fname); n.mode = MD_TEXT;
    do_load();
}
