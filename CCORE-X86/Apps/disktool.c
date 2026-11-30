/* CCORE v1.0 - disktool.c : Disk Tools
 *   Usage  disk model and size, files / folders / bytes, and how full each region of the disk is
 *   Map    one cell = 8 sectors, coloured by what lives there (system, file system, files, setup media, backups)
 *   Check  ScanDisk: verifies every directory entry, "Repair" fixes what it can (needs the admin password)
 *          also available in the Command Prompt as CHKDSK [/F]
 * disk_check() is the checker itself; it works on the directory the file system keeps in memory.                    */
#include "../System/DWM.h"

/* ---------- ScanDisk engine ---------- */
static void issue(void (*say)(const char *), const DirEntry *e, const char *what) {
    char b[48], *p = fmt_str(b, e->name[0] ? e->name : "(no name)"); p = fmt_str(p, ": "); fmt_str(p, what);
    if (say) say(b);
}
static int name_ok(const char *n) { if (!n[0]) return 0; for (int i = 0; n[i]; i++) if ((u8)n[i] < 33 || (u8)n[i] > 126) return 0; return 1; }
int disk_check(int repair, void (*say)(const char *line)) {
    int problems = 0, fixed = 0;
    if (!fs_ok) { if (say) say("No file system"); return 0; }
    for (int i = 0; i < MAX_FILES; i++) {
        DirEntry *e = &fs_dir[i];
        if (!e->used) continue;
        int isdir = (e->pad[0] & DE_DIR) != 0;
        if (!name_ok(e->name)) {
            problems++; issue(say, e, "bad name");
            if (repair) { for (int k = 0; e->name[k]; k++) if ((u8)e->name[k] < 33 || (u8)e->name[k] > 126) e->name[k] = '_'; if (!e->name[0]) { strcpy(e->name, "RECOVERED"); } fixed++; }
        }
        if (e->lba != (u32)(FS_DATA_LBA + i * FILE_SECT)) { problems++; issue(say, e, "bad LBA"); if (repair) { e->lba = FS_DATA_LBA + i * FILE_SECT; fixed++; } }
        if (e->size > FILE_MAXB) { problems++; issue(say, e, "size too big"); if (repair) { e->size = FILE_MAXB; fixed++; } }
        if (isdir && e->size) { problems++; issue(say, e, "folder has size"); if (repair) { e->size = 0; fixed++; } }
        int par = de_parent(e);
        if (par) {
            int bad = (par > MAX_FILES) || !fs_dir[par - 1].used || !(fs_dir[par - 1].pad[0] & DE_DIR) || par - 1 == i;
            if (bad) { problems++; issue(say, e, "bad parent"); if (repair) { de_set_parent(e, 0); fixed++; } }
            else {                                                       /* walk up: more steps than entries means a loop */
                int cur = par - 1, steps = 0;
                while (cur >= 0 && steps++ <= MAX_FILES) { int pp = de_parent(&fs_dir[cur]); if (!pp) break; cur = pp - 1; if (cur == i) { steps = MAX_FILES + 5; break; } }
                if (steps > MAX_FILES) { problems++; issue(say, e, "folder loop"); if (repair) { de_set_parent(e, 0); fixed++; } }
            }
        }
        for (int j = 0; j < i; j++)                                      /* duplicate names (the file system keeps names unique) */
            if (fs_dir[j].used && str_eq_nocase(fs_dir[j].name, e->name)) {
                problems++; issue(say, e, "duplicate name");
                if (repair) { char nm[NAME_MAX_LEN + 1]; e->name[0] = '~'; if (fs_unique_name(fs_dir[j].name, nm) == 0) { str_ncpy(e->name, nm, 20); fixed++; } else str_ncpy(e->name, fs_dir[j].name, 20); }
                break;
            }
    }
    if (repair && fixed) fs_dir_flush();
    if (say) { char b[40], *p = fmt_u(b, problems); p = fmt_str(p, problems == 1 ? " problem" : " problems"); if (repair) { p = fmt_str(p, ", "); p = fmt_u(p, fixed); p = fmt_str(p, " fixed"); } say(b); }
    return problems;
}

/* ---------- application ---------- */
enum { T_USAGE, T_MAP, T_CHECK };
#define NCELL 1024
static struct { int tab, nlines, top; u8 map[NCELL]; char line[12][40]; int mapped; } t;
static const u8 map_col[8] = { C_WHITE, C_BLUE, C_RED, C_GREEN, C_LGRAY, C_CYAN, C_MAGENTA, C_DGRAY };
enum { MC_UNUSED, MC_SYSTEM, MC_FSMETA, MC_FILE, MC_FREESLOT, MC_MEDIA, MC_BACKUP, MC_BKFREE };
static void collect(const char *s) { if (t.nlines < 12) { str_ncpy(t.line[t.nlines], s, 38); t.nlines++; } else { for (int i = 1; i < 12; i++) memcpy(t.line[i - 1], t.line[i], 40); str_ncpy(t.line[11], s, 38); } }
static int file_sector_used(u32 s) {                                     /* is sector s inside the data of an existing file? */
    if (s < FS_DATA_LBA || s >= FS_DATA_LBA + MAX_FILES * FILE_SECT) return 0;
    int i = (int)((s - FS_DATA_LBA) / FILE_SECT), k = (int)((s - FS_DATA_LBA) % FILE_SECT);
    return fs_dir[i].used && !(fs_dir[i].pad[0] & DE_DIR) && (u32)k < (fs_dir[i].size + 511) / 512;
}
static void build_map(void) {
    static DirEntry bdir[MAX_FILES]; BkInfo bi[BK_SLOTS]; int media = fs_media_present();
    for (int s = 0; s < BK_SLOTS; s++) { bk_info(s, &bi[s]); }
    for (int c = 0; c < NCELL; c++) {
        u32 s0 = (u32)c * 8; u8 cls = MC_UNUSED;
        if (s0 >= ata_sectors) { t.map[c] = MC_UNUSED; continue; }
        if (s0 <= KERNEL_SECTORS) cls = MC_SYSTEM;
        else if (s0 >= FS_SUPER_LBA && s0 <= FS_DIR_LBA + FS_DIR_SECTS) cls = MC_FSMETA;
        else if (s0 >= FS_DATA_LBA && s0 < FS_DATA_LBA + MAX_FILES * FILE_SECT) { cls = MC_FREESLOT; for (u32 k = 0; k < 8; k++) if (file_sector_used(s0 + k)) cls = MC_FILE; }
        else if (s0 >= MEDIA_BOOT_LBA && s0 < MEDIA_SETUP_LBA + KERNEL_SECTORS) cls = media ? MC_MEDIA : MC_UNUSED;
        else if (s0 >= BK_BASE && s0 < BK_BASE + BK_SLOTS * BK_SLOT_SECT) {
            int slot = (int)((s0 - BK_BASE) / BK_SLOT_SECT); u32 rel = s0 - BK_BASE - (u32)slot * BK_SLOT_SECT;
            cls = MC_BKFREE;
            if (bi[slot].valid) {
                if (rel < BK_DATA) cls = MC_BACKUP;
                else { int i = (int)((rel - BK_DATA) / 8); if (i < MAX_FILES) { static int loaded = -1; if (loaded != slot) { ata_read(BK_BASE + (u32)slot * BK_SLOT_SECT + BK_DIR, FS_DIR_SECTS, bdir); loaded = slot; }
                        if (bdir[i].used && !(bdir[i].pad[0] & DE_DIR) && (rel - BK_DATA) % 8 < (bdir[i].size + 511) / 512) cls = MC_BACKUP; } }
            }
        }
        t.map[c] = cls;
    }
    t.mapped = 1;
}
static void bar(int y, const char *lab, u32 used, u32 total, u8 col) {
    char b[24], *p;
    gfx_text(3, y, lab, C_BLACK);
    gfx_sunken(66, y - 1, 140, 10, C_WHITE);
    if (total) gfx_rect(68, y + 1, (int)(136 * used / total), 6, col);
    p = fmt_u(b, used); p = fmt_str(p, "/"); fmt_u(p, total); gfx_text_n(210, y, b, C_DGRAY, 11);
}
static void draw(Window *w) {
    (void)w;
    gfx_button(3, 3, 54, 13, "Usage", t.tab == T_USAGE); gfx_button(59, 3, 54, 13, "Map", t.tab == T_MAP); gfx_button(115, 3, 54, 13, "Check", t.tab == T_CHECK);
    char b[48], *p;
    if (t.tab == T_USAGE) {
        int files = 0, dirs = 0, quar = 0, sys = 0; u32 bytes = 0, secs = 0;
        for (int i = 0; i < MAX_FILES; i++) if (fs_dir[i].used) {
            if (fs_dir[i].pad[0] & DE_DIR) dirs++; else { files++; bytes += fs_dir[i].size; secs += (fs_dir[i].size + 511) / 512; }
            if (fs_dir[i].pad[0] & DE_QUAR) quar++;
            if (fs_dir[i].pad[0] & DE_SYS) sys++;
        }
        p = fmt_str(b, "Disk: "); fmt_str(p, ata_ok ? ata_model : "none"); gfx_text_n(3, 20, b, C_BLACK, 37);
        p = fmt_u(b, ata_sectors); p = fmt_str(p, " sectors = "); p = fmt_u(p, ata_sectors / 2048); fmt_str(p, " MB"); gfx_text_n(3, 29, b, C_BLACK, 37);
        p = fmt_u(b, files); p = fmt_str(p, " files, "); p = fmt_u(p, dirs); p = fmt_str(p, " folders, "); p = fmt_u(p, MAX_FILES - files - dirs); fmt_str(p, " free"); gfx_text_n(3, 38, b, C_BLACK, 37);
        p = fmt_u(b, bytes); p = fmt_str(p, " bytes in "); p = fmt_u(p, secs); fmt_str(p, " sectors"); gfx_text_n(3, 47, b, C_BLACK, 37);
        p = fmt_u(b, sys); p = fmt_str(p, " system, "); p = fmt_u(p, quar); fmt_str(p, " quarantined"); gfx_text_n(3, 56, b, C_DGRAY, 37);
        BkInfo bi[BK_SLOTS]; for (int s = 0; s < BK_SLOTS; s++) bk_info(s, &bi[s]);
        bar(70, "System", KERNEL_SECTORS + 1, KERNEL_SECTORS + 1, C_BLUE);
        bar(81, "FS meta", 1 + FS_DIR_SECTS, 1 + FS_DIR_SECTS, C_RED);
        bar(92, "Files", secs, MAX_FILES * FILE_SECT, C_GREEN);
        bar(103, "Setup", fs_media_present() ? 2 * KERNEL_SECTORS + 1 : 0, 2 * KERNEL_SECTORS + 1, C_CYAN);
        bar(114, "Backup 1", bi[0].valid ? bi[0].sectors : 0, BK_SLOT_SECT, C_MAGENTA);
        bar(125, "Backup 2", bi[1].valid ? bi[1].sectors : 0, BK_SLOT_SECT, C_MAGENTA);
        gfx_text(3, 140, "Region fill = sectors in use", C_DGRAY);
    } else if (t.tab == T_MAP) {
        if (!t.mapped) build_map();
        gfx_sunken(21, 19, 262, 70, C_WHITE);
        for (int c = 0; c < NCELL; c++) gfx_rect(24 + (c % 64) * 4, 22 + (c / 64) * 4, 4, 4, map_col[t.map[c]]);
        static const char *const lg[8] = { "Unused", "System", "File system", "Files", "Free file slot", "Setup media", "Backup", "Backup area" };
        for (int i = 0; i < 8; i++) { int x = 6 + (i % 2) * 150, y = 96 + (i / 2) * 11; gfx_rect(x, y, 8, 8, map_col[i]); gfx_frame(x, y, 8, 8, C_DGRAY); gfx_text_n(x + 12, y, lg[i], C_BLACK, 16); }
        gfx_text(3, 142, "1 cell = 8 sectors", C_DGRAY);
        gfx_button(203, 140, 62, 13, "Refresh", 0);
    } else {
        gfx_button(3, 20, 60, 13, "Scan", 0); gfx_button(65, 20, 66, 13, "Repair", 0);
        gfx_text(140, 23, "Repair needs admin", C_DGRAY);
        gfx_sunken(3, 36, 298, 12 * 9 + 4, C_WHITE);
        for (int i = 0; i < t.nlines; i++) gfx_text_n(6, 38 + i * 9, t.line[i], i == t.nlines - 1 ? C_BLUE : C_BLACK, 36);
        if (!t.nlines) gfx_text(6, 40, "Press Scan to check the disk", C_DGRAY);
    }
}
static void mouse(Window *w, int tt, int x, int y, int b) {
    (void)w; (void)b;
    if (tt != MOUSE_DOWN) return;
    if (ui_in(x, y, 3, 3, 54, 13)) t.tab = T_USAGE; else if (ui_in(x, y, 59, 3, 54, 13)) { t.tab = T_MAP; t.mapped = 0; } else if (ui_in(x, y, 115, 3, 54, 13)) t.tab = T_CHECK;
    else if (t.tab == T_MAP && ui_in(x, y, 203, 140, 62, 13)) t.mapped = 0;
    else if (t.tab == T_CHECK) {
        if (ui_in(x, y, 3, 20, 60, 13)) { t.nlines = 0; disk_check(0, collect); }
        else if (ui_in(x, y, 65, 20, 66, 13)) {
            int sv; if (!dwm_sudo_enter("Repair the file system", &sv)) return;
            t.nlines = 0; disk_check(1, collect); dwm_sudo_leave(sv);
        }
    }
}
static void key(Window *w, int k) { if (k == KEY_ESC) win_close(w); }
void disktool_launch(void) {
    Window *w = win_find(APP_DISKTOOL);
    if (w) { win_focus(w); return; }
    w = win_create("Disk Tools", APP_DISKTOOL, 10, 4, 304, 166, app_mem_kb(sizeof t + MAX_FILES * 32));
    if (!w) return;
    memset(&t, 0, sizeof t);
    w->draw = draw; w->mouse = mouse; w->key = key;
}
