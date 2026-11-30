/* CCORE v1.0 - Drivers/rtc.c : CMOS real-time clock */
#include "../DWM.h"

static u8 cmos(u8 r) { outb(0x70, r); return inb(0x71); }
static int rtc_on = 1;
void rtc_read(int *h, int *m, int *s) {
    if (!rtc_on) { *h = *m = *s = 0; return; }
    for (int i = 0; i < 10000 && (cmos(0x0A) & 0x80); i++) {}
    u8 sec = cmos(0), min = cmos(2), hr = cmos(4), b = cmos(0x0B);
    int pm = hr & 0x80; hr &= 0x7F;
    if (!(b & 4)) { sec = (sec & 15) + (sec >> 4) * 10; min = (min & 15) + (min >> 4) * 10; hr = (hr & 15) + (hr >> 4) * 10; }
    if (!(b & 2)) { hr %= 12; if (pm) hr += 12; }
    *h = hr % 24; *m = min % 60; *s = sec % 60;
}
void rtc_date(int *y, int *mo, int *d) {
    for (int i = 0; i < 10000 && (cmos(0x0A) & 0x80); i++) {}
    u8 dd = cmos(7), mm = cmos(8), yy = cmos(9), b = cmos(0x0B);
    if (!(b & 4)) { dd = (dd & 15) + (dd >> 4) * 10; mm = (mm & 15) + (mm >> 4) * 10; yy = (yy & 15) + (yy >> 4) * 10; }
    *y = 2000 + yy; *mo = mm; *d = dd;
}

static int rtc_drv_start(void) { rtc_on = 1; return 0; }
static void rtc_drv_stop(void) { rtc_on = 0; }
static const char *rtc_drv_info(void) {
    static char b[40]; if (!rtc_on) return "Ejected: clock reads 00:00:00";
    int h, m, s; rtc_read(&h, &m, &s); char *p = fmt_2d(fmt_str(b, "CMOS clock "), h); *p++ = ':'; p = fmt_2d(p, m); *p++ = ':'; fmt_2d(p, s); return b;
}
DRIVER(drv_rtc, "Real-time Clock", "RTC.DRV", "CMOS real-time clock", "Drivers/rtc.c", 0, rtc_drv_start, rtc_drv_stop, rtc_drv_info);
