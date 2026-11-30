/* CCORE v1.0 - av.c : antivirus
 *
 *  Engine   : signature scanner (case-insensitive byte patterns) + script heuristics (command-level analysis of
 *             .CMD/.BAT files), boot-sector check, kernel integrity check (FNV-1a hash of the kernel on disk,
 *             baseline kept in the superblock).
 *  Real-time: DWM.c calls av_scan_buf() on every fs_write()/fs_copy(); an infected write is BLOCKED.
 *             cmd.c scans AUTOEXEC.BAT / scripts before they are executed.
 *  Scanner  : quick scan (system, desktop and script files) and full scan of the whole disk, infected files are
 *             QUARANTINED (DE_QUAR flag: they can no longer be read, opened or copied).
 *  Test it  : save a file containing  CCORE-AV-TEST-STRING  (or the EICAR test string) in Notepad -> blocked.
 */
#include "DWM.h"

int av_bypass;
const char *av_last_threat;
int av_rt_on(void) { return !(cfg.av & AV_RT_OFF); }

/* ===================== engine ===================== */
typedef struct { const char *threat; const char *pat; } Sig;
static const Sig sigs[] = {
    { "EICAR-Test-File",        "EICAR-STANDARD-ANTIVIRUS-TEST-FILE" },
    { "CCORE-Test-Virus",       "CCORE-AV-TEST-STRING" },
    { "Boot.Stoned",            "YOUR PC IS NOW STONED" },
    { "Boot.Stoned",            "LEGALIZE MARIJUANA" },
    { "Boot.Brain",             "(C) BRAIN" },
    { "Boot.Brain",             "WELCOME TO THE DUNGEON" },
};
#define NSIG ((int)(sizeof sigs / sizeof sigs[0]))

static int up(int c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static int find_ci(const u8 *b, u32 n, const char *pat) {
    u32 m = strlen(pat);
    if (!m || n < m) return 0;
    for (u32 i = 0; i + m <= n; i++) {
        u32 k = 0;
        while (k < m && up(b[i + k]) == up(pat[k])) k++;
        if (k == m) return 1;
    }
    return 0;
}
static int has_ext(const char *n, const char *e) { int a = strlen(n), b = strlen(e); return a > b && str_eq_nocase(n + a - b, e); }
static int is_script_name(const char *n) { return has_ext(n, ".CMD") || has_ext(n, ".BAT"); }
static int starts(const char *s, const char *w) { int l = strlen(w); for (int i = 0; i < l; i++) if (s[i] != w[i]) return 0; return s[l] == 0 || s[l] == ' '; }
static int has(const char *s, const char *sub) { return find_ci((const u8 *)s, strlen(s), sub); }
static int sysname(const char *s) { return has(s, "DWM.SYS") || has(s, "CONFIG.SYS") || has(s, "AUTOEXEC.BAT"); }

/* command-level analysis of a script; returns the threat name or NULL */
static const char *scan_script(const u8 *b, u32 n, const char *fname) {
    int score = 0, copies = 0, autoexec = str_eq_nocase(fname, "AUTOEXEC.BAT");
    u32 i = 0;
    while (i < n) {
        char u[64]; int l = 0;
        while (i < n && b[i] != '\n') { if (b[i] != '\r' && l < 63) u[l++] = (char)up(b[i]); i++; }
        i++;
        u[l] = 0;
        char *p = u; while (*p == ' ' || *p == '@' || *p == '\t') p++;
        if (!*p) continue;
        if (starts(p, "BSOD")) return "CCORE.Crash.BSOD";
        if (starts(p, "TASKKILL") && (has(p, "DWM") || has(p, "/PID 0"))) return "CCORE.Kill.DWM";
        if ((starts(p, "DEL") || starts(p, "ERASE")) && sysname(p)) return "CCORE.Wiper.SysFile";
        if (starts(p, "ECHO")) { char *gt = p; while (*gt && *gt != '>') gt++; if (*gt && sysname(gt)) return "CCORE.Overwrite.SysFile"; }
        if (starts(p, "ATTRIB") && has(p, "-S")) score += 2;
        if ((starts(p, "REN") || starts(p, "RENAME")) && sysname(p)) score += 3;
        if (starts(p, "RESTART") || starts(p, "REBOOT") || starts(p, "SHUTDOWN")) { if (autoexec) return "CCORE.Boot.Loop"; score += 1; }
        if (starts(p, "RUNAS") || starts(p, "SU")) score += 1;
        if (starts(p, "COPY")) copies++;
    }
    if (copies >= 6) return "Worm.Script.Replicator";
    if (score >= 3) return "Heur.Script.Suspicious";
    return NULL;
}

int av_scan_buf(const u8 *buf, u32 n, const char *name, const char **threat) {
    const char *t = NULL;
    if (!name) name = "";
    for (int i = 0; i < NSIG && !t; i++) if (find_ci(buf, n, sigs[i].pat)) t = sigs[i].threat;
    if (!t && is_script_name(name)) t = scan_script(buf, n, name);
    if (!t) return 0;
    av_last_threat = t;
    if (threat) *threat = t;
    return 1;
}
int av_scan_file(int idx, const char **threat) {
    static u8 buf[FILE_MAXB];
    if (idx < 0 || idx >= MAX_FILES || !fs_dir[idx].used) return -1;
    if (fs_dir[idx].pad[0] & DE_DIR) return 0;
    av_bypass++;
    int n = fs_read(idx, buf, FILE_MAXB);
    av_bypass--;
    if (n < 0) return -1;
    return av_scan_buf(buf, n, fs_dir[idx].name, threat);
}
int av_check_boot(const char **threat) {
    static u8 sec[512];
    if (ata_read(0, 1, sec)) return -1;
    if (sec[510] != 0x55 || sec[511] != 0xAA) { av_last_threat = "Boot.Invalid.Signature"; if (threat) *threat = av_last_threat; return 1; }
    return av_scan_buf(sec, 512, "", threat);
}
u32 av_hash_kernel(void) {
    static u8 sec[16 * 512];
    u32 h = 2166136261u;
    for (int s = 0; s < KERNEL_SECTORS; s += 16) {
        if (ata_read(1 + s, 16, sec)) return 0;
        for (int i = 0; i < 16 * 512; i++) { h ^= sec[i]; h *= 16777619u; }
    }
    return h ? h : 1;
}

/* ---------- event history (RAM) ---------- */
#define HN 8
static struct { char tm[6], act[17], name[20], th[28]; } hist[HN];
static int hist_n;
void av_log(const char *action, const char *name, const char *threat) {
    int h, m, s; rtc_read(&h, &m, &s);
    memmove(&hist[1], &hist[0], sizeof hist[0] * (HN - 1));
    char *p = fmt_2d(hist[0].tm, h); *p++ = ':'; fmt_2d(p, m);
    str_ncpy(hist[0].act, action, 17); str_ncpy(hist[0].name, name, 20); str_ncpy(hist[0].th, threat, 28);
    if (hist_n < HN) hist_n++;
}

/* ===================== application ===================== */
enum { T_SCAN, T_QUAR, T_HIST, T_PROT, T_COUNT };
static const char *const tab_name[T_COUNT] = { "Scan", "Quarantine", "History", "Protection" };
#define PX 106
#define QVIS 9
static struct {
    int tab, scanning, quick, stage, pos, pct, scanned, threats, nhits, selq, topq;
    char cur[25], msg[28], kmsg[28];
    char hit[3][2][25];
} a;
static int qlist[MAX_FILES], nq;

static void add_hit(const char *name, const char *threat) {
    if (a.nhits < 3) { str_ncpy(a.hit[a.nhits][0], name, 25); str_ncpy(a.hit[a.nhits][1], threat, 25); a.nhits++; }
    a.threats++;
}
static int quick_target(int i) {
    return (fs_dir[i].pad[0] & (DE_SYS | DE_DESK)) || is_script_name(fs_dir[i].name) || has_ext(fs_dir[i].name, ".C");
}
static void scan_start(int quick) {
    if (a.scanning) return;
    a.scanning = 1; a.quick = quick; a.stage = 0; a.pos = 0; a.pct = 0; a.scanned = 0; a.threats = 0; a.nhits = 0;
    a.msg[0] = 0; str_ncpy(a.cur, "Starting...", 25);
}
static void finish(void) {
    a.scanning = 0; a.pct = 100; a.cur[0] = 0;
    if (a.threats) { char *p = fmt_str(a.msg, "Found: "); p = fmt_u(p, a.threats); fmt_str(p, " threat(s)"); }
    else strcpy(a.msg, "No threats found");
}
static void tick(Window *w) {
    (void)w;
    if (!a.scanning) return;
    const char *th = "";
    if (a.stage == 0) {                                          /* boot sector */
        str_ncpy(a.cur, "Boot sector", 25);
        int r = av_check_boot(&th); a.scanned++;
        if (r == 1) { add_hit("BOOT SECTOR", th); av_log("Detected", "BOOT SECTOR", th); }
        a.stage = 1; a.pct = 4; return;
    }
    if (a.stage == 1) {                                          /* kernel integrity */
        str_ncpy(a.cur, "Kernel integrity", 25);
        u32 h = av_hash_kernel(); a.scanned++;
        if (h && !av_khash) { av_khash = h; settings_save(); av_log("Baseline", "KERNEL", "Recorded"); }
        else if (h && h != av_khash) { add_hit("KERNEL", "Modified since baseline"); av_log("Detected", "KERNEL", "Modified"); }
        a.stage = 2; a.pos = 0; a.pct = 8; return;
    }
    int items = 0, steps = 0;                                    /* files: a few per frame so the bar animates */
    while (a.pos < MAX_FILES && items < 3 && steps < 64) {
        int i = a.pos++; steps++;
        if (!fs_dir[i].used || (fs_dir[i].pad[0] & (DE_DIR | DE_QUAR))) continue;
        if (a.quick && !quick_target(i)) continue;
        str_ncpy(a.cur, fs_dir[i].name, 25); a.scanned++; items++;
        if (av_scan_file(i, &th) == 1) {
            fs_flag(i, DE_QUAR, 1);
            add_hit(fs_dir[i].name, th); av_log("Quarantined", fs_dir[i].name, th);
        }
    }
    a.pct = 8 + a.pos * 92 / MAX_FILES;
    if (a.pos >= MAX_FILES) finish();
}
static void gather_q(void) {
    nq = 0;
    for (int i = 0; i < MAX_FILES; i++) if (fs_dir[i].used && (fs_dir[i].pad[0] & DE_QUAR)) qlist[nq++] = i;
    if (a.selq >= nq) a.selq = nq - 1;
    if (a.topq > nq - QVIS) a.topq = nq - QVIS;
    if (a.topq < 0) a.topq = 0;
}
static void draw(Window *w) {
    (void)w;
    char b[40], *p;
    for (int i = 0; i < T_COUNT; i++) gfx_button(2, 4 + i * 22, 96, 18, tab_name[i], a.tab == i);
    gfx_vline(100, 2, 164, C_DGRAY);
    /* shield */
    gfx_rect(40, 100, 20, 22, av_rt_on() ? C_GREEN : C_RED); gfx_frame(40, 100, 20, 22, C_BLACK);
    { const char *lab = av_rt_on() ? "OK" : "!!"; int tw = strlen(lab) * 8 - 1; gfx_text(40 + (20 - tw) / 2, 107, lab, C_WHITE); }   /* centered: was overflowing the 20px-wide shield */
    gfx_text(av_rt_on() ? 14 : 6, 128, av_rt_on() ? "Protected" : "UNPROTECTED", av_rt_on() ? C_GREEN : C_RED);   /* nav column is 100 px wide */
    gfx_text(PX, 4, tab_name[a.tab], C_BLUE); gfx_hline(PX, 14, 194, C_DGRAY);
    switch (a.tab) {
    case T_SCAN:
        gfx_button(PX, 20, 94, 14, "Quick scan", a.scanning && a.quick);
        gfx_button(PX + 98, 20, 94, 14, "Full scan", a.scanning && !a.quick);
        gfx_sunken(PX, 40, 194, 12, C_WHITE);
        for (int i = 0; i < a.pct * 23 / 100; i++) gfx_rect(PX + 2 + i * 8, 42, 7, 8, C_BLUE);
        gfx_text_n(PX, 56, a.scanning ? a.cur : "Idle", C_DGRAY, 24);
        p = fmt_str(b, "Scanned "); p = fmt_u(p, a.scanned); p = fmt_str(p, "  Threats "); fmt_u(p, a.threats);
        gfx_text(PX, 67, b, C_BLACK);
        gfx_text(PX, 78, a.msg, a.threats ? C_RED : C_GREEN);
        for (int i = 0; i < a.nhits; i++) {
            gfx_text_n(PX, 94 + i * 22, a.hit[i][0], C_BLACK, 24);
            gfx_text_n(PX + 8, 104 + i * 22, a.hit[i][1], C_RED, 23);
        }
        p = fmt_u(b, NSIG); p = fmt_str(p, " signatures + heuristics"); gfx_text(PX, 158, b, C_DGRAY);
        break;
    case T_QUAR:
        gather_q();
        gfx_sunken(PX, 20, 194, QVIS * 9 + 4, C_WHITE);
        for (int r = 0; r < QVIS && a.topq + r < nq; r++) {
            int i = a.topq + r, y = 22 + r * 9;
            if (i == a.selq) gfx_rect(PX + 1, y, 192, 9, C_BLUE);
            gfx_text(PX + 3, y + 1, fs_dir[qlist[i]].name, i == a.selq ? C_WHITE : C_BLACK);
        }
        if (!nq) gfx_text(PX + 3, 24, "Nothing in quarantine", C_DGRAY);
        gfx_button(PX, 110, 62, 14, "Restore", 0); gfx_button(PX + 66, 110, 62, 14, "Delete", 0);
        gfx_button(PX + 132, 110, 30, 14, "^", 0); gfx_button(PX + 164, 110, 30, 14, "v", 0);
        gfx_text(PX, 130, cur_admin ? "Restore: administrator" : "Restore needs admin", C_DGRAY);
        break;
    case T_HIST:
        if (!hist_n) gfx_text(PX, 22, "No events yet", C_DGRAY);
        for (int i = 0; i < hist_n && i < 5; i++) {
            int y = 20 + i * 29;
            p = fmt_str(b, hist[i].tm); p = fmt_str(p, " "); fmt_str(p, hist[i].act);
            gfx_text_n(PX, y, b, C_BLUE, 24);
            gfx_text_n(PX + 8, y + 9, hist[i].name, C_BLACK, 23);
            gfx_text_n(PX + 8, y + 18, hist[i].th, C_RED, 23);
        }
        break;
    case T_PROT:
        gfx_text(PX, 20, "Real-time protection", C_DGRAY);
        gfx_button(PX, 30, 120, 14, av_rt_on() ? "Protection: ON" : "Protection: OFF", !av_rt_on());
        gfx_text(PX, 50, "Scans every write, copy", C_BLACK); gfx_text(PX, 60, "and script before start.", C_BLACK);
        gfx_hline(PX, 74, 194, C_DGRAY);
        gfx_text(PX, 80, "Kernel integrity", C_DGRAY);
        gfx_button(PX, 90, 92, 14, "Check kernel", 0); gfx_button(PX + 96, 90, 98, 14, "Set baseline", 0);
        gfx_text(PX, 108, a.kmsg, C_BLACK);
        p = fmt_str(b, "Baseline "); if (av_khash) fmt_hex(p, av_khash, 8); else fmt_str(p, "none");
        gfx_text(PX, 120, b, C_DGRAY);
        gfx_text(PX, 136, cur_admin ? "Admin: may change all" : "Switch off / baseline:", C_DGRAY);
        if (!cur_admin) gfx_text(PX, 146, "administrator only", C_DGRAY);
        break;
    }
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b;
    if (t != MOUSE_DOWN) return;
    for (int i = 0; i < T_COUNT; i++) if (ui_in(x, y, 2, 4 + i * 22, 96, 18)) { a.tab = i; return; }
    switch (a.tab) {
    case T_SCAN:
        if (ui_in(x, y, PX, 20, 94, 14)) scan_start(1);
        else if (ui_in(x, y, PX + 98, 20, 94, 14)) scan_start(0);
        break;
    case T_QUAR:
        gather_q();
        if (ui_in(x, y, PX + 1, 22, 192, QVIS * 9)) { int i = a.topq + (y - 22) / 9; if (i < nq) a.selq = i; }
        else if (ui_in(x, y, PX + 132, 110, 30, 14)) { if (a.topq > 0) a.topq--; }
        else if (ui_in(x, y, PX + 164, 110, 30, 14)) { if (a.topq < nq - QVIS) a.topq++; }
        else if (ui_in(x, y, PX, 110, 62, 14) && a.selq >= 0 && a.selq < nq) {
            if (!cur_admin && !dwm_elevate("Restore a quarantined file")) return;
            int i = qlist[a.selq];
            fs_flag(i, DE_QUAR, 0); av_log("Restored", fs_dir[i].name, "By administrator");
        } else if (ui_in(x, y, PX + 66, 110, 62, 14) && a.selq >= 0 && a.selq < nq) {
            int i = qlist[a.selq], r;
            char nm[20]; str_ncpy(nm, fs_dir[i].name, 20);
            r = fs_delete(i);
            if (r == -5) { int sv; if (!dwm_sudo_enter("Delete a protected file", &sv)) return; r = fs_delete(i); dwm_sudo_leave(sv); }
            if (r) dwm_message("Disk error");
            else av_log("Deleted", nm, "From quarantine");
        }
        break;
    case T_PROT:
        if (ui_in(x, y, PX, 30, 120, 14)) {
            if (av_rt_on() && !cur_admin && !dwm_elevate("Switch real-time protection off")) return;
            cfg.av ^= AV_RT_OFF; settings_save();
            av_log("Real-time", av_rt_on() ? "ENABLED" : "DISABLED", "Setting changed");
        } else if (ui_in(x, y, PX, 90, 92, 14)) {
            u32 h = av_hash_kernel();
            if (!h) strcpy(a.kmsg, "Disk read error");
            else if (!av_khash) strcpy(a.kmsg, "No baseline recorded");
            else if (h == av_khash) strcpy(a.kmsg, "Kernel is unchanged");
            else strcpy(a.kmsg, "KERNEL WAS MODIFIED!");
        } else if (ui_in(x, y, PX + 96, 90, 98, 14)) {
            if (!cur_admin && !dwm_elevate("Update the kernel baseline")) return;
            u32 h = av_hash_kernel();
            if (!h) { strcpy(a.kmsg, "Disk read error"); return; }
            av_khash = h; settings_save(); strcpy(a.kmsg, "Baseline updated"); av_log("Baseline", "KERNEL", "Updated by admin");
        }
        break;
    }
}
static void key(Window *w, int k) { (void)w; if (k == KEY_ESC) win_close(w); }
void av_launch(void) {
    Window *w = win_find(APP_AV);
    if (w) { win_focus(w); return; }
    w = win_create("Antivirus", APP_AV, 6, 2, 304, 168, app_mem_kb(sizeof a + sizeof qlist + FILE_MAXB));
    if (!w) return;
    memset(&a, 0, sizeof a); a.selq = -1;
    w->draw = draw; w->mouse = mouse; w->key = key; w->tick = tick;
}
