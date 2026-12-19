/* CCORE v1.1 - nettool.c : Network Tools. Adapter information, Ping (ICMP echo) and DNS lookup. */
#include "../System/DWM.h"

#define LINES 6
#define LW 36
static struct { char host[40]; int hl; char out[LINES][LW + 1]; int pings, seq, busy; } t;

static char *fmt_ip(char *d, u32 ip) { for (int i = 3; i >= 0; i--) { d = fmt_u(d, (ip >> (i * 8)) & 255); if (i) *d++ = '.'; } *d = 0; return d; }
static void say(const char *s) { for (int i = 0; i < LINES - 1; i++) memcpy(t.out[i], t.out[i + 1], LW + 1); str_ncpy(t.out[LINES - 1], s, LW + 1); }
static void do_ping(void) {
    u32 ip, ms; char b[48], *p;
    if (net_resolve(t.host, &ip)) { say("Cannot resolve host"); t.pings = 0; return; }
    p = fmt_str(b, "Reply from "); p = fmt_ip(p, ip);
    int r = net_ping(ip, ++t.seq, &ms);
    if (r == 0) { p = fmt_str(p, ": "); if (ms) { p = fmt_u(p, ms); fmt_str(p, " ms"); } else fmt_str(p, "<10 ms"); } else fmt_str(b, r == -1 ? "No network adapter" : "Request timed out");
    say(b);
}
static void tick(Window *w) { (void)w; if (t.pings > 0) { t.pings--; do_ping(); } }
static void draw(Window *w) {
    (void)w;
    char b[48], *p;
    p = fmt_str(b, "Adapter: "); fmt_str(p, net_name()); gfx_text_n(8, 4, b, C_BLACK, 36);
    const u8 *m = net_mac(); p = fmt_str(b, "MAC: ");
    for (int i = 0; i < 6; i++) { p = fmt_hex(p, m[i], 2); if (i < 5) *p++ = ':'; } *p = 0;
    gfx_text(8, 14, b, C_BLACK);
    p = fmt_str(b, "IP "); p = fmt_ip(p, net_ip()); p = fmt_str(p, "  GW "); fmt_ip(p, net_gateway()); gfx_text(8, 24, b, C_BLACK);
    p = fmt_str(b, "DNS "); fmt_ip(p, net_dns()); gfx_text(8, 34, b, C_BLACK);
    p = fmt_str(b, "RX "); p = fmt_u(p, net_rx_pkts); p = fmt_str(p, "  TX "); fmt_u(p, net_tx_pkts); gfx_text(8, 44, b, C_BLACK);
    gfx_text(8, 54, net_up() ? "Link: up" : "Link: down (no adapter)", net_up() ? C_GREEN : C_RED);
    gfx_text(8, 68, "Host:", C_BLACK);
    gfx_sunken(52, 65, 132, 12, C_WHITE); gfx_text_n(55, 67, t.host, C_BLACK, 16);
    if ((sys_ticks / 50) & 1) gfx_vline(55 + (t.hl > 16 ? 16 : t.hl) * 8, 67, 8, C_BLACK);
    gfx_button(190, 64, 48, 14, "Ping", 0); gfx_button(242, 64, 52, 14, "Lookup", 0);
    gfx_sunken(4, 82, 292, LINES * 10 + 4, C_BLACK);
    for (int i = 0; i < LINES; i++) gfx_text_n(8, 85 + i * 10, t.out[i], C_LGREEN, LW);
}
static void lookup(void) {
    u32 ip; char b[48], *p;
    if (net_resolve(t.host, &ip)) { say("Host name not found"); return; }
    p = fmt_str(b, t.host); p = fmt_str(p, " = "); fmt_ip(p, ip); say(b);
}
static void mouse(Window *w, int ty, int x, int y, int b) {
    (void)w; (void)b;
    if (ty != MOUSE_DOWN) return;
    if (ui_in(x, y, 190, 64, 48, 14)) { if (t.hl) { say("Pinging..."); t.pings = 4; } }
    else if (ui_in(x, y, 242, 64, 52, 14)) { if (t.hl) lookup(); }
}
static void key(Window *w, int k) {
    if (k == KEY_ESC) win_close(w);
    else if (k == KEY_ENTER) { if (t.hl) { say("Pinging..."); t.pings = 4; } }
    else if (k == KEY_BS) { if (t.hl) t.host[--t.hl] = 0; }
    else if (k > 32 && k < 127 && t.hl < 38) { t.host[t.hl++] = k; t.host[t.hl] = 0; }
}
void nettool_launch(void) {
    Window *w = win_find(APP_NETTOOL);
    if (w) { win_focus(w); return; }
    w = win_create("Network Tools", APP_NETTOOL, 12, 6, 300, 150, app_mem_kb(sizeof t));
    if (!w) return;
    memset(&t, 0, sizeof t); strcpy(t.host, "10.0.2.2"); t.hl = 8;
    say("Type a host, then Ping / Lookup");
    w->draw = draw; w->key = key; w->mouse = mouse; w->tick = tick;
}
