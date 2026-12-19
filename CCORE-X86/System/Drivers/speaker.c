/* CCORE v1.1 - Drivers/speaker.c : sound. Two back ends behind the same spk_beep():
 *   - Sound Blaster 16 (ISA 0x220, DMA channel 1): real 8-bit PCM. Tones are synthesised in software and the amplitude follows the
 *     volume slider, so the volume control is a REAL volume control.  QEMU: -device sb16
 *   - PC speaker (PIT channel 2): fixed amplitude, so it can only be muted (volume 0 / mute) - there is no volume on that hardware.
 * Non-blocking: spk_beep() only starts the tone, the desktop loop calls spk_poll() to refill / stop it. */
#include "../DWM.h"

static int spk_on, spk_enabled = 1;
static u32 spk_until;

#define SB_BASE 0x220
#define SB_RATE 11025
#define SB_N 4096
static u8 sb_buf[SB_N] __attribute__((aligned(4096)));       /* 4 KB aligned: never crosses a 64 KB DMA page */
static int sb_ok, sb_enabled = 1, tone_hz;
static u32 tone_end, blk_end, phase;

static int sb_wait_w(void) { for (int t = 0; t < 20000; t++) if (!(inb(SB_BASE + 0xC) & 0x80)) return 1; return 0; }
static void sb_dsp(u8 v) { if (sb_wait_w()) outb(SB_BASE + 0xC, v); }
static int sb_probe(void) {
    outb(SB_BASE + 6, 1); for (int i = 0; i < 2000; i++) inb(SB_BASE + 6); outb(SB_BASE + 6, 0);
    for (int t = 0; t < 50000; t++) if ((inb(SB_BASE + 0xE) & 0x80) && inb(SB_BASE + 0xA) == 0xAA) { sb_dsp(0xD1); return 1; }   /* DSP ready, speaker on */
    return 0;
}
static int amp(void) { return cfg.vmute ? 0 : cfg.vol * 118 / 100; }
static void sb_block(void) {
    int a = amp();
    for (int i = 0; i < SB_N; i++) { phase += (u32)tone_hz * 65536u / SB_RATE; sb_buf[i] = (phase & 0x8000) ? 128 + a : 128 - a; }
    u32 ad = (u32)sb_buf;
    sb_dsp(0xD0);                                              /* halt the previous block */
    outb(0x0A, 5); outb(0x0C, 0); outb(0x0B, 0x49);            /* DMA channel 1: single, memory -> device */
    outb(0x02, ad & 255); outb(0x02, (ad >> 8) & 255); outb(0x83, (ad >> 16) & 255);
    outb(0x03, (SB_N - 1) & 255); outb(0x03, (SB_N - 1) >> 8); outb(0x0A, 1);
    sb_dsp(0x40); sb_dsp(256 - 1000000 / SB_RATE);
    sb_dsp(0x14); sb_dsp((SB_N - 1) & 255); sb_dsp((SB_N - 1) >> 8);
    blk_end = sys_ticks + SB_N * 100 / SB_RATE;
}
void spk_off(void) {
    outb(0x61, inb(0x61) & 0xFC); spk_on = 0;
    if (sb_ok && tone_hz) { tone_hz = 0; sb_dsp(0xD0); }
}
void spk_beep(int hz, int ms) {
    if (!spk_enabled || hz < 20 || hz > 20000 || cfg.vmute || !cfg.vol) return;
    if (sb_ok && sb_enabled) {
        tone_hz = hz; tone_end = sys_ticks + (u32)(ms < 10 ? 1 : ms / 10); sb_block();
        return;
    }
    u32 div = 1193180u / (u32)hz;
    outb(0x43, 0xB6); outb(0x42, div & 255); outb(0x42, (div >> 8) & 255);
    outb(0x61, inb(0x61) | 3);
    spk_on = 1; spk_until = sys_ticks + (u32)(ms < 10 ? 1 : ms / 10);
}
void spk_poll(void) {
    if (spk_on && (int)(sys_ticks - spk_until) >= 0) spk_off();
    if (tone_hz) {
        if ((int)(sys_ticks - tone_end) >= 0) { tone_hz = 0; sb_dsp(0xD0); }
        else if ((int)(sys_ticks - blk_end) >= 0) sb_block();      /* long tones (alarm): next block */
    }
}
void snd_init(void) { sb_ok = sb_probe(); }
int snd_hw(void) { return sb_ok && sb_enabled; }
const char *snd_name(void) { return snd_hw() ? "Sound Blaster 16" : "PC speaker (no volume)"; }
void snd_set_volume(int v) { if (v < 0) v = 0; if (v > 100) v = 100; cfg.vol = v; if (v) cfg.vmute = 0; settings_save(); }
void snd_set_mute(int m) { cfg.vmute = m ? 1 : 0; if (m) spk_off(); settings_save(); }
void snd_test(void) { spk_beep(880, 160); }

static int spk_drv_start(void) { spk_enabled = 1; return 0; }
static void spk_drv_stop(void) { spk_off(); spk_enabled = 0; }
static const char *spk_drv_info(void) { return spk_enabled ? "PC speaker ready (PIT channel 2)" : "Ejected: speaker is silent"; }
DRIVER(drv_speaker, "PC Speaker", "SPEAKER.DRV", "PC speaker beeps (clock alarm, games)", "Drivers/speaker.c", 0, spk_drv_start, spk_drv_stop, spk_drv_info);

static int sb_drv_start(void) { sb_enabled = 1; if (!sb_ok) sb_ok = sb_probe(); return sb_ok ? 0 : -1; }
static void sb_drv_stop(void) { spk_off(); sb_enabled = 0; }
static const char *sb_drv_info(void) { return !sb_ok ? "Not found (run QEMU with -device sb16)" : sb_enabled ? "SB16 220h DMA1, 8-bit 11 kHz, real volume" : "Ejected: PC speaker only"; }
DRIVER(drv_sb16, "Sound Blaster", "SB16.DRV", "Sound Blaster 16 PCM, real volume", "Drivers/speaker.c", 0, sb_drv_start, sb_drv_stop, sb_drv_info);
