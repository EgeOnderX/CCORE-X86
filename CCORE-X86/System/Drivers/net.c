/* CCORE v1.1 - Drivers/net.c : network. Realtek RTL8139 (polled, no IRQ) + a very small TCP/IP stack.
 *   Ethernet, ARP, IPv4, ICMP echo (ping), UDP + DNS (A records), TCP client, HTTP/1.0 GET (plain http, no TLS).
 * The address is static and matches QEMU user-mode networking:  10.0.2.15 / gateway 10.0.2.2 / DNS 10.0.2.3.
 * Start QEMU with  -nic user,model=rtl8139  (make run does this).  Everything runs in the caller's context:
 * the desktop is not frozen while a page loads because net_http_get() calls the poll callback in its wait loops. */
#include "../DWM.h"

#define RXB 8192
static int nic_ok, nic_on = 1;
static u16 io;
static u8 mac[6];
static u8 rxbuf[RXB + 16 + 1536] __attribute__((aligned(4)));
static u8 txbuf[4][1600] __attribute__((aligned(4)));
static int txcur;
static u32 rxoff;
u32 net_rx_pkts, net_tx_pkts;
volatile int net_abort;

static const u32 my_ip = NET_IP(10, 0, 2, 15), gw_ip = NET_IP(10, 0, 2, 2), dns_ip = NET_IP(10, 0, 2, 3), mask = NET_IP(255, 255, 255, 0);
int net_up(void) { return nic_ok && nic_on; }
const char *net_name(void) { return nic_ok ? "Realtek RTL8139" : "none"; }
const u8 *net_mac(void) { return mac; }
u32 net_ip(void) { return my_ip; }
u32 net_gateway(void) { return gw_ip; }
u32 net_dns(void) { return dns_ip; }

static void rtl_start(void) {
    outb(io + 0x52, 0);                                          /* power on */
    outb(io + 0x37, 0x10); for (int t = 0; t < 100000 && (inb(io + 0x37) & 0x10); t++) {}   /* soft reset */
    for (int i = 0; i < 6; i++) mac[i] = inb(io + i);
    memset(rxbuf, 0, 64); rxoff = 0; txcur = 0;
    outl(io + 0x30, (u32)rxbuf);
    outw(io + 0x3C, 0);                                          /* no interrupts: the stack polls */
    outl(io + 0x44, 0x8F);                                       /* accept physical/multicast/broadcast, WRAP */
    outb(io + 0x37, 0x0C);                                       /* RX + TX enable */
}
void net_init(void) {
    nic_ok = 0;
    for (int i = 0; i < pci_count(); i++) {
        const PciDev *d = pci_get(i);
        if (d->vendor != 0x10EC || d->device != 0x8139) continue;
        u32 bar = (u32)pci_cfg_read(d->bus, d->dev, d->fn, 0x10);
        if (!(bar & 1)) continue;
        io = bar & 0xFFFC;
        pci_cfg_write(d->bus, d->dev, d->fn, 0x04, (u32)pci_cfg_read(d->bus, d->dev, d->fn, 0x04) | 7);   /* I/O, memory, bus master */
        rtl_start(); nic_ok = 1; return;
    }
}

/* ---------- raw frames ---------- */
static void eth_send(const u8 *f, int len) {
    if (!net_up()) return;
    if (len < 60) { memset(txbuf[txcur] + len, 0, 60 - len); }
    memcpy(txbuf[txcur], f, len); if (len < 60) len = 60;
    outl(io + 0x20 + txcur * 4, (u32)txbuf[txcur]);
    outl(io + 0x10 + txcur * 4, len);
    for (int t = 0; t < 200000 && !(inl(io + 0x10 + txcur * 4) & 0x8000); t++) {}
    txcur = (txcur + 1) & 3; net_tx_pkts++;
}
static int rx_get(u8 *out, int max) {
    if (!net_up() || (inb(io + 0x37) & 1)) return 0;
    u8 *p = rxbuf + rxoff; u32 st = p[0] | (p[1] << 8), len = p[2] | (p[3] << 8);
    if (!(st & 1) || len < 18 || len > 1600) { rtl_start(); return 0; }
    int n = (int)len - 4; if (n > max) n = max;
    memcpy(out, p + 4, n);
    rxoff = (rxoff + len + 4 + 3) & ~3u; rxoff %= RXB;
    outw(io + 0x38, (u16)(rxoff - 16));
    net_rx_pkts++;
    return n;
}

/* ---------- helpers ---------- */
static u16 be16(const u8 *p) { return (p[0] << 8) | p[1]; }
static u32 be32(const u8 *p) { return ((u32)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static void put16(u8 *p, u32 v) { p[0] = v >> 8; p[1] = v; }
static void put32(u8 *p, u32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static u32 csum_add(u32 s, const u8 *p, int n) { for (; n > 1; n -= 2, p += 2) s += (p[0] << 8) | p[1]; if (n) s += p[0] << 8; return s; }
static u16 csum_fin(u32 s) { while (s >> 16) s = (s & 0xFFFF) + (s >> 16); return ~s; }

/* ---------- ARP ---------- */
static struct { u32 ip; u8 mac[6]; } arp[4];
static int arp_n;
static void arp_store(u32 ip, const u8 *m) {
    for (int i = 0; i < 4; i++) if (arp[i].ip == ip) { memcpy(arp[i].mac, m, 6); return; }
    arp[arp_n & 3].ip = ip; memcpy(arp[arp_n & 3].mac, m, 6); arp_n++;
}
static void arp_pkt(u8 op, const u8 *dmac, u32 tip, const u8 *tmac) {
    u8 f[42]; memcpy(f, dmac, 6); memcpy(f + 6, mac, 6); put16(f + 12, 0x0806);
    put16(f + 14, 1); put16(f + 16, 0x0800); f[18] = 6; f[19] = 4; put16(f + 20, op);
    memcpy(f + 22, mac, 6); put32(f + 28, my_ip); memcpy(f + 32, tmac, 6); put32(f + 38, tip);
    eth_send(f, 42);
}

/* ---------- state filled by the receive path ---------- */
static u8 icmp_id_seq_ok; static u16 icmp_seq;
static u8 dns_buf[512]; static int dns_len; static u16 dns_id;
static struct { int state; u32 snd, rcv, ip; u16 lport, rport; u8 *buf; int len, max, fin, rst, trunc; u32 last; } tc;
enum { T_CLOSED, T_SYN, T_EST };

static void ip_send(int proto, u32 dst, const u8 *pl, int len, u32 pseudo_sum);
static void tcp_seg(int flags, const u8 *data, int len, int mss) {
    static u8 s[1500]; int hl = mss ? 24 : 20;
    put16(s, tc.lport); put16(s + 2, tc.rport); put32(s + 4, tc.snd); put32(s + 8, tc.rcv);
    s[12] = hl << 2; s[13] = flags; put16(s + 14, 8192); put16(s + 16, 0); put16(s + 18, 0);
    if (mss) { s[20] = 2; s[21] = 4; put16(s + 22, 1460); }
    if (len) memcpy(s + hl, data, len);
    u8 ph[12]; put32(ph, my_ip); put32(ph + 4, tc.ip); ph[8] = 0; ph[9] = 6; put16(ph + 10, hl + len);
    u32 sum = csum_add(csum_add(0, ph, 12), s, hl + len);
    put16(s + 16, csum_fin(sum));
    ip_send(6, tc.ip, s, hl + len, 1);
}
static void tcp_in(u32 src, const u8 *s, int len) {
    if (tc.state == T_CLOSED || src != tc.ip || len < 20 || be16(s) != tc.rport || be16(s + 2) != tc.lport) return;
    int fl = s[13], hl = (s[12] >> 4) * 4; u32 seq = be32(s + 4), ack = be32(s + 8);
    if (fl & 4) { tc.rst = 1; tc.state = T_CLOSED; return; }
    if (tc.state == T_SYN) {
        if ((fl & 0x12) == 0x12 && ack == tc.snd) { tc.rcv = seq + 1; tc.state = T_EST; tcp_seg(0x10, 0, 0, 0); }
        return;
    }
    int pl = len - hl; if (pl < 0) return;
    if (seq != tc.rcv) { if (pl || (fl & 1)) tcp_seg(0x10, 0, 0, 0); return; }          /* out of order: ask again */
    if (pl) {
        int room = tc.max - tc.len, n = pl < room ? pl : room;
        if (n > 0) { memcpy(tc.buf + tc.len, s + hl, n); tc.len += n; }
        if (n < pl) tc.trunc = 1;
        tc.rcv += pl; tc.last = sys_ticks;
    }
    if (fl & 1) { tc.rcv++; tc.fin = 1; }
    if (pl || (fl & 1)) tcp_seg(0x10, 0, 0, 0);
}
static void udp_in(const u8 *s, int len) {
    if (len < 12 || be16(s) != 53 || be16(s + 2) != 40000) return;
    if (len - 8 <= (int)sizeof dns_buf && be16(s + 8) == dns_id) { memcpy(dns_buf, s + 8, len - 8); dns_len = len - 8; }
}
static void ip_in(const u8 *f, int n) {
    if (n < 34 || be16(f + 12) != 0x0800 || (f[14] >> 4) != 4) return;
    int ihl = (f[14] & 15) * 4, tot = be16(f + 16); u32 src = be32(f + 26);
    if (tot > n - 14) tot = n - 14;
    if (tot < ihl + 8 || be32(f + 30) != my_ip) return;
    const u8 *p = f + 14 + ihl; int pl = tot - ihl;
    if (f[23] == 1 && p[0] == 0 && pl >= 8 && be16(p + 6) == icmp_seq && be16(p + 4) == 0x4343) icmp_id_seq_ok = 1;
    else if (f[23] == 17) udp_in(p, pl);
    else if (f[23] == 6) tcp_in(src, p, pl);
}
static void net_pump(void) {
    static u8 f[1600]; int n;
    while ((n = rx_get(f, sizeof f)) > 0) {
        u16 et = be16(f + 12);
        if (et == 0x0806 && n >= 42) {
            arp_store(be32(f + 28), f + 22);
            if (be16(f + 20) == 1 && be32(f + 38) == my_ip) arp_pkt(2, f + 22, be32(f + 28), f + 22);   /* someone asks for us */
        } else if (et == 0x0800) ip_in(f, n);
    }
}
static int wait_ms(int ms, int (*done)(void), void (*poll)(void)) {      /* poll the card until done() or timeout; 1 = done */
    u32 t0 = sys_ticks, lim = ms / 10;
    for (;;) {
        net_pump();
        if (done && done()) return 1;
        if (net_abort || sys_ticks - t0 >= lim) return 0;
        if (poll) poll();
        __asm__ volatile("hlt");
    }
}
static int arp_mac(u32 ip, u8 *out) {
    u32 nh = ((ip & mask) == (my_ip & mask)) ? ip : gw_ip;
    for (int tries = 0; tries < 3; tries++) {
        for (int i = 0; i < 4; i++) if (arp[i].ip == nh) { memcpy(out, arp[i].mac, 6); return 1; }
        static const u8 bc[6] = { 255, 255, 255, 255, 255, 255 }, z[6] = { 0 };
        arp_pkt(1, bc, nh, z);
        u32 t0 = sys_ticks; while (sys_ticks - t0 < 40) { net_pump(); for (int i = 0; i < 4; i++) if (arp[i].ip == nh) goto got; __asm__ volatile("hlt"); }
        continue;
    got: ;
    }
    for (int i = 0; i < 4; i++) if (arp[i].ip == nh) { memcpy(out, arp[i].mac, 6); return 1; }
    return 0;
}
static void ip_send(int proto, u32 dst, const u8 *pl, int len, u32 unused) {
    (void)unused;
    static u8 f[1600]; static u16 id;
    if (len > 1480 || !arp_mac(dst, f)) return;
    memcpy(f + 6, mac, 6); put16(f + 12, 0x0800);
    f[14] = 0x45; f[15] = 0; put16(f + 16, 20 + len); put16(f + 18, ++id); put16(f + 20, 0x4000); f[22] = 64; f[23] = proto; put16(f + 24, 0);
    put32(f + 26, my_ip); put32(f + 30, dst); put16(f + 24, csum_fin(csum_add(0, f + 14, 20)));
    memcpy(f + 34, pl, len);
    eth_send(f, 34 + len);
}

/* ---------- ping ---------- */
static int icmp_done(void) { return icmp_id_seq_ok; }
int net_ping(u32 ip, int seq, u32 *ms) {
    if (!net_up()) return -1;
    u8 p[16]; memset(p, 0, 16); p[0] = 8; put16(p + 4, 0x4343); put16(p + 6, seq); memcpy(p + 8, "CCORE-11", 8);
    put16(p + 2, csum_fin(csum_add(0, p, 16)));
    icmp_id_seq_ok = 0; icmp_seq = seq; net_abort = 0;
    u32 t0 = sys_ticks; ip_send(1, ip, p, 16, 0);
    if (!wait_ms(2000, icmp_done, 0)) return -2;
    *ms = (sys_ticks - t0) * 10; return 0;
}

/* ---------- DNS ---------- */
static int dns_done(void) { return dns_len > 0; }
static u32 cache_ip; static char cache_host[48];
int net_resolve(const char *host, u32 *ip) {
    if (!net_up()) return -1;
    u32 a[4] = { 0 }; int part = 0, lit = 1;
    for (const char *p = host; *p; p++) { if (*p >= '0' && *p <= '9') a[part] = a[part] * 10 + (*p - '0'); else if (*p == '.' && part < 3) part++; else { lit = 0; break; } }
    if (lit && part == 3 && a[0] < 256 && a[1] < 256 && a[2] < 256 && a[3] < 256) { *ip = NET_IP(a[0], a[1], a[2], a[3]); return 0; }
    if (cache_ip && str_eq_nocase(cache_host, host)) { *ip = cache_ip; return 0; }
    u8 q[300], *o = q; int hl = strlen(host);
    if (hl < 1 || hl > 60) return -3;
    dns_id = 0x4300 + (sys_ticks & 255);
    put16(o, 40000); put16(o + 2, 53); put16(o + 4, 0); put16(o + 6, 0);      /* UDP header, filled below */
    u8 *d = o + 8; put16(d, dns_id); put16(d + 2, 0x0100); put16(d + 4, 1); put16(d + 6, 0); put16(d + 8, 0); put16(d + 10, 0);
    u8 *n = d + 12, *lenp = n++;
    for (const char *p = host;; p++) {
        if (*p == '.' || !*p) { *lenp = (u8)(n - lenp - 1); if (!*p) break; lenp = n++; } else *n++ = *p;
    }
    *n++ = 0; put16(n, 1); put16(n + 2, 1); n += 4;
    int ul = (int)(n - o); put16(o + 4, ul);
    u8 ph[12]; put32(ph, my_ip); put32(ph + 4, dns_ip); ph[8] = 0; ph[9] = 17; put16(ph + 10, ul);
    put16(o + 6, 0); u16 cs = csum_fin(csum_add(csum_add(0, ph, 12), o, ul)); put16(o + 6, cs ? cs : 0xFFFF);
    for (int tries = 0; tries < 2; tries++) {
        dns_len = 0; net_abort = 0;
        ip_send(17, dns_ip, o, ul, 0);
        if (wait_ms(2500, dns_done, 0)) break;
    }
    if (dns_len < 12) return -4;
    if ((dns_buf[3] & 15) != 0) return -5;                                      /* NXDOMAIN etc. */
    int an = be16(dns_buf + 6), pos = 12;
    while (pos < dns_len && dns_buf[pos]) pos += (dns_buf[pos] & 0xC0) == 0xC0 ? 2 : dns_buf[pos] + 1;
    pos += 5;
    for (int i = 0; i < an && pos + 12 <= dns_len; i++) {
        while (pos < dns_len && dns_buf[pos] && (dns_buf[pos] & 0xC0) != 0xC0) pos += dns_buf[pos] + 1;
        pos += (dns_buf[pos] & 0xC0) == 0xC0 ? 2 : 1;
        int ty = be16(dns_buf + pos), rl = be16(dns_buf + pos + 8);
        if (ty == 1 && rl == 4 && pos + 14 <= dns_len) { *ip = be32(dns_buf + pos + 10); cache_ip = *ip; str_ncpy(cache_host, host, 48); return 0; }
        pos += 10 + rl;
    }
    return -5;
}

/* ---------- HTTP over TCP ---------- */
static int tcp_est(void) { return tc.state == T_EST || tc.rst; }
static int tcp_end(void) { return tc.fin || tc.rst; }
static int find(const u8 *b, int n, const char *s) { int l = strlen(s); for (int i = 0; i + l <= n; i++) { int j = 0; while (j < l && (b[i + j] | 32) == (s[j] | 32)) j++; if (j == l) return i; } return -1; }
int net_http_get(const char *host, int port, const char *path, u8 *out, int max, int *status, char *loc, int locmax, void (*poll)(void)) {
    u32 ip; *status = 0; if (loc) loc[0] = 0;
    if (!net_up()) return -1;
    int r = net_resolve(host, &ip); if (r) return r;
    memset(&tc, 0, sizeof tc);
    static u16 nport; static u32 isn;                                           /* every connection gets a NEW local port + sequence number (redirects reconnect within one tick) */
    if (!nport) { nport = 49152 + (sys_ticks & 0x1FFF); isn = sys_ticks * 64007u + 12345; }
    isn = isn * 1664525u + 1013904223u; if (++nport < 49152) nport = 49152;
    tc.ip = ip; tc.rport = port; tc.lport = nport; tc.buf = out; tc.max = max - 1; tc.snd = isn;
    tc.state = T_SYN; net_abort = 0;
    for (int tries = 0; tries < 3 && tc.state == T_SYN; tries++) {
        tcp_seg(0x02, 0, 0, 1); tc.snd++;
        wait_ms(2000, tcp_est, poll); if (tc.state == T_SYN) tc.snd--;
        if (tc.rst || net_abort) break;
    }
    if (tc.rst) return -6;                                                      /* connection refused */
    if (tc.state != T_EST) return net_abort ? -9 : -7;                           /* timeout */
    static char req[600]; char *q = req;
    q = fmt_str(q, "GET "); q = fmt_str(q, path[0] ? path : "/"); q = fmt_str(q, " HTTP/1.0\r\nHost: "); q = fmt_str(q, host);
    q = fmt_str(q, "\r\nUser-Agent: CCORE-Browser/" OS_VERSION "\r\nAccept: text/html, text/plain\r\nConnection: close\r\n\r\n");
    int rl = (int)(q - req);
    tcp_seg(0x18, (u8 *)req, rl, 0); tc.snd += rl; tc.last = sys_ticks;
    for (;;) {                                                                  /* until FIN, RST, timeout (4 s without data) or cancel */
        if (wait_ms(500, tcp_end, poll)) break;
        if (net_abort || sys_ticks - tc.last > 400 || tc.len >= tc.max) break;
    }
    if (tc.state == T_EST && !tc.rst) { tcp_seg(0x11, 0, 0, 0); tc.snd++; }
    tc.state = T_CLOSED;
    if (net_abort) return -9;
    int n = tc.len; out[n] = 0;
    if (n < 12 || find(out, n, "HTTP/") != 0) return n ? -8 : -10;
    int code = 0; for (int i = 9; i < 12 && out[i] >= '0' && out[i] <= '9'; i++) code = code * 10 + out[i] - '0';
    *status = code;
    int he = find(out, n, "\r\n\r\n"), bo = he < 0 ? n : he + 4;
    if (loc && he > 0) { int li = find(out, he, "\nLocation:"); if (li >= 0) { li += 10; while (out[li] == ' ') li++; int k = 0; while (li < he && out[li] != '\r' && out[li] != '\n' && k < locmax - 1) loc[k++] = out[li++]; loc[k] = 0; } }
    int chunked = he > 0 && find(out, he, "transfer-encoding: chunked") >= 0;
    int bl = n - bo;
    if (chunked) {                                                              /* decode chunked in place */
        u8 *s = out + bo, *d = out; int left = bl;
        while (left > 0) {
            u32 sz = 0; while (left > 0 && *s != '\r') { int c = *s | 32; sz = sz * 16 + (c >= 'a' ? c - 'a' + 10 : *s - '0'); s++; left--; }
            s += 2; left -= 2; if (!sz || left <= 0) break;
            if ((int)sz > left) sz = left;
            memmove(d, s, sz); d += sz; s += sz + 2; left -= sz + 2;
        }
        bl = (int)(d - out);
    } else memmove(out, out + bo, bl);
    out[bl] = 0;
    return bl;
}
const char *net_err(int c) {
    switch (c) {
    case -1: return "No network adapter";
    case -3: return "Bad host name";
    case -4: return "DNS server did not answer";
    case -5: return "Host name not found";
    case -6: return "Connection refused";
    case -7: return "Connection timed out";
    case -8: return "Not an HTTP answer";
    case -9: return "Cancelled";
    case -10: return "Empty answer";
    }
    return "Network error";
}

static int net_drv_start(void) { nic_on = 1; if (!nic_ok) net_init(); else rtl_start(); return nic_ok ? 0 : -1; }
static void net_drv_stop(void) { if (nic_ok) outb(io + 0x37, 0); nic_on = 0; }
static const char *net_drv_info(void) { return !nic_ok ? "No RTL8139 (QEMU: -nic user,model=rtl8139)" : nic_on ? "RTL8139, 10.0.2.15 (QEMU user net)" : "Ejected: network is down"; }
DRIVER(drv_net, "Network", "NET.DRV", "RTL8139 Ethernet + TCP/IP", "Drivers/net.c", 0, net_drv_start, net_drv_stop, net_drv_info);
