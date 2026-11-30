/* CCORE v1.0 - drvman.c : Device Manager
 *
 *  Drivers   : every driver compiled into System/Drivers announces itself (DRIVER()); here you can
 *              Start (load) / Eject (stop the device) / Restart / Remove (delete the driver file) / Install (put it back)
 *              and Backup / Restore the whole \DRIVERS folder (copies live in \DRIVERS\DRVBAK as *.BAK).
 *              A removed driver stays unloaded after a reboot (recorded in \DRIVERS\DRIVERS.INF) until it is installed again.
 *              Drivers the system cannot run without (keyboard, display, disk) can be restarted but never ejected or removed.
 *  Hardware  : CPU, memory, disk and every PCI device found on the bus (vendor / device id, class).
 *  3D Test   : spinning cube / pyramid / octahedron drawn by the software 3D renderer (gfx3d.c) with polygon count and FPS;
 *              the "Racer 3D" button starts the third-party 3D car game.
 *  Keys      : Up/Down select, S start, E eject, R restart, 1/2/3 switch tab (3D tab: arrow keys tilt the model).      */
#include "DWM.h"

enum { ST_RUN, ST_STOP, ST_REMOVED };
enum { T_DRV, T_HW, T_3D };
#define MAXD 16
#define ND ((int)(__drivers_end - __drivers_start))
#define VIS 7
static u8 st[MAXD];
static struct { int tab, sel, top, hsel, htop, conf, shape, wire, spin, ax, ay, az, polys, fps, frames; u32 fps_t; char msg[24]; } d;
int drv_total(void) { return ND > MAXD ? MAXD : ND; }
const Driver *drv_at(int i) { return (i >= 0 && i < drv_total()) ? &__drivers_start[i] : 0; }
int drv_state(int i) { return (i >= 0 && i < MAXD) ? st[i] : ST_RUN; }

/* ---------- \DRIVERS folder, descriptor files, DRIVERS.INF ---------- */
static int ci_eq(const char *a, const char *b, int n) { for (int i = 0; i < n; i++) if ((a[i] | 32) != (b[i] | 32)) return 0; return 1; }
static int drv_dir(int create) {
    int i = fs_find("DRIVERS");
    if (i >= 0) return (fs_dir[i].pad[0] & DE_DIR) ? i : -1;
    if (!create) return -1;
    i = fs_mkdir("DRIVERS", 0);
    if (i < 0) return -1;
    fs_flag(i, DE_SYS, 1);
    return i;
}
static int put_file(const char *name, int parent, const char *txt, int len) {
    int i = fs_find(name);
    if (i < 0) { i = fs_create_in(name, parent); if (i < 0) return i; fs_flag(i, DE_SYS, 1); }
    return fs_write(i, txt, len) ? -3 : i;
}
static int desc_text(const Driver *dr, char *o) {
    char *p = fmt_str(o, "["); p = fmt_str(p, dr->file); p = fmt_str(p, "]\n"); p = fmt_str(p, dr->name); p = fmt_str(p, "\n");
    p = fmt_str(p, dr->desc); p = fmt_str(p, "\nSource: "); p = fmt_str(p, dr->src); p = fmt_str(p, dr->required ? "\nRequired: yes\n" : "\nRequired: no\n");
    return (int)(p - o);
}
static int ensure_file(const Driver *dr) {
    char b[200]; int dir = drv_dir(1);
    if (dir < 0) return -1;
    return put_file(dr->file, dir + 1, b, desc_text(dr, b));
}
#define INF "DRIVERS.INF"
static int inf_read(char *buf, int max) {
    int i = fs_find(INF), n = 0;
    if (i >= 0) { n = fs_read(i, buf, max - 1); if (n < 0) n = 0; }
    buf[n] = 0; return n;
}
static int inf_has(const char *file) {
    char b[400]; inf_read(b, sizeof b);
    int fl = strlen(file);
    for (char *p = b; *p;) {
        char *e = p; while (*e && *e != '\n' && *e != '\r') e++;
        if ((int)(e - p) == fl && ci_eq(p, file, fl)) return 1;
        p = e; while (*p == '\n' || *p == '\r') p++;
    }
    return 0;
}
static void inf_set(const char *file, int removed) {
    char b[400], o[420]; inf_read(b, sizeof b);
    int ol = 0, fl = strlen(file);
    for (char *p = b; *p;) {
        char *e = p; while (*e && *e != '\n' && *e != '\r') e++;
        int l = (int)(e - p);
        if (l > 0 && !(l == fl && ci_eq(p, file, fl)) && ol + l + 1 < (int)sizeof o - 24) { memcpy(o + ol, p, l); ol += l; o[ol++] = '\n'; }
        p = e; while (*p == '\n' || *p == '\r') p++;
    }
    if (removed) { memcpy(o + ol, file, fl); ol += fl; o[ol++] = '\n'; }
    int dir = drv_dir(1);
    if (dir >= 0) put_file(INF, dir + 1, o, ol);
}
static int file_present(const Driver *dr) { return fs_find(dr->file) >= 0; }

void drv_boot(void) {                                           /* at login: make sure the files exist, keep removed drivers unloaded */
    if (!fs_ok) return;
    int sv = cur_admin; cur_admin = 1;
    if (drv_dir(1) >= 0)
        for (int i = 0; i < drv_total(); i++) {
            const Driver *dr = drv_at(i);
            int removed = inf_has(dr->file) && !dr->required;
            if (removed) { dr->stop(); st[i] = ST_REMOVED; }
            else { if (!file_present(dr)) ensure_file(dr); if (st[i] == ST_REMOVED) st[i] = ST_RUN; }
        }
    cur_admin = sv;
}
const TpApp *tp_find(const char *name) {                        /* defined here so drvman can start the Racer; DWM.c uses it for the menu */
    for (const TpApp *t = __tp_start; t < __tp_end; t++) if (strlen(t->name) == strlen(name) && ci_eq(t->name, name, (int)strlen(name))) return t;
    return 0;
}

/* ---------- operations ---------- */
static void say(const char *m) { str_ncpy(d.msg, m, 24); }
static void op_start(int i) {
    const Driver *dr = drv_at(i); if (!dr) return;
    if (st[i] == ST_REMOVED) { say("Removed: Install first"); return; }
    if (dr->start()) { say("Started (no device)"); } else say("Started");
    st[i] = ST_RUN;
}
static void op_eject(int i) {
    const Driver *dr = drv_at(i); if (!dr) return;
    if (dr->required) { say("Required: cannot eject"); return; }
    if (st[i] == ST_REMOVED) { say("Driver is removed"); return; }
    dr->stop(); st[i] = ST_STOP; say("Device ejected");
}
static void op_restart(int i) {
    const Driver *dr = drv_at(i); if (!dr) return;
    if (st[i] == ST_REMOVED) { say("Removed: Install first"); return; }
    if (!dr->required) dr->stop();
    int r = dr->start(); st[i] = ST_RUN; say(r ? "Restarted (no device)" : "Restarted");
}
static void op_remove(int i) {
    const Driver *dr = drv_at(i); if (!dr) return;
    if (dr->required) { say("Required: cannot remove"); return; }
    if (st[i] == ST_REMOVED) { say("Already removed"); return; }
    int sv; if (!dwm_sudo_enter("Remove a driver", &sv)) { say("Cancelled"); return; }
    dr->stop();
    int f = fs_find(dr->file); if (f >= 0) fs_delete(f);
    inf_set(dr->file, 1); st[i] = ST_REMOVED;
    dwm_sudo_leave(sv); say("Driver removed");
}
static void op_install(int i) {
    const Driver *dr = drv_at(i); if (!dr) return;
    if (st[i] != ST_REMOVED && file_present(dr)) { say("Already installed"); return; }
    int sv; if (!dwm_sudo_enter("Install a driver", &sv)) { say("Cancelled"); return; }
    ensure_file(dr); inf_set(dr->file, 0);
    int r = dr->start(); st[i] = ST_RUN;
    dwm_sudo_leave(sv); say(r ? "Installed (no device)" : "Driver installed");
}
static void bak_name(const Driver *dr, char *o) {
    int l = 0; while (dr->file[l] && dr->file[l] != '.') l++;
    memcpy(o, dr->file, l); strcpy(o + l, ".BAK");
}
static void op_backup(void) {
    int sv; if (!dwm_sudo_enter("Back up the drivers", &sv)) { say("Cancelled"); return; }
    int dir = drv_dir(1), bd = dir >= 0 ? fs_find("DRVBAK") : -1;
    if (dir >= 0 && bd < 0) { bd = fs_mkdir("DRVBAK", dir + 1); if (bd >= 0) fs_flag(bd, DE_SYS, 1); }
    int n = 0;
    if (bd >= 0) {
        char buf[420];
        for (int i = 0; i < drv_total(); i++) {
            const Driver *dr = drv_at(i); int f = fs_find(dr->file);
            if (f < 0) continue;
            int len = fs_read(f, buf, sizeof buf); if (len < 0) continue;
            char nm[20]; bak_name(dr, nm);
            if (put_file(nm, bd + 1, buf, len) >= 0) n++;
        }
        int len = inf_read(buf, sizeof buf);
        put_file("DRIVERS.BAK", bd + 1, buf, len);
    }
    dwm_sudo_leave(sv);
    if (n) { char b[24], *p = fmt_u(b, n); fmt_str(p, " driver(s) saved"); say(b); } else say("Backup failed");
}
static void op_restore(void) {
    int bd = fs_find("DRVBAK");
    if (bd < 0) { say("No backup found"); return; }
    int sv; if (!dwm_sudo_enter("Restore the drivers", &sv)) { say("Cancelled"); return; }
    char buf[420]; int dir = drv_dir(1), n = 0;
    int ib = fs_find("DRIVERS.BAK");
    if (ib >= 0) { int len = fs_read(ib, buf, sizeof buf); if (len >= 0 && dir >= 0) put_file(INF, dir + 1, buf, len); }
    for (int i = 0; i < drv_total(); i++) {
        const Driver *dr = drv_at(i); char nm[20]; bak_name(dr, nm);
        int removed = inf_has(dr->file) && !dr->required;
        if (removed) { int f = fs_find(dr->file); if (f >= 0) fs_delete(f); dr->stop(); st[i] = ST_REMOVED; continue; }
        int b = fs_find(nm);
        if (b >= 0 && !file_present(dr) && dir >= 0) { int len = fs_read(b, buf, sizeof buf); if (len >= 0) put_file(dr->file, dir + 1, buf, len); }
        if (st[i] == ST_REMOVED) { dr->start(); st[i] = ST_RUN; }
        n++;
    }
    dwm_sudo_leave(sv);
    char b[24], *p = fmt_u(b, n); fmt_str(p, " driver(s) restored"); say(b);
}

/* ---------- UI (client 310 x 166: every text ends before x = 308) ---------- */
static const char *const state_name[3] = { "Running", "Ejected", "Removed" };
static void draw_drivers(void) {
    gfx_text(6, 19, "Driver", C_BLUE); gfx_text(110, 19, "File", C_BLUE); gfx_text(214, 19, "State", C_BLUE);
    gfx_sunken(3, 28, 292, VIS * 9 + 4, C_WHITE);
    int n = drv_total();
    for (int r = 0; r < VIS && d.top + r < n; r++) {
        int i = d.top + r, y = 30 + r * 9; const Driver *dr = drv_at(i);
        if (i == d.sel) gfx_rect(4, y, 290, 9, C_BLUE);
        u8 c = i == d.sel ? C_WHITE : C_BLACK;
        gfx_text_n(6, y + 1, dr->name, c, 12);
        gfx_text(110, y + 1, dr->file, c);
        gfx_text(214, y + 1, state_name[st[i]], i == d.sel ? C_WHITE : (st[i] == ST_RUN ? C_GREEN : st[i] == ST_STOP ? C_BROWN : C_RED));
        if (dr->required) gfx_text(286, y + 1, "*", i == d.sel ? C_WHITE : C_DGRAY);
    }
    gfx_vscroll(297, 28, 10, VIS * 9 + 4, d.top, n, VIS);
    const Driver *dr = drv_at(d.sel);
    if (dr) {
        char b[48];
        gfx_text_n(3, 99, dr->desc, C_BLACK, 37);
        gfx_text_n(3, 108, st[d.sel] == ST_REMOVED ? "Driver removed (file deleted)" : dr->info(), C_DGRAY, 37);
        char *p = fmt_str(b, "Source: "); p = fmt_str(p, dr->src); fmt_str(p, dr->required ? "  Required" : "");
        gfx_text_n(3, 117, b, C_DGRAY, 37);
    }
    gfx_button(3, 129, 40, 13, "Start", 0); gfx_button(45, 129, 40, 13, "Eject", 0); gfx_button(87, 129, 56, 13, "Restart", 0);
    gfx_button(145, 129, 48, 13, d.conf ? "Sure?" : "Remove", d.conf != 0); gfx_button(195, 129, 56, 13, "Install", 0);
    gfx_button(3, 145, 54, 13, "Backup", 0); gfx_button(59, 145, 58, 13, "Restore", 0);
    gfx_text_n(124, 148, d.msg, C_BLUE, 23);
}
static void draw_hw(void) {
    char b[64], *p;
    p = fmt_str(b, "CPU: "); fmt_str(p, cpu_ok ? cpu_name : "unknown"); gfx_text_n(3, 19, b, C_BLACK, 37);
    p = fmt_str(b, "RAM: "); p = fmt_u(p, ram_kb); fmt_str(p, " KB"); gfx_text_n(3, 28, b, C_BLACK, 37);
    p = fmt_str(b, "Disk: "); fmt_str(p, ata_ok ? ata_model : "none"); gfx_text_n(3, 37, b, C_BLACK, 37);
    gfx_text(6, 47, "PCI device", C_BLUE);
    gfx_sunken(3, 56, 292, VIS * 9 + 4, C_WHITE);
    int n = pci_count();
    for (int r = 0; r < VIS && d.htop + r < n; r++) {
        int i = d.htop + r, y = 58 + r * 9; const PciDev *v = pci_get(i);
        if (i == d.hsel) gfx_rect(4, y, 290, 9, C_BLUE);
        p = fmt_2d(b, v->bus); *p++ = ':'; p = fmt_2d(p, v->dev); *p++ = '.'; p = fmt_u(p, v->fn); *p++ = ' ';
        p = fmt_hex(p, v->vendor, 4); *p++ = ':'; p = fmt_hex(p, v->device, 4); *p++ = ' '; str_ncpy(p, pci_class_name(v->cls, v->sub), 19);
        gfx_text_n(6, y + 1, b, i == d.hsel ? C_WHITE : C_BLACK, 36);
    }
    gfx_vscroll(297, 56, 10, VIS * 9 + 4, d.htop, n, VIS);
    const PciDev *v = pci_get(d.hsel);
    if (v) {
        p = fmt_str(b, pci_vendor_name(v->vendor)); p = fmt_str(p, ", "); fmt_str(p, pci_class_name(v->cls, v->sub)); gfx_text_n(3, 126, b, C_BLACK, 37);
        p = fmt_str(b, "Class "); p = fmt_hex(p, v->cls, 2); p = fmt_str(p, ":"); p = fmt_hex(p, v->sub, 2); gfx_text_n(3, 135, b, C_DGRAY, 37);
    } else gfx_text(3, 126, "No PCI devices found", C_DGRAY);
    gfx_button(3, 146, 54, 13, "Rescan", 0);
    p = fmt_u(b, n); fmt_str(p, " device(s)"); gfx_text_n(64, 149, b, C_DGRAY, 20);
}
static void draw_3d(void) {
    static const char *const names[3] = { "Cube", "Pyramid", "Octahedron" };
    gfx_sunken(3, 19, 200, 112, C_BLACK);
    g3_view(3 + 100, 19 + 56, 110);
    V3 pos = { 0, 0, 300 };
    const G3Mesh *m = d.shape == 0 ? &g3_cube : d.shape == 1 ? &g3_pyramid : &g3_octa;
    d.polys = g3_mesh(m, pos, d.ax, d.ay, d.az, 256, d.wire ? G3_WIRE : 0);
    for (int i = 0; i < 3; i++) gfx_button(210, 19 + i * 16, 92, 13, names[i], d.shape == i);
    gfx_button(210, 67, 92, 13, "Wireframe", d.wire); gfx_button(210, 83, 92, 13, "Spin", d.spin); gfx_button(210, 99, 92, 13, "Racer 3D", 0);
    char b[24], *p = fmt_str(b, "FPS "); fmt_u(p, d.fps); gfx_text(210, 117, b, C_BLACK);
    p = fmt_str(b, "Polygons "); fmt_u(p, d.polys); gfx_text(210, 126, b, C_BLACK);
    gfx_text_n(3, 135, "Software 3D, fixed point, no FPU", C_DGRAY, 37);
    gfx_text_n(3, 146, "Arrow keys: tilt the model", C_DGRAY, 37);
    gfx_text_n(124, 148, d.msg, C_BLUE, 23);
}
static void draw(Window *w) {
    (void)w;
    static const char *const tn[3] = { "Drivers", "Hardware", "3D Test" };
    static const int tw[3] = { 62, 70, 62 };
    int x = 3;
    for (int i = 0; i < 3; i++) { gfx_button(x, 3, tw[i], 13, tn[i], d.tab == i); x += tw[i] + 2; }
    if (d.tab == T_DRV) draw_drivers(); else if (d.tab == T_HW) draw_hw(); else draw_3d();
}
static void tick(Window *w) {
    (void)w;
    d.frames++;
    if (sys_ticks - d.fps_t >= 100) { d.fps = (int)(d.frames * 100 / (sys_ticks - d.fps_t)); d.frames = 0; d.fps_t = sys_ticks; }
    if (d.tab == T_3D && d.spin) { d.ax += 1; d.ay += 2; }
}
static void sel_move(int *sel, int *top, int n, int delta) {
    *sel += delta; if (*sel < 0) *sel = 0; if (*sel > n - 1) *sel = n - 1; if (*sel < 0) *sel = 0;
    if (*sel < *top) *top = *sel;
    if (*sel >= *top + VIS) *top = *sel - VIS + 1;
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b;
    if (t != MOUSE_DOWN) return;
    if (ui_in(x, y, 3, 3, 62, 13)) { d.tab = T_DRV; return; }
    if (ui_in(x, y, 67, 3, 70, 13)) { d.tab = T_HW; return; }
    if (ui_in(x, y, 139, 3, 62, 13)) { d.tab = T_3D; return; }
    if (d.tab == T_DRV) {
        if (ui_in(x, y, 4, 30, 290, VIS * 9)) { int i = d.top + (y - 30) / 9; if (i < drv_total()) { d.sel = i; d.conf = 0; } return; }
        if (ui_in(x, y, 297, 28, 10, VIS * 9 + 4)) { sel_move(&d.sel, &d.top, drv_total(), y < 28 + 33 ? -3 : 3); return; }
        if (ui_in(x, y, 3, 129, 40, 13)) op_start(d.sel);
        else if (ui_in(x, y, 45, 129, 40, 13)) op_eject(d.sel);
        else if (ui_in(x, y, 87, 129, 56, 13)) op_restart(d.sel);
        else if (ui_in(x, y, 145, 129, 48, 13)) { if (d.conf) { d.conf = 0; op_remove(d.sel); } else { d.conf = 1; return; } }
        else if (ui_in(x, y, 195, 129, 56, 13)) op_install(d.sel);
        else if (ui_in(x, y, 3, 145, 54, 13)) op_backup();
        else if (ui_in(x, y, 59, 145, 58, 13)) op_restore();
        d.conf = 0;
    } else if (d.tab == T_HW) {
        if (ui_in(x, y, 4, 58, 290, VIS * 9)) { int i = d.htop + (y - 58) / 9; if (i < pci_count()) d.hsel = i; }
        else if (ui_in(x, y, 297, 56, 10, VIS * 9 + 4)) sel_move(&d.hsel, &d.htop, pci_count(), y < 56 + 33 ? -3 : 3);
        else if (ui_in(x, y, 3, 146, 54, 13)) { pci_scan(); d.hsel = d.htop = 0; }
    } else {
        for (int i = 0; i < 3; i++) if (ui_in(x, y, 210, 19 + i * 16, 92, 13)) d.shape = i;
        if (ui_in(x, y, 210, 67, 92, 13)) d.wire = !d.wire;
        else if (ui_in(x, y, 210, 83, 92, 13)) d.spin = !d.spin;
        else if (ui_in(x, y, 210, 99, 92, 13)) { const TpApp *a = tp_find("Racer 3D"); if (a) a->launch(); else say("Racer 3D not installed"); }
    }
}
static void key(Window *w, int k) {
    (void)w;
    if (k == '1') d.tab = T_DRV; else if (k == '2') d.tab = T_HW; else if (k == '3') d.tab = T_3D;
    else if (d.tab == T_DRV) {
        if (k == KEY_UP) sel_move(&d.sel, &d.top, drv_total(), -1); else if (k == KEY_DOWN) sel_move(&d.sel, &d.top, drv_total(), 1);
        else if (k == 's' || k == 'S') op_start(d.sel); else if (k == 'e' || k == 'E') op_eject(d.sel); else if (k == 'r' || k == 'R') op_restart(d.sel);
        d.conf = 0;
    } else if (d.tab == T_HW) {
        if (k == KEY_UP) sel_move(&d.hsel, &d.htop, pci_count(), -1); else if (k == KEY_DOWN) sel_move(&d.hsel, &d.htop, pci_count(), 1);
    } else {
        if (k == KEY_LEFT) d.ay -= 6; else if (k == KEY_RIGHT) d.ay += 6; else if (k == KEY_UP) d.ax -= 6; else if (k == KEY_DOWN) d.ax += 6;
        else if (k == ' ') d.spin = !d.spin;
    }
}
void drvman_launch(void) {
    Window *w = win_find(APP_DRVMAN);
    if (w) { win_focus(w); return; }
    w = win_create("Device Manager", APP_DRVMAN, 4, 4, 310, 166, app_mem_kb(sizeof d));
    if (!w) return;
    memset(&d, 0, sizeof d); d.spin = 1; d.fps_t = sys_ticks;
    w->draw = draw; w->mouse = mouse; w->key = key; w->tick = tick;
}
