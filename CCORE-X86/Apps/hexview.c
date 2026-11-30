/* CCORE v1.0 - hexview.c : hex viewer for files and raw disk sectors (read only)
 *   Open  type a file name, Enter          Disk  type a sector number (LBA, decimal): shows 8 sectors = 4096 bytes
 *   Go    jump to a hex offset             Find  search ASCII text from the current row on
 *   PgUp / PgDn / arrows / Home / End scroll; in disk mode PgDn past the end loads the next 8 sectors
 *   Each row: offset, 8 bytes in hex, the same 8 bytes as text. Quarantined files cannot be opened.                  */
#include "../System/DWM.h"

#define VBUF 4096
#define ROWS 12
#define BPR 8
enum { M_NONE, M_OPEN, M_DISK, M_GO, M_FIND };
static struct { u8 buf[VBUF]; int len, top, mode, isdisk, mstart, mlen; u32 lba; char in[24], name[NAME_MAX_LEN + 1], msg[28]; int inl; } h;
static void say(const char *m) { str_ncpy(h.msg, m, 28); }
static int hexval(int ch) { return ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1; }
static void load_file(const char *name) {
    int i = fs_find(name);
    if (i < 0) { say("File not found"); return; }
    if (fs_dir[i].pad[0] & DE_DIR) { say("That is a folder"); return; }
    int n = fs_read(i, h.buf, VBUF);
    if (n == -6) { say("Quarantined (antivirus)"); return; }
    if (n < 0) { say("Read failed"); return; }
    h.len = n; h.isdisk = 0; h.top = 0; h.mlen = 0; str_ncpy(h.name, name, NAME_MAX_LEN + 1); say("Loaded");
}
static void load_disk(u32 lba) {
    if (!ata_ok) { say("No disk"); return; }
    if (lba + 8 > ata_sectors) lba = ata_sectors > 8 ? ata_sectors - 8 : 0;
    if (ata_read(lba, 8, h.buf)) { say("Disk read error"); return; }
    h.len = VBUF; h.isdisk = 1; h.lba = lba; h.top = 0; h.mlen = 0; say("Sector read");
}
static void goto_row(int row) {
    int rows = (h.len + BPR - 1) / BPR;
    if (row < 0) row = 0;
    if (row > rows - 1) row = rows - 1 > 0 ? rows - 1 : 0;
    h.top = row;
}
static void page(int dir) {
    int rows = (h.len + BPR - 1) / BPR;
    if (dir > 0 && h.top + ROWS >= rows) { if (h.isdisk && h.lba + 8 < ata_sectors) { load_disk(h.lba + 8); return; } goto_row(rows); return; }
    if (dir < 0 && h.top == 0 && h.isdisk && h.lba >= 8) { load_disk(h.lba - 8); goto_row((h.len + BPR - 1) / BPR - ROWS); return; }
    goto_row(h.top + dir * ROWS);
}
static void apply_input(void) {
    h.in[h.inl] = 0;
    if (h.mode == M_OPEN) { if (h.inl) { for (int i = 0; h.in[i]; i++) if (h.in[i] >= 'a' && h.in[i] <= 'z') h.in[i] -= 32; load_file(h.in); } }
    else if (h.mode == M_DISK) { u32 v = 0; for (int i = 0; i < h.inl; i++) if (h.in[i] >= '0' && h.in[i] <= '9') v = v * 10 + (h.in[i] - '0'); load_disk(v); }
    else if (h.mode == M_GO) { int v = 0; for (int i = 0; i < h.inl; i++) { int x = hexval(h.in[i]); if (x >= 0) v = v * 16 + x; } if (v >= h.len) v = h.len ? h.len - 1 : 0; goto_row(v / BPR); say("Jumped"); }
    else if (h.mode == M_FIND && h.inl) {
        int start = (h.top + 1) * BPR; if (h.mlen) start = h.mstart + 1;
        for (int s = 0; s < h.len; s++) {
            int i = (start + s) % h.len, k = 0;
            while (k < h.inl && i + k < h.len && h.buf[i + k] == (u8)h.in[k]) k++;
            if (k == h.inl) { h.mstart = i; h.mlen = h.inl; goto_row(i / BPR); say("Found"); h.mode = M_NONE; return; }
        }
        say("Not found");
    }
    h.mode = M_NONE; h.inl = 0;
}
static void start_input(int mode) { h.mode = mode; h.inl = 0; h.in[0] = 0; say(""); }
static void draw(Window *w) {
    (void)w;
    gfx_button(3, 3, 38, 13, "Open", h.mode == M_OPEN); gfx_button(43, 3, 38, 13, "Disk", h.mode == M_DISK); gfx_button(83, 3, 30, 13, "Go", h.mode == M_GO);
    gfx_button(115, 3, 38, 13, "Find", h.mode == M_FIND); gfx_button(155, 3, 46, 13, "PgUp", 0); gfx_button(203, 3, 46, 13, "PgDn", 0);
    static const char *const lab[5] = { "", "File:", "LBA:", "Hex:", "Text:" };
    if (h.mode) {
        gfx_text(3, 21, lab[h.mode], C_BLACK); gfx_sunken(46, 18, 150, 13, C_YELLOW); gfx_text_n(49, 21, h.in, C_BLACK, 17);
        if ((sys_ticks / 50) & 1) gfx_vline(49 + h.inl * 8, 20, 9, C_BLACK);
        gfx_text_n(200, 21, h.msg, C_BLUE, 12);
    } else gfx_text_n(3, 21, h.msg[0] ? h.msg : "Click Open or Disk", C_BLUE, 37);
    char b[48], *p;
    if (h.len == 0) { gfx_text(3, 36, "Nothing open", C_DGRAY); return; }
    if (h.isdisk) { p = fmt_str(b, "DISK sector "); p = fmt_u(p, h.lba); p = fmt_str(p, " .. "); p = fmt_u(p, h.lba + 7); fmt_str(p, " (4096 B)"); }
    else { p = fmt_str(b, "FILE "); p = fmt_str(p, h.name); p = fmt_str(p, "  "); p = fmt_u(p, h.len); fmt_str(p, " bytes"); }
    gfx_text_n(3, 34, b, C_DGRAY, 37);
    for (int r = 0; r < ROWS; r++) {
        int row = h.top + r, off = row * BPR, y = 44 + r * 9;
        if (off >= h.len) break;
        fmt_hex(b, off, 4); gfx_text(4, y, b, C_BLUE);
        for (int k = 0; k < BPR; k++) {
            int i = off + k; if (i >= h.len) break;
            int hit = h.mlen && i >= h.mstart && i < h.mstart + h.mlen;
            u8 v = h.buf[i]; char hx[3]; fmt_hex(hx, v, 2);
            if (hit) gfx_rect(4 + (5 + k * 3) * 8 - 1, y - 1, 17, 9, C_RED);
            gfx_text(4 + (5 + k * 3) * 8, y, hx, hit ? C_WHITE : C_BLACK);
            char ch[2] = { v >= 32 && v < 127 ? (char)v : '.', 0 };
            if (hit) gfx_rect(4 + (29 + k) * 8, y - 1, 8, 9, C_RED);
            gfx_text(4 + (29 + k) * 8, y, ch, hit ? C_WHITE : (v >= 32 && v < 127 ? C_BLACK : C_DGRAY));
        }
    }
    p = fmt_str(b, "Offset 0x"); p = fmt_hex(p, h.top * BPR, 4); p = fmt_str(p, " of 0x"); fmt_hex(p, h.len, 4);
    gfx_text_n(3, 153, b, C_DGRAY, 37);
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b;
    if (t != MOUSE_DOWN) return;
    if (ui_in(x, y, 3, 3, 38, 13)) start_input(M_OPEN); else if (ui_in(x, y, 43, 3, 38, 13)) start_input(M_DISK);
    else if (ui_in(x, y, 83, 3, 30, 13)) start_input(M_GO); else if (ui_in(x, y, 115, 3, 38, 13)) start_input(M_FIND);
    else if (ui_in(x, y, 155, 3, 46, 13)) page(-1); else if (ui_in(x, y, 203, 3, 46, 13)) page(1);
}
static void key(Window *w, int k) {
    (void)w;
    if (h.mode) {
        if (k == KEY_ESC) { h.mode = M_NONE; h.inl = 0; }
        else if (k == KEY_ENTER) apply_input();
        else if (k == KEY_BS) { if (h.inl) h.inl--; }
        else if (k >= 32 && k < 127 && h.inl < 20) h.in[h.inl++] = k;
        return;
    }
    if (k == KEY_UP) goto_row(h.top - 1); else if (k == KEY_DOWN) goto_row(h.top + 1);
    else if (k == KEY_PGUP) page(-1); else if (k == KEY_PGDN) page(1);
    else if (k == KEY_HOME) goto_row(0); else if (k == KEY_END) goto_row((h.len + BPR - 1) / BPR - ROWS);
    else if (k == KEY_CTRL('o')) start_input(M_OPEN); else if (k == KEY_CTRL('g')) start_input(M_GO); else if (k == KEY_CTRL('f')) start_input(M_FIND);
}
void hexview_launch(void) {
    Window *w = win_find(APP_HEXVIEW);
    if (w) { win_focus(w); return; }
    w = win_create("Hex Viewer", APP_HEXVIEW, 8, 4, 304, 166, app_mem_kb(sizeof h));
    if (!w) return;
    memset(&h, 0, sizeof h);
    w->draw = draw; w->mouse = mouse; w->key = key;
}
void hexview_open(const char *name) { hexview_launch(); load_file(name); }
