/* CCORE v1.0 - filemgr.c : file manager over the real ATA-backed CFS directory
 *
 *  Folders (Dir / Up / Home / Backspace), path bar, sortable columns (Name / Size / Type), multi-select
 *  (Ctrl+click toggles, Shift+click ranges, Ctrl+A), Copy / Cut / Paste (Ctrl+C / Ctrl+X / Ctrl+V, also for whole
 *  folders, shared with the desktop), Rename (F2), Delete, Find (Ctrl+F, searches every folder), Attr (system flag),
 *  Info panel, Run for .CMD/.BAT, type-ahead, keyboard navigation. Protected items ask for the admin password.
 *  Markers:  S = system file   Q = quarantined by the antivirus   x = cut, waiting to be pasted                  */
#include "../System/DWM.h"

#define VIS 8
#define LX 3                                    /* list box */
#define LY 57
#define LW 292
enum { M_NEW, M_DIR, M_REN, M_FIND };
static struct {
    int cur, anchor, top, nmode, naming, namelen, dir, sort, desc, info, lastclk;
    char name[NAME_MAX_LEN + 1], filter[NAME_MAX_LEN + 1], msg[34];
    u32 clk;
} f;
static u8 mark[MAX_FILES];                      /* selected entries (by directory index) */
static int list[MAX_FILES], nlist;

/* ---------- small helpers ---------- */
static int up_(int c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static int ci_cmp(const char *a, const char *b) { while (*a && up_(*a) == up_(*b)) { a++; b++; } return up_(*a) - up_(*b); }
static int ci_has(const char *h, const char *n) {
    int m = strlen(n);
    if (!m) return 1;
    for (int i = 0; h[i]; i++) { int k = 0; while (k < m && h[i + k] && up_(h[i + k]) == up_(n[k])) k++; if (k == m) return 1; }
    return 0;
}
static int has_ext(const char *n, const char *e) { int a = strlen(n), b = strlen(e); return a > b && str_eq_nocase(n + a - b, e); }
static int is_script(const char *n) { return has_ext(n, ".CMD") || has_ext(n, ".BAT"); }
static int is_text(const char *s) { return has_ext(s, ".TXT") || has_ext(s, ".BAT") || has_ext(s, ".SYS") || has_ext(s, ".INI") || has_ext(s, ".C") || has_ext(s, ".CMD") || has_ext(s, ".DRV"); }
static void ext_of(int idx, char *out) {                       /* upper-case extension, "" if none */
    const char *n = fs_dir[idx].name; int l = strlen(n), dot = -1;
    for (int i = l - 1; i > 0; i--) if (n[i] == '.') { dot = i; break; }
    int k = 0; if (dot >= 0) for (int i = dot + 1; n[i] && k < 6; i++) out[k++] = up_(n[i]);
    out[k] = 0;
}
static const char *type_name(int idx) {
    if (fs_dir[idx].pad[0] & DE_DIR) return "Folder";
    const char *n = fs_dir[idx].name;
    if (has_ext(n, ".TXT")) return "Text file";
    if (has_ext(n, ".C")) return "C source";
    if (is_script(n)) return "Script";
    if (has_ext(n, ".SYS")) return "System file";
    if (has_ext(n, ".CFG")) return "Settings";
    if (has_ext(n, ".DRV")) return "Driver";
    return "File";
}
static void path_of(int parent, char *out, int max) {         /* "\USERS\ADMIN" for parent = folder index + 1 */
    int chain[16], n = 0;
    while (parent && n < 16) { chain[n++] = parent - 1; parent = de_parent(&fs_dir[parent - 1]); }
    int k = 0; out[k++] = '\\';
    for (int i = n - 1; i >= 0; i--) {
        for (const char *p = fs_dir[chain[i]].name; *p && k < max - 2; p++) out[k++] = *p;
        if (i && k < max - 2) out[k++] = '\\';
    }
    out[k] = 0;
}
static int nsel(void) { int n = 0; for (int i = 0; i < MAX_FILES; i++) if (mark[i] && fs_dir[i].used) n++; return n; }
static void clear_marks(void) { memset(mark, 0, sizeof mark); }
static int cmp_entries(int a, int b) {
    int da = fs_dir[a].pad[0] & DE_DIR, db = fs_dir[b].pad[0] & DE_DIR;
    if (da != db) return da ? -1 : 1;                           /* folders always first */
    int r = 0;
    if (f.sort == 1) r = (int)fs_dir[a].size - (int)fs_dir[b].size;
    else if (f.sort == 2) { char ta[8], tb[8]; ext_of(a, ta); ext_of(b, tb); r = ci_cmp(ta, tb); }
    if (r == 0) r = ci_cmp(fs_dir[a].name, fs_dir[b].name);
    return f.desc ? -r : r;
}
static void rebuild(void) {
    nlist = 0;
    if (f.dir && !fs_dir[f.dir - 1].used) f.dir = 0;            /* current folder was deleted */
    for (int i = 0; i < MAX_FILES; i++) {
        if (!fs_dir[i].used) { mark[i] = 0; continue; }
        if (f.filter[0] ? ci_has(fs_dir[i].name, f.filter) : de_parent(&fs_dir[i]) == f.dir) list[nlist++] = i;
    }
    for (int i = 1; i < nlist; i++) { int v = list[i], j = i - 1; while (j >= 0 && cmp_entries(list[j], v) > 0) { list[j + 1] = list[j]; j--; } list[j + 1] = v; }
    if (f.cur >= nlist) f.cur = nlist - 1;
    if (f.top > nlist - VIS) f.top = nlist - VIS;
    if (f.top < 0) f.top = 0;
}
static void select_idx(int dirindex) { for (int i = 0; i < nlist; i++) if (list[i] == dirindex) { f.cur = i; f.anchor = i; clear_marks(); mark[dirindex] = 1; } }
static void scroll_to_cur(void) { if (f.cur < f.top) f.top = f.cur; if (f.cur >= f.top + VIS) f.top = f.cur - VIS + 1; if (f.top < 0) f.top = 0; }
static void say(const char *m) { str_ncpy(f.msg, m, 34); }
static void deny(int r) {
    dwm_message(r == -5 ? "Protected: needs admin rights" : r == -6 ? "Blocked by the antivirus" : r == -7 ? "Folder is not empty" :
                r == -8 ? "Folders cannot be copied" : r == -9 ? "Cannot put a folder in itself" : r == -2 ? "Name already exists" :
                r == -1 ? "Directory full" : "Disk error");
}
/* administrator rights for a whole batch: the password is asked once */
static int adm_sv, adm_on;
static int need_admin(const char *what) { if (adm_on) return 1; if (dwm_sudo_enter(what, &adm_sv)) { adm_on = 1; return 1; } return 0; }
static void admin_end(void) { if (adm_on) { dwm_sudo_leave(adm_sv); adm_on = 0; } }
static void gather(int *l, int *n) {                            /* selected items, or the focused one if nothing is marked */
    *n = 0;
    for (int i = 0; i < nlist; i++) if (mark[list[i]]) l[(*n)++] = list[i];
    if (!*n && f.cur >= 0 && f.cur < nlist) l[(*n)++] = list[f.cur];
}

/* ---------- actions ---------- */
static void go_dir(int d) { f.dir = d; f.cur = -1; f.top = 0; f.filter[0] = 0; clear_marks(); rebuild(); }
static void go_up(void) {
    if (f.filter[0]) { f.filter[0] = 0; rebuild(); return; }
    if (!f.dir) return;
    int old = f.dir; go_dir(de_parent(&fs_dir[f.dir - 1])); select_idx(old - 1); scroll_to_cur();
}
static void open_cur(void) {
    if (f.cur < 0) return;
    int i = list[f.cur]; const char *nm = fs_dir[i].name;
    if (fs_dir[i].pad[0] & DE_DIR) { go_dir(i + 1); return; }
    if (fs_dir[i].pad[0] & DE_QUAR) { dwm_message("Quarantined by antivirus"); return; }
    if (is_text(nm)) notepad_open_file(nm); else dwm_message("Only text files can be opened");
}
static void run_cur(void) {
    if (f.cur < 0) return;
    int i = list[f.cur];
    if (is_script(fs_dir[i].name) && !(fs_dir[i].pad[0] & DE_DIR)) cmd_run_file(fs_dir[i].name); else dwm_message("Select a .CMD or .BAT file");
}
static void do_copy(int cut) {
    int l[MAX_FILES], n; gather(l, &n);
    if (!n) return;
    fclip_set(l, n, cut);
    char b[34], *p = fmt_u(b, n); p = fmt_str(p, cut ? " cut" : " copied"); fmt_str(p, " - Ctrl+V"); say(b);
}
static void do_paste(void) {
    if (!fclip_count()) { say("Clipboard is empty"); return; }
    int cnt = 0, r = fs_paste(f.dir, 0, &cnt);
    if (r == -5) {                                              /* protected source: ask for the password, retry once */
        if (need_admin("Paste protected items")) r = fs_paste(f.dir, 0, &cnt);
        admin_end();
    }
    if (r) deny(r);
    rebuild();
    if (!r) { char b[34], *p = fmt_u(b, cnt); fmt_str(p, " item(s) pasted"); say(b); }
}
static void do_delete(void) {
    int l[MAX_FILES], n; gather(l, &n);
    int done = 0, err = 0;
    for (int i = 0; i < n; i++) {
        int r = fs_delete(l[i]);
        if (r == -5 && need_admin("Delete protected items")) r = fs_delete(l[i]);
        if (r == 0) done++; else if (!err) err = r;
    }
    admin_end();
    if (err) deny(err);
    f.cur = -1; clear_marks(); rebuild();
    if (done) { char b[34], *p = fmt_u(b, done); fmt_str(p, " item(s) deleted"); say(b); }
}
static void do_attr(void) {                                     /* toggle the system flag (admin) */
    int l[MAX_FILES], n; gather(l, &n);
    for (int i = 0; i < n; i++) {
        int on = !fs_is_sys(l[i]), r = fs_set_sys(l[i], on);
        if (r == -5 && need_admin("Change the system attribute")) r = fs_set_sys(l[i], on);
        if (r) { deny(r); break; }
    }
    admin_end();
}
static void start_naming(int mode) {
    if (!fs_ok) { dwm_message("No disk detected"); return; }
    f.naming = 1; f.nmode = mode; f.namelen = 0; f.name[0] = 0;
    if (mode == M_REN) {
        if (f.cur < 0) { f.naming = 0; return; }
        str_ncpy(f.name, fs_dir[list[f.cur]].name, NAME_MAX_LEN + 1); f.namelen = strlen(f.name);
    } else if (mode == M_FIND) { str_ncpy(f.name, f.filter, NAME_MAX_LEN + 1); f.namelen = strlen(f.name); }
}
static void finish_naming(void) {
    if (f.nmode == M_FIND) { str_ncpy(f.filter, f.name, NAME_MAX_LEN + 1); f.naming = 0; f.cur = -1; f.top = 0; rebuild(); return; }
    if (!f.namelen) { f.naming = 0; return; }
    char nm[NAME_MAX_LEN + 1]; strcpy(nm, f.name);
    if (f.nmode == M_REN) {
        int idx = list[f.cur], r = fs_rename(idx, nm);
        if (r == -5 && need_admin("Rename a protected item")) r = fs_rename(idx, nm);
        admin_end();
        if (r) { deny(r); return; }
        f.naming = 0; rebuild(); select_idx(idx); return;
    }
    int dot = f.nmode == M_DIR; for (int i = 0; nm[i]; i++) if (nm[i] == '.') dot = 1;          /* folders get no extension */
    if (!dot) { if (f.namelen + 4 > NAME_MAX_LEN) { dwm_message("Name too long"); return; } strcpy(nm + f.namelen, ".TXT"); }
    int r = f.nmode == M_DIR ? fs_mkdir(nm, f.dir) : fs_create_in(nm, f.dir);
    if (r < 0) { deny(r); return; }
    f.naming = 0; rebuild(); select_idx(r); scroll_to_cur();
}

/* ---------- toolbar ---------- */
enum { B_NEW, B_DIR, B_REN, B_DEL, B_COPY, B_CUT, B_PASTE, B_UP, B_HOME, B_OPEN, B_RUN, B_FIND, B_ATTR, B_INFO, B_RESCAN, B_COUNT };
static const struct { const char *l; int w, row; } tb[B_COUNT] = {
    { "New", 30, 0 }, { "Dir", 28, 0 }, { "Ren", 30, 0 }, { "Del", 28, 0 }, { "Copy", 38, 0 }, { "Cut", 28, 0 }, { "Paste", 46, 0 }, { "Up", 22, 0 }, { "Home", 38, 0 },
    { "Open", 38, 1 }, { "Run", 30, 1 }, { "Find", 38, 1 }, { "Attr", 38, 1 }, { "Info", 38, 1 }, { "Rescan", 54, 1 } };
static void tb_pos(int i, int *x, int *y) {
    int xx = 3;
    for (int k = 0; k < i; k++) if (tb[k].row == tb[i].row) xx += tb[k].w + 2;
    *x = xx; *y = 3 + tb[i].row * 15;
}
static void tb_click(int b) {
    switch (b) {
    case B_NEW: start_naming(M_NEW); break;
    case B_DIR: start_naming(M_DIR); break;
    case B_REN: start_naming(M_REN); break;
    case B_DEL: do_delete(); break;
    case B_COPY: do_copy(0); break;
    case B_CUT: do_copy(1); break;
    case B_PASTE: do_paste(); break;
    case B_UP: go_up(); break;
    case B_HOME: if (cur_home) go_dir(cur_home); else dwm_message("No home folder"); break;
    case B_OPEN: open_cur(); break;
    case B_RUN: run_cur(); break;
    case B_FIND: start_naming(M_FIND); break;
    case B_ATTR: do_attr(); break;
    case B_INFO: f.info = !f.info; break;
    case B_RESCAN: if (fs_rescan()) dwm_message("Disk error"); rebuild(); break;
    }
}

/* ---------- drawing (client width 310: every text is kept inside x < 307) ---------- */
static void draw(Window *w) {
    (void)w; rebuild();
    char b[48], *p;
    for (int i = 0; i < B_COUNT; i++) { int x, y; tb_pos(i, &x, &y); gfx_button(x, y, tb[i].w, 13, tb[i].l, i == B_INFO && f.info); }
    gfx_sunken(3, 33, 304, 11, C_WHITE);                                         /* path bar: max 37 chars = 296 px */
    if (f.filter[0]) { p = fmt_str(b, "Search: "); fmt_str(p, f.filter); } else path_of(f.dir, b, 48);
    { int l = strlen(b); const char *s = b; char t[40];
      if (l > 37) { strcpy(t, "..."); str_ncpy(t + 3, b + l - 34, 35); s = t; }
      gfx_text(6, 35, s, C_BLACK); }
    static const char *const hn[3] = { "Name", "Size", "Type" };                 /* column headers (click to sort) */
    static const int hx[3] = { 6, 170, 222 };
    for (int i = 0; i < 3; i++) {
        gfx_text(hx[i], 47, hn[i], f.sort == i ? C_RED : C_BLUE);
        if (f.sort == i) gfx_text(hx[i] + 34, 47, f.desc ? "v" : "^", C_RED);
    }
    gfx_text(268, 47, "Attr", C_BLUE);
    gfx_sunken(LX, LY, LW, VIS * 9 + 4, C_WHITE);
    for (int r = 0; r < VIS && f.top + r < nlist; r++) {
        int i = f.top + r, y = LY + 2 + r * 9, idx = list[i]; const DirEntry *d = &fs_dir[idx];
        if (mark[idx]) gfx_rect(LX + 1, y, LW - 2, 9, C_BLUE);
        u8 col = mark[idx] ? C_WHITE : C_BLACK;
        gfx_text(6, y + 1, d->name, col);                                        /* name: 19 chars -> x 6..158 */
        if (i == f.cur) gfx_frame(LX + 1, y, LW - 2, 9, C_DGRAY);
        if (d->pad[0] & DE_DIR) strcpy(b, "<DIR>"); else fmt_u(b, d->size);
        gfx_text(212 - (int)strlen(b) * 8, y + 1, b, col);                       /* right-aligned size, ends at x = 212 */
        if (fclip_has(idx) && fclip_is_cut()) gfx_text(160, y + 1, "x", mark[idx] ? C_WHITE : C_DGRAY);
        char ex[8]; ext_of(idx, ex); gfx_text(222, y + 1, (d->pad[0] & DE_DIR) ? "DIR" : ex[0] ? ex : "-", col);
        if (fs_is_sys(idx)) gfx_text(270, y + 1, "S", mark[idx] ? C_WHITE : C_RED);
        if (d->pad[0] & DE_QUAR) gfx_text(280, y + 1, "Q", mark[idx] ? C_WHITE : C_RED);
    }
    gfx_vscroll(297, LY, 10, VIS * 9 + 4, f.top, nlist, VIS);
    int ns = nsel(); u32 tot = 0;
    for (int i = 0; i < nlist; i++) if ((ns ? mark[list[i]] : 1) && !(fs_dir[list[i]].pad[0] & DE_DIR)) tot += fs_dir[list[i]].size;
    if (f.info && f.cur >= 0 && f.cur < nlist) {
        int idx = list[f.cur]; const DirEntry *d = &fs_dir[idx]; char pb[48];
        p = fmt_str(b, d->name); p = fmt_str(p, "  "); fmt_str(p, type_name(idx)); gfx_text_n(3, 137, b, C_BLACK, 37);
        if (d->pad[0] & DE_DIR) strcpy(b, "Folder");
        else { p = fmt_u(b, d->size); p = fmt_str(p, " bytes, "); p = fmt_u(p, (d->size + 511) / 512); fmt_str(p, " sector(s)"); }
        gfx_text_n(3, 146, b, C_BLACK, 37);
        path_of(de_parent(d), pb, 48);
        p = fmt_str(b, "Attr:"); p = fmt_str(p, fs_is_sys(idx) ? " S" : ""); p = fmt_str(p, (d->pad[0] & DE_QUAR) ? " Q" : ""); p = fmt_str(p, "  In: ");
        { int l = strlen(pb); if (l > 22) { p = fmt_str(p, "..."); fmt_str(p, pb + l - 19); } else fmt_str(p, pb); }
        gfx_text_n(3, 155, b, C_DGRAY, 37);
    } else {
        p = fmt_u(b, nlist); p = fmt_str(p, " items, "); p = fmt_u(p, ns); p = fmt_str(p, " sel, "); p = fmt_u(p, tot); fmt_str(p, " bytes");
        gfx_text_n(3, 138, fs_ok ? b : "No disk / file system", fs_ok ? C_BLACK : C_RED, 37);
        if (f.naming) {
            static const char *const lab[4] = { "New:", "Dir:", "Name:", "Find:" };
            gfx_text(3, 152, lab[f.nmode], C_BLACK); gfx_sunken(48, 149, 259, 14, C_WHITE);
            gfx_text(51, 152, f.name, C_BLACK);
            if ((sys_ticks / 50) & 1) gfx_vline(51 + f.namelen * 8, 151, 9, C_BLACK);
        } else if (f.msg[0]) gfx_text_n(3, 148, f.msg, C_BLUE, 37);
        else {
            p = fmt_u(b, MAX_FILES - nlist); p = fmt_str(p, " free");
            if (fclip_count()) { p = fmt_str(p, "  Clip: "); p = fmt_u(p, fclip_count()); fmt_str(p, fclip_is_cut() ? " cut" : " copy"); }
            gfx_text_n(3, 148, b, C_DGRAY, 37);
        }
    }
}

/* ---------- input ---------- */
static void click_row(int i) {
    int idx = list[i];
    if (kbd_mods & MOD_SHIFT) {                                                  /* range from the anchor */
        int a = f.anchor < 0 ? i : f.anchor, lo = a < i ? a : i, hi = a < i ? i : a;
        clear_marks(); for (int k = lo; k <= hi; k++) mark[list[k]] = 1;
        f.cur = i;
    } else if (kbd_mods & MOD_CTRL) { mark[idx] = !mark[idx]; f.cur = i; f.anchor = i; }
    else {
        if (i == f.lastclk && sys_ticks - f.clk < 50) { f.cur = i; open_cur(); f.lastclk = -1; return; }   /* double click */
        clear_marks(); mark[idx] = 1; f.cur = i; f.anchor = i; f.lastclk = i; f.clk = sys_ticks;
    }
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b;
    if (t != MOUSE_DOWN) return;
    f.msg[0] = 0;
    for (int i = 0; i < B_COUNT; i++) { int bx, by; tb_pos(i, &bx, &by); if (ui_in(x, y, bx, by, tb[i].w, 13)) { tb_click(i); return; } }
    if (ui_in(x, y, 3, 46, 304, 10)) {                                           /* header: sort */
        int c = x < 166 ? 0 : x < 218 ? 1 : x < 262 ? 2 : -1;
        if (c >= 0) { if (f.sort == c) f.desc = !f.desc; else { f.sort = c; f.desc = 0; } }
        return;
    }
    if (ui_in(x, y, LX + 1, LY + 2, LW - 2, VIS * 9)) {
        int i = f.top + (y - LY - 2) / 9;
        if (i < nlist) click_row(i); else { clear_marks(); f.cur = -1; }
    } else if (ui_in(x, y, 297, LY, 10, VIS * 9 + 4)) { f.top += (y < LY + (VIS * 9 + 4) / 2) ? -3 : 3; rebuild(); }
}
static void key(Window *w, int k) {
    (void)w;
    if (f.naming) {
        if (k == KEY_ESC) f.naming = 0;
        else if (k == KEY_ENTER) finish_naming();
        else if (k == KEY_BS) { if (f.namelen) f.name[--f.namelen] = 0; }
        else if (k == KEY_CTRL('v')) { for (int i = 0; i < clip_len && f.namelen < NAME_MAX_LEN && clip_buf[i] > 32 && clip_buf[i] < 127; i++) { f.name[f.namelen++] = up_(clip_buf[i]); f.name[f.namelen] = 0; } }
        else if (k > 32 && k < 127 && f.namelen < NAME_MAX_LEN) { f.name[f.namelen++] = up_(k); f.name[f.namelen] = 0; }
        return;
    }
    f.msg[0] = 0;
    if (k == KEY_UP && f.cur > 0) f.cur--;
    else if (k == KEY_DOWN && f.cur < nlist - 1) f.cur++;
    else if (k == KEY_PGUP) { f.cur -= VIS; if (f.cur < 0) f.cur = nlist ? 0 : -1; }
    else if (k == KEY_PGDN) { f.cur += VIS; if (f.cur > nlist - 1) f.cur = nlist - 1; }
    else if (k == KEY_HOME) f.cur = nlist ? 0 : -1;
    else if (k == KEY_END) f.cur = nlist - 1;
    else if (k == KEY_ENTER) { open_cur(); return; }
    else if (k == KEY_BS || k == KEY_ESC) { go_up(); return; }
    else if (k == KEY_DEL) { do_delete(); return; }
    else if (k == KEY_F2) { start_naming(M_REN); return; }
    else if (k == KEY_F5) { fs_rescan(); rebuild(); return; }
    else if (k == KEY_CTRL('c')) { do_copy(0); return; }
    else if (k == KEY_CTRL('x')) { do_copy(1); return; }
    else if (k == KEY_CTRL('v')) { do_paste(); return; }
    else if (k == KEY_CTRL('f')) { start_naming(M_FIND); return; }
    else if (k == KEY_CTRL('n')) { start_naming(M_NEW); return; }
    else if (k == KEY_CTRL('a')) { clear_marks(); for (int i = 0; i < nlist; i++) mark[list[i]] = 1; return; }
    else if (k > 32 && k < 127 && nlist) {                                       /* type-ahead: jump to the next name starting with it */
        for (int s = 1; s <= nlist; s++) { int i = (f.cur + s + nlist) % nlist; if (up_(fs_dir[list[i]].name[0]) == up_(k)) { f.cur = i; break; } }
    } else return;
    if (f.cur >= 0 && f.cur < nlist) {
        if (!(kbd_mods & MOD_SHIFT)) { clear_marks(); f.anchor = f.cur; mark[list[f.cur]] = 1; }
        else { int a = f.anchor < 0 ? f.cur : f.anchor, lo = a < f.cur ? a : f.cur, hi = a < f.cur ? f.cur : a; clear_marks(); for (int q = lo; q <= hi; q++) mark[list[q]] = 1; }
    }
    scroll_to_cur();
}
void filemgr_launch(void) {
    Window *w = win_find(APP_FILEMGR);
    if (w) { win_focus(w); return; }
    w = win_create("File Manager", APP_FILEMGR, 4, 4, 310, 166, app_mem_kb(sizeof f + sizeof list + sizeof mark));
    if (!w) return;
    memset(&f, 0, sizeof f); clear_marks(); f.cur = -1; f.anchor = -1; f.lastclk = -1;
    w->draw = draw; w->mouse = mouse; w->key = key;
}
void filemgr_launch_dir(int idx) {                                               /* open the File Manager inside a folder (desktop folders) */
    filemgr_launch();
    Window *w = win_find(APP_FILEMGR);
    if (w && idx >= 0 && idx < MAX_FILES && fs_dir[idx].used && (fs_dir[idx].pad[0] & DE_DIR)) go_dir(idx + 1);
}
