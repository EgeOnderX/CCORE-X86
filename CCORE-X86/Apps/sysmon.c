/* CCORE v1.1 - sysmon.c : System Monitor. Live uptime, memory, window count, frame rate and a scrolling activity graph
 * (windows open / frames per second / network packets per second). */
#include "../System/DWM.h"

#define GW 120
static struct { u8 fps[GW], pk[GW]; u32 last, frames, shown_fps, pk_last; int head; } m;

static void tick(Window *w) {
    (void)w; m.frames++;
    if (sys_ticks - m.last >= 100) {
        u32 pk = net_rx_pkts + net_tx_pkts;
        m.shown_fps = m.frames * 100 / (sys_ticks - m.last); m.frames = 0; m.last = sys_ticks;
        m.fps[m.head] = m.shown_fps > 60 ? 60 : m.shown_fps; m.pk[m.head] = pk - m.pk_last > 60 ? 60 : pk - m.pk_last; m.pk_last = pk;
        m.head = (m.head + 1) % GW;
    }
}
static void graph(int x, int y, const char *title, const u8 *v, u8 c) {
    gfx_text(x, y, title, C_BLUE);
    gfx_sunken(x, y + 10, GW + 4, 44, C_BLACK);
    for (int i = 0; i < GW; i++) { int h = v[(m.head + i) % GW] * 40 / 60; if (h) gfx_vline(x + 2 + i, y + 10 + 42 - h, h, c); }
}
static void draw(Window *w) {
    (void)w;
    char b[40], *p; int n = 0;
    for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used) n++;
    p = fmt_str(b, "Up   "); fmt_hms(p, uptime_secs()); gfx_text(8, 6, b, C_BLACK);
    u32 used = ((u32)__bss_end - 0x10000 + 1023) / 1024;
    for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used) used += wins[i].mem_kb;
    p = fmt_str(b, "Mem  "); p = fmt_u(p, used); p = fmt_str(p, "K/"); p = fmt_u(p, ram_kb / 1024); fmt_str(p, "M"); gfx_text(8, 16, b, C_BLACK);
    p = fmt_str(b, "Wins "); fmt_u(p, n); gfx_text(8, 26, b, C_BLACK);
    gfx_sunken(8, 38, 120, 8, C_WHITE); gfx_rect(9, 39, 118 * (used > ram_kb ? ram_kb : used) / ram_kb + 1, 6, C_GREEN);
    p = fmt_str(b, "FPS     "); fmt_u(p, m.shown_fps); gfx_text(150, 6, b, C_BLACK);
    p = fmt_str(b, "Sound   "); fmt_str(p, snd_hw() ? "SB16" : "Beep"); gfx_text(150, 16, b, C_BLACK);
    p = fmt_str(b, "Network "); fmt_str(p, net_up() ? "up" : "down"); gfx_text(150, 26, b, net_up() ? C_GREEN : C_RED);
    graph(8, 52, "Frames/s", m.fps, C_LGREEN);
    graph(150, 52, "Packets per sec", m.pk, C_YELLOW);
}
void sysmon_launch(void) {
    Window *w = win_find(APP_SYSMON);
    if (w) { win_focus(w); return; }
    w = win_create("System Monitor", APP_SYSMON, 20, 8, 284, 118, app_mem_kb(sizeof m));
    if (!w) return;
    memset(&m, 0, sizeof m); m.last = sys_ticks; m.pk_last = net_rx_pkts + net_tx_pkts;
    w->draw = draw; w->tick = tick;
}
