/* CCORE v1.1 - recovery.c : backup / restore engine + Recovery Mode (F8 / F4 during boot)
 *
 * Backup slot layout (BK_SLOTS slots, BK_SLOT_SECT sectors each, starting at BK_BASE):
 *   +0 header | +1 boot sector | +2..+257 kernel | +258 superblock | +259..+274 directory | +280 + i*8 data of file i
 * Only the data of files that really exist is copied, so a backup of a small system is only a few hundred sectors.
 *
 * Recovery Mode (reached by pressing F8 or F4 repeatedly while the boot screens run):
 *   1. Reinstall CCORE from an existing backup (asks for the administrator password)
 *   2. Format the disk and reinstall from the installation media (Setup payload at MEDIA_*_LBA)
 */
#include "DWM.h"

#define BKMAGIC 0x504B4B42u
typedef struct { u32 magic, version; u16 y, mo, d, h, mi, pad; u32 nfiles, sectors, khash; } BkHdr;

static u8 iobuf[16 * 512] __attribute__((aligned(4)));
static DirEntry tmpdir[MAX_FILES];
static const char *bk_title = "Working...";
static u32 bk_lba(int slot) { return BK_BASE + (u32)slot * BK_SLOT_SECT; }
static int disk_big_enough(void) { return ata_ok && ata_sectors >= BK_BASE + BK_SLOTS * BK_SLOT_SECT; }

static int copy_secs(u32 src, u32 dst, u32 count, u32 *done, u32 total, void (*prog)(int)) {
    while (count) {
        u32 n = count > 16 ? 16 : count;
        if (ata_read(src, n, iobuf) || ata_write(dst, n, iobuf)) return -3;
        src += n; dst += n; count -= n; *done += n;
        if (prog) prog(total ? (int)(*done * 100 / total) : 100);
    }
    return 0;
}
static u32 file_secs(const DirEntry *d) { return (d->used && !(d->pad[0] & DE_DIR) && d->size) ? (d->size + 511) / 512 : 0; }

int bk_info(int slot, BkInfo *o) {
    static u8 sec[512] __attribute__((aligned(4)));
    memset(o, 0, sizeof *o);
    if (slot < 0 || slot >= BK_SLOTS || !disk_big_enough() || ata_read(bk_lba(slot), 1, sec)) return 0;
    const BkHdr *h = (const BkHdr *)sec;
    if (h->magic != BKMAGIC || h->version != 3) return 0;          /* version 1 and 2 backups (CCORE 0.x / 1.0) used another layout */
    o->valid = 1; o->y = h->y; o->mo = h->mo; o->d = h->d; o->h = h->h; o->mi = h->mi; o->nfiles = h->nfiles; o->sectors = h->sectors;
    return 1;
}
int bk_delete(int slot) {
    if (slot < 0 || slot >= BK_SLOTS || !disk_big_enough()) return -1;
    memset(iobuf, 0, 512);
    return ata_write(bk_lba(slot), 1, iobuf) ? -3 : 0;
}

void bk_progress_draw(int pct) {
    const int dw = 240, dh = 62, dx = (SCR_W - dw) / 2, dy = (SCR_H - dh) / 2;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    gfx_reset(); gfx_wallpaper();
    gfx_frame(dx, dy, dw, dh, C_BLACK); gfx_bevel(dx + 1, dy + 1, dw - 2, dh - 2, 1);
    gfx_rect(dx + 3, dy + 3, dw - 6, TITLE_H, theme_active[cfg.theme]);
    gfx_text(dx + 3 + (dw - 6 - 11 * 8) / 2, dy + 4, "CCORE Backup", theme_text[cfg.theme]);
    gfx_text(dx + 10, dy + 20, bk_title, C_BLACK);
    gfx_sunken(dx + 10, dy + 36, dw - 20, 14, C_WHITE);
    for (int i = 0; i < pct * (dw - 28) / 100 / 8; i++) gfx_rect(dx + 14 + i * 8, dy + 39, 7, 8, C_BLUE);
    gfx_flip();
}

int bk_create(int slot, void (*prog)(int)) {
    if (!fs_ok || slot < 0 || slot >= BK_SLOTS) return -1;
    if (!disk_big_enough()) return -2;
    bk_title = "Creating backup...";
    settings_save();                                                  /* make sure the superblock on disk is current */
    u32 base = bk_lba(slot), total = 1 + KERNEL_SECTORS + 1 + FS_DIR_SECTS, done = 0, nfiles = 0;
    for (int i = 0; i < MAX_FILES; i++) if (fs_dir[i].used) { total += file_secs(&fs_dir[i]); nfiles++; }
    memset(iobuf, 0, 512);
    if (ata_write(base, 1, iobuf)) return -3;                         /* header is written last: an aborted backup stays invalid */
    int r;
    if ((r = copy_secs(0, base + BK_BOOT, 1, &done, total, prog))) return r;
    if ((r = copy_secs(1, base + BK_KERN, KERNEL_SECTORS, &done, total, prog))) return r;
    if ((r = copy_secs(FS_SUPER_LBA, base + BK_SUPER, 1, &done, total, prog))) return r;
    if ((r = copy_secs(FS_DIR_LBA, base + BK_DIR, FS_DIR_SECTS, &done, total, prog))) return r;
    for (int i = 0; i < MAX_FILES; i++) {
        u32 n = file_secs(&fs_dir[i]);
        if (n && (r = copy_secs(fs_dir[i].lba, base + BK_DATA + (u32)i * FILE_SECT, n, &done, total, prog))) return r;
    }
    BkHdr *h = (BkHdr *)iobuf;
    memset(iobuf, 0, 512);
    int y, mo, d, hh, mi, ss; rtc_date(&y, &mo, &d); rtc_read(&hh, &mi, &ss);
    h->magic = BKMAGIC; h->version = 3; h->y = y; h->mo = mo; h->d = d; h->h = hh; h->mi = mi;
    h->nfiles = nfiles; h->sectors = done; h->khash = av_khash;
    if (ata_write(base, 1, iobuf)) return -3;
    if (prog) prog(100);
    return 0;
}

int bk_restore(int slot, void (*prog)(int)) {
    BkInfo bi;
    if (!bk_info(slot, &bi)) return -1;
    bk_title = "Restoring backup...";
    u32 base = bk_lba(slot), total = 1 + KERNEL_SECTORS + 1 + FS_DIR_SECTS, done = 0;
    if (ata_read(base + BK_DIR, FS_DIR_SECTS, tmpdir)) return -3;
    for (int i = 0; i < MAX_FILES; i++) total += file_secs(&tmpdir[i]);
    int r;
    for (int i = 0; i < MAX_FILES; i++) {                            /* 1. file data */
        u32 n = file_secs(&tmpdir[i]);
        if (n && (r = copy_secs(base + BK_DATA + (u32)i * FILE_SECT, tmpdir[i].lba, n, &done, total, prog))) return r;
    }
    if ((r = copy_secs(base + BK_DIR, FS_DIR_LBA, FS_DIR_SECTS, &done, total, prog))) return r;      /* 2. directory */
    if ((r = copy_secs(base + BK_SUPER, FS_SUPER_LBA, 1, &done, total, prog))) return r;              /* 3. accounts + settings */
    if ((r = copy_secs(base + BK_KERN, 1, KERNEL_SECTORS, &done, total, prog))) return r;             /* 4. kernel */
    if ((r = copy_secs(base + BK_BOOT, 0, 1, &done, total, prog))) return r;                          /* 5. boot sector last */
    if (prog) prog(100);
    return 0;
}

/* ===================== Recovery Mode UI ===================== */
static void rec_bg(void) {
    gfx_reset(); gfx_rect(0, 0, SCR_W, SCR_H, C_BLUE);
    for (int i = 2; i < SCR_H; i += 4) gfx_hline(0, i, SCR_W, C_LBLUE);
    gfx_rect(0, 0, SCR_W, 26, C_BLUE);
    gfx_text_big((SCR_W - 14 * 16) / 2 + 2, 6 + 2, "CCORE RECOVERY", C_BLACK, 2);
    gfx_text_big((SCR_W - 14 * 16) / 2, 6, "CCORE RECOVERY", C_WHITE, 2);
}
static void rec_box(int dx, int dy, int dw, int dh, const char *title) {
    gfx_frame(dx, dy, dw, dh, C_BLACK); gfx_bevel(dx + 1, dy + 1, dw - 2, dh - 2, 1);
    gfx_rect(dx + 3, dy + 3, dw - 6, TITLE_H, theme_active[cfg.theme]);
    { int tl = (int)strlen(title); if (tl * 8 > dw - 8) tl = (dw - 8) / 8; gfx_text_n(dx + 3 + (dw - 6 - tl * 8) / 2, dy + 4, title, theme_text[cfg.theme], tl); }
}
/* up to 4 text lines + buttons. Returns the chosen button, or -1 on Esc. mask bit i = button i enabled,
 * keys[i] = hotkey of button i, defbtn = button chosen by Enter (-1: none) */
static int rec_dialog(const char *title, const char *l1, const char *l2, const char *l3, const char *info,
                      const char *const *btn, int nbtn, u32 mask, const char *keys, int defbtn) {
    /* pixel layout: the dialog is as wide as its widest text (8 px per character) + margins, never wider than the screen;
     * a line that still does not fit is cut at the dialog edge instead of running out of the box */
    const int bh = 16;
    const char *ln[4] = { l1, l2, l3, info };
    int nl = 0, maxw = (int)strlen(title) * 8 + 16;
    for (int i = 0; i < 4; i++) if (ln[i]) { nl++; if ((int)strlen(ln[i]) * 8 > maxw) maxw = (int)strlen(ln[i]) * 8; }
    for (int i = 0; i < nbtn; i++) if ((int)strlen(btn[i]) * 8 + 16 > maxw) maxw = (int)strlen(btn[i]) * 8 + 16;
    int dw = maxw + 24; if (dw < 200) dw = 200; if (dw > SCR_W - 8) dw = SCR_W - 8;
    int bw = dw - 36, tmax = (dw - 20) / 8;                       /* tmax = characters that fit inside the box */
    int dh = 18 + nl * 11 + 8 + nbtn * (bh + 4) + 4, dx = (SCR_W - dw) / 2, dy = 30 + (SCR_H - 30 - dh) / 2;
    int by = dy + 18 + nl * 11 + 8;
    while (kbd_get() >= 0) {}
    for (;;) {
        MouseEvt e; int k;
        while (mouse_next(&e))
            if (e.type == MOUSE_DOWN && e.btn == BTN_L)
                for (int i = 0; i < nbtn; i++)
                    if (((mask >> i) & 1) && ui_in(e.x, e.y, dx + (dw - bw) / 2, by + i * (bh + 4), bw, bh)) return i;
        while ((k = kbd_get()) >= 0) {
            if (k == KEY_ESC) return -1;
            if (k == KEY_ENTER && defbtn >= 0) return defbtn;
            int c = (k >= 'A' && k <= 'Z') ? k + 32 : k;
            for (int i = 0; keys && keys[i] && i < nbtn; i++) if (keys[i] == c && ((mask >> i) & 1)) return i;
        }
        rec_bg(); rec_box(dx, dy, dw, dh, title);
        int y = dy + 18;
        for (int i = 0; i < 4; i++) if (ln[i]) { gfx_text_n(dx + 10, y, ln[i], i == 3 ? C_DGRAY : C_BLACK, tmax); y += 11; }
        for (int i = 0; i < nbtn; i++) {
            int bx = dx + (dw - bw) / 2, yy = by + i * (bh + 4);
            if ((mask >> i) & 1) gfx_button(bx, yy, bw, bh, btn[i], 0);
            else {
                gfx_frame(bx, yy, bw, bh, C_DGRAY);
                gfx_text_n(bx + (bw - ((int)strlen(btn[i]) * 8 - 1)) / 2, yy + (bh - 8) / 2, btn[i], C_DGRAY, bw / 8);
            }
        }
        draw_mouse(); gfx_flip();
        sleep_ticks(2);
    }
}
static void rec_message(const char *l1, const char *l2) {
    static const char *const ok[1] = { "OK" };
    rec_dialog("CCORE Recovery", l1, l2, NULL, NULL, ok, 1, 1, "o", 0);
}
static int rec_confirm(const char *l1, const char *l2, const char *l3) {
    static const char *const yn[2] = { "Yes, continue", "No, go back" };
    return rec_dialog("Please confirm", l1, l2, l3, NULL, yn, 2, 3, "yn", 1) == 0;
}
static int rec_password(void) {
    char pw[16]; int pl = 0, tries = 0; pw[0] = 0;
    const int dw = 240, dh = 84, dx = (SCR_W - dw) / 2, dy = 30 + (SCR_H - 30 - dh) / 2;
    char msg[28] = "";
    while (kbd_get() >= 0) {}
    for (;;) {
        MouseEvt e; int k, submit = 0;
        while (mouse_next(&e))
            if (e.type == MOUSE_DOWN && e.btn == BTN_L) {
                if (ui_in(e.x, e.y, dx + 40, dy + 58, 70, 16)) submit = 1;
                else if (ui_in(e.x, e.y, dx + 130, dy + 58, 70, 16)) return 0;
            }
        while ((k = kbd_get()) >= 0) {
            if (k == KEY_ESC) return 0;
            else if (k == KEY_ENTER) submit = 1;
            else if (k == KEY_BS) { if (pl) pw[--pl] = 0; }
            else if (k >= 32 && k < 127 && pl < 15) { pw[pl++] = k; pw[pl] = 0; }
        }
        if (submit) {
            if (strcmp(pw, admin_pass) == 0) return 1;
            strcpy(msg, ++tries >= 3 ? "Wrong password (3x)." : "Wrong password."); pl = 0; pw[0] = 0;
            if (tries >= 3) return 0;
        }
        rec_bg(); rec_box(dx, dy, dw, dh, "Administrator");
        gfx_text(dx + 10, dy + 20, "Administrator password:", C_BLACK);
        gfx_sunken(dx + 10, dy + 32, dw - 20, 12, C_WHITE);
        for (int i = 0; i < pl; i++) gfx_text(dx + 13 + i * 8, dy + 34, "*", C_BLACK);
        if ((sys_ticks / 50) & 1) gfx_vline(dx + 13 + pl * 8, dy + 34, 8, C_BLACK);
        gfx_text(dx + 10, dy + 47, msg, C_RED);
        gfx_button(dx + 40, dy + 58, 70, 16, "OK", 0); gfx_button(dx + 130, dy + 58, 70, 16, "Cancel", 0);
        draw_mouse(); gfx_flip();
        sleep_ticks(2);
    }
}
static int count_backups(void) { BkInfo b; int n = 0; for (int i = 0; i < BK_SLOTS; i++) if (bk_info(i, &b)) n++; return n; }
static int pick_backup(void) {
    static char lab[BK_SLOTS + 1][44];
    const char *ptr[BK_SLOTS + 1]; u32 mask = 0; char keys[BK_SLOTS + 2];
    for (int i = 0; i < BK_SLOTS; i++) {
        BkInfo b; char *p = fmt_u(lab[i], i + 1); p = fmt_str(p, "  ");
        if (bk_info(i, &b)) {
            p = fmt_u(p, b.y); *p++ = '-'; p = fmt_2d(p, b.mo); *p++ = '-'; p = fmt_2d(p, b.d); *p++ = ' ';
            p = fmt_2d(p, b.h); *p++ = ':'; p = fmt_2d(p, b.mi); p = fmt_str(p, "  "); p = fmt_u(p, b.nfiles); fmt_str(p, " files");
            mask |= 1u << i;
        } else fmt_str(p, "(empty)");
        ptr[i] = lab[i]; keys[i] = '1' + i;
    }
    ptr[BK_SLOTS] = "Back"; keys[BK_SLOTS] = 'b'; keys[BK_SLOTS + 1] = 0; mask |= 1u << BK_SLOTS;
    int r = rec_dialog("Choose a backup", "Select the backup to restore:", NULL, NULL, NULL, ptr, BK_SLOTS + 1, mask, keys, -1);
    return (r < 0 || r >= BK_SLOTS) ? -1 : r;
}
/* quick-format the disk and make the next boot start the Setup program from the installation media */
static int format_from_media(void) {
    bk_title = "Formatting the disk...";
    u32 done = 0, total = KERNEL_SECTORS + 1;
    int r;
    if ((r = copy_secs(MEDIA_SETUP_LBA, 1, KERNEL_SECTORS, &done, total + 1 + FS_DIR_SECTS, bk_progress_draw))) return r;   /* Setup kernel */
    if ((r = copy_secs(MEDIA_BOOT_LBA, 0, 1, &done, total + 1 + FS_DIR_SECTS, bk_progress_draw))) return r;                 /* boot sector */
    memset(iobuf, 0, 512);
    if (ata_write(FS_SUPER_LBA, 1, iobuf)) return -3;                                                                       /* no superblock = unformatted */
    for (int i = 0; i < FS_DIR_SECTS; i++) {
        if (ata_write(FS_DIR_LBA + i, 1, iobuf)) return -3;
        bk_progress_draw((int)((done + 1 + i) * 100 / (total + 1 + FS_DIR_SECTS)));
    }
    bk_progress_draw(100);
    return 0;
}
void recovery_run(void) {
    static const char *const mb[3] = { "1  Reinstall CCORE from a backup", "2  Format disk (setup media)", "3  Continue to normal startup" };
    for (;;) {
        char info[40], *p = fmt_str(info, "Backups: "); p = fmt_u(p, count_backups()); p = fmt_str(p, "  Media: ");
        fmt_str(p, fs_media_present() ? "found" : "not found");
        int c = rec_dialog("Recovery Mode", "Choose an option:", NULL, NULL, info, mb, 3, 7, "123", -1);
        if (c == 2 || c < 0) return;
        if (c == 0) {
            if (!fs_ok) { rec_message("No disk / file system found.", NULL); continue; }
            if (!count_backups()) { rec_message("No backups found.", "Make one in Control Panel."); continue; }
            if (!rec_password()) continue;
            int slot = pick_backup();
            if (slot < 0) continue;
            if (!rec_confirm("Restore this backup?", "Files, accounts and the system", "will be replaced.")) continue;
            if (bk_restore(slot, bk_progress_draw)) { rec_message("Restore failed.", "Disk error."); continue; }
            rec_message("Restore complete.", "The computer will restart.");
            sys_reboot();
        } else {
            if (!fs_media_present()) { rec_message("Installation media not found.", "Start from the CCORE Setup disk."); continue; }
            if (!rec_confirm("FORMAT THE DISK?", "ALL files and accounts are erased.", "Setup starts after the restart.")) continue;
            if (format_from_media()) { rec_message("Format failed.", "Disk error."); continue; }
            rec_message("Format complete.", "Setup will start now.");
            sys_reboot();
        }
    }
}
