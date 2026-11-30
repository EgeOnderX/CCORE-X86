/* CCORE v1.0 - Drivers/speaker.c : PC speaker (PIT channel 2). Non-blocking beeps; the desktop loop calls spk_poll(). */
#include "../DWM.h"

static int spk_on, spk_enabled = 1;
static u32 spk_until;
void spk_off(void) { outb(0x61, inb(0x61) & 0xFC); spk_on = 0; }
void spk_beep(int hz, int ms) {
    if (!spk_enabled || hz < 20 || hz > 20000) return;
    u32 div = 1193180u / (u32)hz;
    outb(0x43, 0xB6); outb(0x42, div & 255); outb(0x42, (div >> 8) & 255);
    outb(0x61, inb(0x61) | 3);
    spk_on = 1; spk_until = sys_ticks + (u32)(ms < 10 ? 1 : ms / 10);
}
void spk_poll(void) { if (spk_on && (int)(sys_ticks - spk_until) >= 0) spk_off(); }

static int spk_drv_start(void) { spk_enabled = 1; return 0; }
static void spk_drv_stop(void) { spk_off(); spk_enabled = 0; }
static const char *spk_drv_info(void) { return spk_enabled ? "PC speaker ready (PIT channel 2)" : "Ejected: speaker is silent"; }
DRIVER(drv_speaker, "PC Speaker", "SPEAKER.DRV", "PC speaker beeps (clock alarm, games)", "Drivers/speaker.c", 0, spk_drv_start, spk_drv_stop, spk_drv_info);
