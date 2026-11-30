/* CCORE v1.0 - Drivers/ata.c : ATA PIO driver (28-bit LBA, primary master) */
#include "../DWM.h"

int ata_ok;
u32 ata_sectors;
char ata_model[41];
static int ata_wait(int need_drq) {
    for (int i = 0; i < 400000; i++) {
        u8 s = inb(0x1F7);
        if (s & 0x01 || s & 0x20) return -1;
        if (!(s & 0x80) && (!need_drq || (s & 0x08))) return 0;
    }
    return -1;
}
static void ata_select(u32 lba) { outb(0x1F6, 0xE0 | ((lba >> 24) & 0x0F)); for (int i = 0; i < 4; i++) inb(0x3F6); }
void ata_init(void) {
    ata_ok = 0;
    outb(0x1F6, 0xA0);
    for (int i = 0; i < 4; i++) inb(0x3F6);
    if (inb(0x1F7) == 0xFF) return;
    outb(0x1F2, 0); outb(0x1F3, 0); outb(0x1F4, 0); outb(0x1F5, 0); outb(0x1F7, 0xEC);
    if (inb(0x1F7) == 0) return;
    for (int i = 0; i < 400000 && (inb(0x1F7) & 0x80); i++) {}
    if (inb(0x1F4) || inb(0x1F5)) return;
    if (ata_wait(1)) return;
    u16 id[256];
    for (int i = 0; i < 256; i++) id[i] = inw(0x1F0);
    for (int i = 0; i < 20; i++) { ata_model[i * 2] = id[27 + i] >> 8; ata_model[i * 2 + 1] = id[27 + i] & 0xFF; }
    ata_model[40] = 0;
    for (int i = 39; i >= 0 && ata_model[i] == ' '; i--) ata_model[i] = 0;
    ata_sectors = id[60] | ((u32)id[61] << 16);
    ata_ok = 1;
}
int ata_read(u32 lba, u32 count, void *buf) {
    if (!ata_ok) return -1;
    u16 *p = (u16 *)buf;
    for (u32 s = 0; s < count; s++, lba++) {
        if (ata_wait(0)) return -1;
        ata_select(lba);
        outb(0x1F2, 1); outb(0x1F3, lba & 0xFF); outb(0x1F4, (lba >> 8) & 0xFF); outb(0x1F5, (lba >> 16) & 0xFF);
        outb(0x1F7, 0x20);
        if (ata_wait(1)) return -1;
        for (int i = 0; i < 256; i++) *p++ = inw(0x1F0);
    }
    return 0;
}
int ata_write(u32 lba, u32 count, const void *buf) {
    if (!ata_ok) return -1;
    const u16 *p = (const u16 *)buf;
    for (u32 s = 0; s < count; s++, lba++) {
        if (ata_wait(0)) return -1;
        ata_select(lba);
        outb(0x1F2, 1); outb(0x1F3, lba & 0xFF); outb(0x1F4, (lba >> 8) & 0xFF); outb(0x1F5, (lba >> 16) & 0xFF);
        outb(0x1F7, 0x30);
        if (ata_wait(1)) return -1;
        for (int i = 0; i < 256; i++) outw(0x1F0, *p++);
        outb(0x1F7, 0xE7);                      /* flush cache */
        if (ata_wait(0)) return -1;
    }
    return 0;
}


static int ata_drv_start(void) { ata_init(); return ata_ok ? 0 : -1; }
static void ata_drv_stop(void) {}
static const char *ata_drv_info(void) {
    static char b[40];
    if (!ata_ok) return "No ATA disk detected";
    str_ncpy(b, ata_model, 21); char *p = b + strlen(b); p = fmt_str(p, " "); p = fmt_u(p, ata_sectors); fmt_str(p, " sec");
    return b;
}
DRIVER(drv_ata, "ATA Disk", "ATA.DRV", "ATA PIO disk driver, 28-bit LBA", "Drivers/ata.c", 1, ata_drv_start, ata_drv_stop, ata_drv_info);
