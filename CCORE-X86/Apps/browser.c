/* CCORE v1.1 - browser.c : Web Browser.
 *   - SECURITY WARNING on every start: the user must confirm before any page is opened.
 *   - Pages: http://host[:port]/path (plain HTTP, no TLS), ccore://home | help | about, file://NAME (CFS file).
 *   - Small HTML renderer: text, headings, paragraphs, lists, links (click), entities. Scripts, styles, images are ignored.
 *   - Every downloaded page is scanned by the antivirus (when real-time protection is on) before it is shown.
 *   Keys: Enter = go, Ctrl+L = address bar, F5 = reload, Backspace (page) = back, Up/Down/PgUp/PgDn/Home/End scroll, Esc = stop.  */
#include "../System/DWM.h"

#define PGMAX 24576
#define COLS_MAX 100
#define LINES_MAX 240
#define NLINKS 24
#define HIST 8
enum { M_WARN, M_PAGE };
static struct {
    int urlsel, mode, loading, top, cols, rows, urlfocus, hl, hn, nlink, nl, col, lastsp, inlink, head, ls_cur, le_cur, lnk_line, wrapw, pre;
    char url[100], title[40], status[44], hist[HIST][100], hrefs[NLINKS][84], cur[COLS_MAX + 1];
    char lines[LINES_MAX][COLS_MAX + 1];
    u8 ls[LINES_MAX], le[LINES_MAX], lk[LINES_MAX], hd[LINES_MAX];
    int plen, is_html, secure;
} b;
static u8 pg[PGMAX];

/* ---------- built-in pages ---------- */
static const char home_html[] = "<title>CCORE Home</title><h1>CCORE Browser</h1><p>Type an address above, for example:<br>http://10.0.2.2:8000/<p>Built-in pages:"
    "<br><a href=ccore://help>Help and network setup</a><br><a href=ccore://about>About this browser</a><br><a href=file://README.TXT>README.TXT (on the disk)</a>";
static const char help_html[] = "<title>Help</title><h1>Network setup</h1><p>CCORE has an RTL8139 driver and a small TCP/IP stack. The address is fixed for QEMU user-mode networking: "
    "10.0.2.15, gateway 10.0.2.2, DNS 10.0.2.3.<p>Start QEMU with:<br>-nic user,model=rtl8139<br>(make run does this.)<p>Only http:// works. There is no TLS, so https:// sites cannot be opened. "
    "Do not type passwords here.<p>The host PC is reachable as 10.0.2.2, for example a local web server: http://10.0.2.2:8000/<p><a href=ccore://home>Back to home</a>";
static const char about_html[] = "<title>About</title><h1>CCORE Browser 1.1</h1><p>A tiny text browser for CCORE X86.<ul><li>HTTP/1.0 over the built-in TCP/IP stack<li>Pages are scanned by the Antivirus<li>Scripts, styles and images are ignored</ul>"
    "<p><a href=ccore://home>Back to home</a>";

/* ---------- HTML -> text lines ---------- */
static int lc(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
static void flush_line(void) {
    if (b.nl >= LINES_MAX) { b.col = 0; return; }
    memcpy(b.lines[b.nl], b.cur, b.col); b.lines[b.nl][b.col] = 0;
    b.ls[b.nl] = b.ls_cur >= 0 ? b.ls_cur : 255; b.le[b.nl] = b.le_cur; b.lk[b.nl] = b.ls_cur >= 0 ? b.lnk_line : 0; b.hd[b.nl] = b.head;
    b.nl++; b.col = 0; b.ls_cur = -1;
    if (b.inlink) { b.ls_cur = 0; b.le_cur = 0; b.lnk_line = b.inlink; }
}
static void blank(void) { if (b.col) flush_line(); if (b.nl && b.lines[b.nl - 1][0] && b.nl < LINES_MAX) { b.cur[0] = 0; flush_line(); } }
static void put(int c) {
    if (c == '\n') { flush_line(); return; }
    if (c == '\t') c = ' ';
    if (c < 32 || c > 126) c = '?';
    if (c == ' ' && !b.pre) { if (!b.col || b.lastsp) return; b.lastsp = 1; } else b.lastsp = 0;
    if (b.col >= b.wrapw) {
        int sp = b.col - 1; while (sp > 0 && b.cur[sp] != ' ') sp--;
        if (sp > 0 && !b.pre) {                                   /* wrap at the last space; the rest of the word moves to the next line */
            int rest = b.col - sp - 1, ols = b.ls_cur, ole = b.le_cur, olk = b.lnk_line;
            char tmp[COLS_MAX]; memcpy(tmp, b.cur + sp + 1, rest); b.col = sp;
            if (ols >= sp) b.ls_cur = -1; else if (ols >= 0 && ole > sp) b.le_cur = sp;
            flush_line(); memcpy(b.cur, tmp, rest); b.col = rest;
            if (ols >= 0 && ole > sp + 1) { b.ls_cur = ols > sp + 1 ? ols - sp - 1 : 0; b.le_cur = ole - sp - 1; b.lnk_line = olk; }
            else if (b.inlink) { b.ls_cur = 0; b.le_cur = rest; b.lnk_line = b.inlink; }
        } else flush_line();
        if (c == ' ' && !b.col) return;
    }
    b.cur[b.col++] = c;
    if (b.inlink) { if (b.ls_cur < 0) { b.ls_cur = b.col - 1; b.lnk_line = b.inlink; } b.le_cur = b.col; }
}
static void puts_(const char *s) { while (*s) put(*s++); }
static int starts(const u8 *p, const u8 *e, const char *s) { while (*s) { if (p >= e || lc(*p) != *s) return 0; p++; s++; } return 1; }
static void layout(void) {
    b.nl = 0; b.col = 0; b.lastsp = 0; b.inlink = 0; b.head = 0; b.ls_cur = -1; b.pre = 0; b.nlink = 0; b.title[0] = 0;
    b.wrapw = b.cols > COLS_MAX ? COLS_MAX : b.cols;
    const u8 *p = pg, *e = pg + b.plen;
    if (!b.is_html) { b.pre = 1; for (; p < e; p++) put(*p == '\r' ? ' ' : *p); if (b.col) flush_line(); return; }
    while (p < e) {
        if (*p != '<') {
            if (*p == '&') {                                                              /* entities */
                if (starts(p, e, "&amp;")) { put('&'); p += 5; continue; }
                if (starts(p, e, "&lt;")) { put('<'); p += 4; continue; }
                if (starts(p, e, "&gt;")) { put('>'); p += 4; continue; }
                if (starts(p, e, "&quot;")) { put('"'); p += 6; continue; }
                if (starts(p, e, "&nbsp;")) { put(' '); p += 6; continue; }
                if (p + 2 < e && p[1] == '#') { int v = 0; const u8 *q = p + 2; while (q < e && *q >= '0' && *q <= '9') v = v * 10 + *q++ - '0'; if (q < e && *q == ';') q++; put(v); p = q; continue; }
            }
            if (*p == '\r' || (*p == '\n' && !b.pre)) put(' '); else put(*p);
            p++; continue;
        }
        p++;
        if (starts(p, e, "!--")) { while (p < e && !starts(p, e, "-->")) p++; p += 3; continue; }
        int close = 0; if (p < e && *p == '/') { close = 1; p++; }
        char nm[8]; int n = 0; while (p < e && *p != '>' && *p != ' ' && *p != '/' && *p != '\n' && *p != '\r' && n < 7) nm[n++] = lc(*p++); nm[n] = 0;
        const u8 *tag_end = p; while (tag_end < e && *tag_end != '>') tag_end++;
        if (!close && (!strcmp(nm, "script") || !strcmp(nm, "style"))) { const char *cl = nm[1] == 'c' ? "</script" : "</style"; while (p < e && !starts(p, e, cl)) p++; while (p < e && *p != '>') p++; p++; continue; }
        if (!strcmp(nm, "title")) {
            if (!close) { int k = 0; p = tag_end + 1; while (p < e && *p != '<' && k < 39) { char ch = *p++; b.title[k++] = (ch == '\n' || ch == '\r') ? ' ' : ch; } b.title[k] = 0; p = tag_end + 1 + k; continue; }
        } else if (!strcmp(nm, "a")) {
            if (close) b.inlink = 0;
            else {
                const u8 *q = p; int found = 0;
                for (; q + 5 < tag_end; q++) if (starts(q, tag_end, "href=")) { found = 1; q += 5; break; }
                if (found && b.nlink < NLINKS) {
                    char qc = (*q == '"' || *q == '\'') ? *q++ : 0; int k = 0;
                    while (q < tag_end && k < 83 && (qc ? *q != qc : (*q != ' ' && *q != '"'))) b.hrefs[b.nlink][k++] = *q++;
                    b.hrefs[b.nlink][k] = 0; b.nlink++; b.inlink = b.nlink;
                    if (b.ls_cur < 0) { b.ls_cur = b.col; b.le_cur = b.col; b.lnk_line = b.inlink; }
                }
            }
        } else if (nm[0] == 'h' && nm[1] >= '1' && nm[1] <= '6' && !nm[2]) { blank(); b.head = !close; if (close) blank(); }
        else if (!strcmp(nm, "p") || !strcmp(nm, "div") || !strcmp(nm, "ul") || !strcmp(nm, "ol") || !strcmp(nm, "table")) blank();
        else if (!strcmp(nm, "br") || !strcmp(nm, "tr")) { if (b.col) flush_line(); else { b.cur[0] = 0; flush_line(); } }
        else if (!strcmp(nm, "li")) { if (!close) { if (b.col) flush_line(); puts_("* "); } }
        else if (!strcmp(nm, "hr")) { if (b.col) flush_line(); for (int i = 0; i < b.wrapw; i++) b.cur[b.col++] = '-'; flush_line(); }
        else if (!strcmp(nm, "pre")) { if (b.col) flush_line(); b.pre = !close; }
        p = tag_end + 1;
    }
    if (b.col) flush_line();
}

/* ---------- navigation ---------- */
static void set_status(const char *s) { str_ncpy(b.status, s, 44); }
static void show_message(const char *title, const char *l1, const char *l2) {
    char t[200], *p = fmt_str(t, "<h1>"); p = fmt_str(p, title); p = fmt_str(p, "</h1><p>"); p = fmt_str(p, l1); p = fmt_str(p, "<p>"); p = fmt_str(p, l2); p = fmt_str(p, "<p><a href=ccore://home>Home</a>");
    b.plen = (int)(p - t); memcpy(pg, t, b.plen); b.is_html = 1; b.top = 0; str_ncpy(b.title, title, 40);
}
static void parse_url(const char *u, char *host, int *port, char *path) {                    /* u starts after "http://" */
    int i = 0; *port = 80;
    while (u[i] && u[i] != '/' && u[i] != ':' && i < 47) { host[i] = u[i]; i++; } host[i] = 0;
    if (u[i] == ':') { i++; int v = 0; while (u[i] >= '0' && u[i] <= '9') v = v * 10 + u[i++] - '0'; if (v > 0 && v < 65536) *port = v; }
    str_ncpy(path, u[i] ? u + i : "/", 90);
}
static int blocked;
static void finish(void) {                                                                    /* a page is in pg[] */
    b.is_html = 0; blocked = 0;
    for (int i = 0; i < b.plen && i < 400; i++) if (pg[i] == '<' && (starts(pg + i + 1, pg + b.plen, "html") || starts(pg + i + 1, pg + b.plen, "!doc") || starts(pg + i + 1, pg + b.plen, "h1") || starts(pg + i + 1, pg + b.plen, "title") || starts(pg + i + 1, pg + b.plen, "body") || starts(pg + i + 1, pg + b.plen, "p>") || starts(pg + i + 1, pg + b.plen, "a "))) b.is_html = 1;
    const char *threat;
    if (av_rt_on() && av_scan_buf(pg, b.plen, "", &threat)) { av_log("BLOCK", b.url, threat); show_message("Blocked by Antivirus", "This page contains a known threat and was not displayed:", threat); blocked = 1; }
    b.top = 0; b.cols = 0;                                                                    /* force a re-layout in draw() */
}
static void go(const char *url, int push);
static void load(const char *url) {
    char host[48], path[96], loc[96]; int port, status = 0;
    b.loading = 1; b.top = 0;
    str_ncpy(b.url, url, 100); b.secure = 0; b.title[0] = 0;
    if (starts((const u8 *)url, (const u8 *)url + 12, "ccore://") || (url[0] == 'c' && url[1] == 'c')) {
        const char *s = url + 8; const char *page = !strcmp(s, "help") ? help_html : !strcmp(s, "about") ? about_html : home_html;
        b.plen = strlen(page); memcpy(pg, page, b.plen); finish(); set_status("Local page"); b.loading = 0; return;
    }
    if (starts((const u8 *)url, (const u8 *)url + 8, "file://")) {
        int i = fs_find(url + 7);
        if (i < 0 || (fs_dir[i].pad[0] & (DE_DIR | DE_QUAR))) show_message("File not found", url + 7, "No such file on the CCORE disk.");
        else { int n = fs_read(i, pg, PGMAX - 1); b.plen = n < 0 ? 0 : n; }
        finish(); set_status("File"); b.loading = 0; return;
    }
    if (starts((const u8 *)url, (const u8 *)url + 8, "https://")) {
        show_message("HTTPS is not supported", "CCORE has no TLS (encryption) support, so https:// pages cannot be opened.", "Try an http:// address."); finish(); set_status("Error"); b.loading = 0; return;
    }
    const char *u = starts((const u8 *)url, (const u8 *)url + 8, "http://") ? url + 7 : url;
    parse_url(u, host, &port, path);
    for (int hop = 0; hop < 4; hop++) {
        char st[44], *p = fmt_str(st, "Loading "); str_ncpy(p, host, 20); set_status(st);
        b.plen = net_http_get(host, port, path, pg, PGMAX, &status, loc, sizeof loc, dwm_busy_poll);
        if (b.plen >= 0 && status >= 300 && status < 400 && loc[0]) {
            if (loc[0] == '/') str_ncpy(path, loc, 90);
            else if (starts((const u8 *)loc, (const u8 *)loc + 8, "http://")) { parse_url(loc + 7, host, &port, path); }
            else break;
            continue;
        }
        break;
    }
    b.secure = 0;
    if (b.plen < 0) { show_message("Cannot open page", net_err(b.plen), host); set_status("Error"); }
    else { char st[44], *p = fmt_str(st, "Done, HTTP "); fmt_u(p, status); set_status(st); }
    finish(); if (blocked) set_status("Blocked by the Antivirus"); b.loading = 0;
}
static void go(const char *url, int push) {
    if (push && b.url[0] && b.hn < HIST) { str_ncpy(b.hist[b.hn++], b.url, 100); }
    else if (push && b.url[0]) { for (int i = 1; i < HIST; i++) memcpy(b.hist[i - 1], b.hist[i], 100); str_ncpy(b.hist[HIST - 1], b.url, 100); }
    load(url);
    str_ncpy(b.url, url, 100); b.hl = strlen(b.url);
}
static int has_scheme(const char *h) { for (; *h; h++) if (h[0] == ':' && h[1] == '/' && h[2] == '/') return 1; return 0; }
static void go_link(const char *h) {
    char u[100];
    if (!h[0] || h[0] == '#' || starts((const u8 *)h, (const u8 *)h + 7, "mailto:")) return;
    if (strlen(h) > 7 && (h[0] == 'h' || h[0] == 'c' || h[0] == 'f') && has_scheme(h)) { go(h, 1); return; }
    char host[48], path[96]; int port;
    const char *base = starts((const u8 *)b.url, (const u8 *)b.url + 8, "http://") ? b.url + 7 : b.url;
    parse_url(base, host, &port, path);
    char *p = fmt_str(u, "http://"); p = fmt_str(p, host); if (port != 80) { *p++ = ':'; p = fmt_u(p, port); }
    if (h[0] == '/') { fmt_str(p, h); }
    else { int l = strlen(path); while (l > 0 && path[l - 1] != '/') l--; path[l] = 0; p = fmt_str(p, path[0] ? path : "/"); str_ncpy(p, h, 100 - (int)(p - u)); }
    go(u, 1);
}

/* ---------- window ---------- */
static void warn_draw(Window *w) {
    gfx_rect(0, 0, w->cw, 14, C_RED); gfx_text((w->cw - 16 * 8) / 2, 3, "SECURITY WARNING", C_WHITE);
    static const char *const t[] = { "You are about to use the Internet.", "", "- Pages are NOT encrypted (http).", "- Never enter passwords or card data.",
        "- CCORE is experimental and is not", "  a secure browser.", "- Pages are scanned by the Antivirus", "  before they are shown." };
    for (int i = 0; i < 8; i++) gfx_text_n(8, 22 + i * 10, t[i], i ? C_BLACK : C_RED, 36);
    int bx = (w->cw - 160) / 2;
    gfx_button(bx, w->ch - 30, 76, 18, "Continue", 0); gfx_button(bx + 84, w->ch - 30, 76, 18, "Cancel", 0);
}
static void draw(Window *w) {
    if (b.mode == M_WARN) { warn_draw(w); return; }
    int cols = (w->cw - 20) / 8, rows = (w->ch - 48) / 9;
    if (cols > COLS_MAX) cols = COLS_MAX;
    if (rows < 1) rows = 1;
    if (cols != b.cols && !b.loading) { b.cols = cols; layout(); }
    b.rows = rows;
    gfx_button(2, 2, 38, 14, "Back", 0);
    gfx_sunken(44, 3, w->cw - 90, 12, b.urlfocus && b.urlsel ? C_LCYAN : C_WHITE);
    int uc = (w->cw - 96) / 8; gfx_text_n(47, 5, b.hl > uc ? b.url + (b.hl - uc) : b.url, C_BLACK, uc);
    if (b.urlfocus && ((sys_ticks / 50) & 1)) gfx_vline(47 + (b.hl > uc ? uc : b.hl) * 8, 5, 8, C_BLACK);
    gfx_button(w->cw - 42, 2, 40, 14, "Go", 0);
    int local = b.url[0] == 'c' || b.url[0] == 'f';
    gfx_text(4, 19, local ? "Local page" : "NOT SECURE: plain http", local ? C_GREEN : C_RED);
    gfx_sunken(2, 30, w->cw - 4, rows * 9 + 4, C_WHITE);
    for (int i = 0; i < rows && b.top + i < b.nl; i++) {
        int li = b.top + i, y = 32 + i * 9;
        gfx_text_n(6, y, b.lines[li], b.hd[li] ? C_MAGENTA : C_BLACK, cols);
        if (b.ls[li] != 255 && b.le[li] > b.ls[li]) {
            int x = 6 + b.ls[li] * 8, wd = (b.le[li] - b.ls[li]) * 8;
            gfx_rect(x, y, wd, 8, C_WHITE); gfx_text_n(x, y, b.lines[li] + b.ls[li], C_BLUE, b.le[li] - b.ls[li]); gfx_hline(x, y + 8, wd, C_BLUE);
        }
    }
    gfx_vscroll(w->cw - 14, 31, 12, rows * 9 + 2, b.top, b.nl, rows);
    gfx_text_n(4, w->ch - 12, b.loading ? "Loading... (Esc cancels)" : b.status, b.loading ? C_RED : C_DGRAY, (w->cw - 8) / 8);
    char t[32] = "Browser"; if (b.title[0]) { char *p = fmt_str(t, "Browser - "); str_ncpy(p, b.title, 32 - 10); }
    str_ncpy(w->title, t, 32);
}
static void scroll_to(int t) { int m = b.nl - b.rows; if (m < 0) m = 0; b.top = t < 0 ? 0 : t > m ? m : t; }
static void navigate_input(void) { if (b.hl) { b.urlfocus = 0; go(b.url, 1); } }
static void back(void) { if (b.hn > 0) { char u[100]; str_ncpy(u, b.hist[--b.hn], 100); go(u, 0); } }
static void mouse(Window *w, int t, int x, int y, int btn) {
    (void)btn;
    if (t != MOUSE_DOWN) return;
    if (b.mode == M_WARN) {
        int bx = (w->cw - 160) / 2;
        if (ui_in(x, y, bx, w->ch - 30, 76, 18)) { b.mode = M_PAGE; go("ccore://home", 0); }
        else if (ui_in(x, y, bx + 84, w->ch - 30, 76, 18)) win_close(w);
        return;
    }
    if (ui_in(x, y, 2, 2, 38, 14)) back();
    else if (ui_in(x, y, w->cw - 42, 2, 40, 14)) navigate_input();
    else if (ui_in(x, y, 44, 3, w->cw - 90, 12)) b.urlfocus = b.urlsel = 1;
    else if (ui_in(x, y, w->cw - 14, 31, 12, b.rows * 9 + 2)) scroll_to(y < 31 + (b.rows * 9) / 2 ? b.top - b.rows : b.top + b.rows);
    else if (ui_in(x, y, 2, 30, w->cw - 16, b.rows * 9 + 4)) {
        b.urlfocus = 0; int li = b.top + (y - 32) / 9;
        if (li >= 0 && li < b.nl && b.lk[li]) { char h[84]; str_ncpy(h, b.hrefs[b.lk[li] - 1], 84); go_link(h); }
    }
}
static void key(Window *w, int k) {
    if (b.mode == M_WARN) { if (k == KEY_ENTER) { b.mode = M_PAGE; go("ccore://home", 0); } else if (k == KEY_ESC) win_close(w); return; }
    if (k == KEY_CTRL('l')) { b.urlfocus = b.urlsel = 1; return; }
    if (k == KEY_F5) { char u[100]; str_ncpy(u, b.url, 100); go(u, 0); return; }
    if (b.urlfocus) {
        if (k == KEY_ENTER) navigate_input();
        else if (k == KEY_ESC) b.urlfocus = 0;
        else if (k == KEY_BS) { if (b.urlsel) { b.url[0] = 0; b.hl = 0; b.urlsel = 0; } else if (b.hl) b.url[--b.hl] = 0; }
        else if (k >= 32 && k < 127) { if (b.urlsel) { b.url[0] = 0; b.hl = 0; b.urlsel = 0; } if (b.hl < 98) { b.url[b.hl++] = k; b.url[b.hl] = 0; } }
        return;
    }
    if (k == KEY_DOWN) scroll_to(b.top + 1); else if (k == KEY_UP) scroll_to(b.top - 1);
    else if (k == KEY_PGDN || k == ' ') scroll_to(b.top + b.rows); else if (k == KEY_PGUP) scroll_to(b.top - b.rows);
    else if (k == KEY_HOME) scroll_to(0); else if (k == KEY_END) scroll_to(b.nl);
    else if (k == KEY_BS) back();
    else if (k == KEY_ESC) win_close(w);
    else if (k == KEY_ENTER) b.urlfocus = b.urlsel = 1;
}
void browser_launch(void) {
    Window *w = win_find(APP_BROWSER);
    if (w) { win_focus(w); return; }
    w = win_create("Browser", APP_BROWSER, 6, 4, 304, 166, app_mem_kb(sizeof b + sizeof pg));
    if (!w) return;
    memset(&b, 0, sizeof b); b.mode = M_WARN;
    w->draw = draw; w->mouse = mouse; w->key = key;
}
