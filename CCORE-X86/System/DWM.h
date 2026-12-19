/* CCORE v1.1 - DWM.h : system headers, macros & interface structures */
#ifndef DWM_H
#define DWM_H

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef signed char s8;
typedef short s16;
typedef int s32;
#define NULL ((void *)0)

#define OS_NAME "CCORE"
#define OS_VERSION "1.1"

extern int scr_w, scr_h;
#define SCR_W scr_w
#define SCR_H scr_h
#define TASKBAR_H 15
#define DESK_H (SCR_H - TASKBAR_H)
#define BORDER 3
#define TITLE_H 10
#define CLI_X BORDER
#define CLI_Y (BORDER + TITLE_H + 1)
#define MAX_WINDOWS 16
#define RES_COUNT 5                  /* 320x200, 640x480, 720x480, 800x600, 1024x768 */
#define MAX_FILES 256                /* was 64: directory now spans 16 sectors */
#define FILE_SECT 8
#define FILE_MAXB (FILE_SECT * 512)
#define NAME_MAX_LEN 19

/* ---- disk layout (LBA) ----
 *   0 boot | 1..299 kernel | 300 superblock | 301..316 directory | 400..2447 file data (8 sectors/file)
 *   2500 install media: boot sector | 2501..2756 install media: CCORE kernel | 2800..3055 install media: Setup kernel
 *   3200.. backup slots (BK_SLOTS x BK_SLOT_SECT sectors)                                                  */
#define KERNEL_SECTORS 299               /* kernel image area LBA 1..299 (v1.1: was 288; the superblock is at 300). The loader reads 320 sectors, the rest is ignored */
#define FS_SUPER_LBA 300
#define FS_DIR_LBA 301
#define FS_DIR_SECTS (MAX_FILES * 32 / 512)
#define FS_DATA_LBA 400
#define MEDIA_BOOT_LBA 2500
#define MEDIA_KERNEL_LBA 2501
#define MEDIA_SETUP_LBA 2800
#define BK_BASE 3200
#define BK_SLOTS 2
#define BK_SLOT_SECT 2400
/* backup slot layout (offsets from the slot start): header | boot | kernel | superblock | directory | per-file data */
#define BK_BOOT 1
#define BK_KERN 2
#define BK_SUPER (BK_KERN + KERNEL_SECTORS)
#define BK_DIR (BK_SUPER + 1)
#define BK_DATA 320                      /* data of file i at BK_DATA + i * 8; BK_DATA + 256 * 8 <= BK_SLOT_SECT (v1.1: was 310) */

enum { C_BLACK, C_BLUE, C_GREEN, C_CYAN, C_RED, C_MAGENTA, C_BROWN, C_LGRAY,
       C_DGRAY, C_LBLUE, C_LGREEN, C_LCYAN, C_LRED, C_LMAGENTA, C_YELLOW, C_WHITE };

enum { APP_NONE, APP_CALC, APP_CVER, APP_FILEMGR, APP_NOTEPAD, APP_PAINT,
       APP_SETTINGS, APP_TASKMAN, APP_MSG, APP_CMD, APP_AV, APP_MINES, APP_REVERSI, APP_CLOCK, APP_HEXVIEW, APP_DISKTOOL, APP_DRVMAN,
       APP_VOLUME, APP_BROWSER, APP_NETTOOL, APP_SYSMON };
#define APP_THIRD 32                 /* third-party apps pick APP_THIRD + n for their window id (Racer 3D = +0, v1.1 apps = +1..+8) */

#define KEY_ESC 27
#define KEY_BS 8
#define KEY_TAB 9
#define KEY_ENTER 10
#define KEY_LEFT 0x101
#define KEY_RIGHT 0x102
#define KEY_UP 0x103
#define KEY_DOWN 0x104
#define KEY_HOME 0x105
#define KEY_END 0x106
#define KEY_DEL 0x107
#define KEY_PGUP 0x108
#define KEY_PGDN 0x109
#define KEY_F4 0x10A
#define KEY_F8 0x10B
#define KEY_F2 0x10C
#define KEY_F5 0x10D
#define KEY_CTRL(c) (0x200 + ((c) - 'a'))      /* Ctrl+letter, e.g. KEY_CTRL('c') */
#define KEY_CAD 0x21A                          /* Ctrl+Alt+Del */
#define KEY_WIN 0x21B                          /* Super (Windows) key tapped alone */
#define KEY_WIN_D 0x21C                        /* Super+D : show desktop */
#define KEY_ALT_F4 0x21D                       /* Alt+F4 : close the focused window (v1.1) */
#define KEY_VOL_UP 0x21E                       /* volume up   : media key or Ctrl+Alt+Up   (v1.1) */
#define KEY_VOL_DN 0x21F                       /* volume down : media key or Ctrl+Alt+Down (v1.1) */
#define KEY_VOL_MUTE 0x220                     /* mute        : media key or Ctrl+Alt+End  (v1.1) */
#define MOD_SHIFT 1
#define MOD_CTRL 2
#define MOD_ALT 4
#define MOD_SUPER 8
extern volatile int kbd_mods;                  /* modifier keys held right now (MOD_*) */

#define MOUSE_DOWN 1
#define MOUSE_MOVE 2
#define MOUSE_UP 3
#define BTN_L 1
#define BTN_R 2

typedef struct { u32 edi, esi, ebp, esp_d, ebx, edx, ecx, eax, int_no, err_code, eip, cs, eflags; } Regs;
typedef struct { int type, x, y, btn; } MouseEvt;

typedef struct Window Window;
struct Window {
    int used, pid, app;
    int x, y, cw, ch;                 /* outer position, client size */
    int rx, ry, rcw, rch;             /* restore geometry */
    int minimized, maximized;
    u8 hid;                           /* minimized by "show desktop" (Super+D), restored by the next Super+D */
    char title[32];
    u8 bg;
    u32 start_tick, mem_kb;
    void (*draw)(Window *);
    void (*mouse)(Window *, int type, int x, int y, int btn);  /* client coords */
    void (*key)(Window *, int key);
    void (*tick)(Window *);
    void (*onclose)(Window *);
};

/* SettingsDisk = the 8 bytes that have ALWAYS lived in the superblock (the superblock layout must never move, or old disks
 * would lose icons / admin password). Everything newer (btnfx, Notepad style, ...) is stored per user in \USERS\<name>\<name>.CFG. */
typedef struct { u8 wall_color, wall_pattern, theme, trails, trail_len, mouse_speed, res, av; } SettingsDisk;
typedef struct { u8 wall_color, wall_pattern, theme, trails, trail_len, mouse_speed, res, av;   /* av: bit0 = real-time protection OFF */
                 u8 btnfx, np_fg, np_bg, np_scale, np_flags;
                 u8 vol, vmute; } Settings;   /* vol 0..100, vmute 1 = muted (v1.1, stored per user) */
#define NPF_BOLD 1                   /* Notepad style flags (Settings.np_flags) */
#define NPF_LINES 2
#define NPF_WRAP 4
#define NPF_STATUS 8
#define AV_RT_OFF 1
/* btnfx: button press effect. 0 (and any disks saved before this field existed, which read back as 0) = Modern,
 * so upgrading a disk keeps today's animated look unchanged; 1 = Classic (instant, no animation); 2 = None. */
#define BTNFX_MODERN 0
#define BTNFX_CLASSIC 1
#define BTNFX_NONE 2
#define NUM_BTNFX 3
extern const char *const btnfx_names[NUM_BTNFX];
typedef struct { char name[20]; u32 size; u32 lba; u8 used; u8 pad[3]; } __attribute__((packed)) DirEntry;

#define DE_SYS 1                     /* DirEntry.pad[0] flag: system file (admin only) */
#define DE_QUAR 2                    /* quarantined by the antivirus (cannot be read / opened) */
#define DE_DIR 4                     /* folder (no data) */
#define DE_DESK 8                    /* shown on the desktop */
/* DirEntry.pad[1..2] = parent folder: 0 = root, otherwise (directory index + 1) */
static inline int de_parent(const DirEntry *d) { return d->pad[1] | (d->pad[2] << 8); }
static inline void de_set_parent(DirEntry *d, int p) { d->pad[1] = p & 255; d->pad[2] = (p >> 8) & 255; }
#define NUM_THEMES 5
#define NUM_PATTERNS 5
extern Settings cfg;
extern const char *const theme_names[NUM_THEMES];
extern const u8 theme_active[NUM_THEMES], theme_text[NUM_THEMES];
extern const char *const pattern_names[NUM_PATTERNS];

extern volatile u32 sys_ticks;
extern u32 ram_kb;
extern char cpu_name[49];
extern int cpu_ok, has_user, mouse_found, mouse_x, mouse_y;
extern volatile int mouse_btn;
extern char cur_user[16], acct_user[16], acct_pass[16], admin_pass[16];
extern int cur_admin, cur_guest, cur_res, vbe_ok, cur_home;     /* cur_home: folder index + 1 of \USERS\<me>, 0 = none */
extern u32 av_khash;                 /* kernel hash baseline kept in the superblock (0 = not recorded) */
extern const int res_w[RES_COUNT], res_h[RES_COUNT];
extern const char *const res_names[RES_COUNT];
extern Window wins[MAX_WINDOWS];
extern int zorder[MAX_WINDOWS], zcount;
extern int ata_ok, fs_ok;
extern u32 ata_sectors;
extern char ata_model[41];
extern DirEntry fs_dir[MAX_FILES];
extern u8 __bss_end[];
extern int press_x, press_y, pressing;
extern u32 release_tick;
extern u8 *vga_fb;
/* drivers (System/Drivers) */
void ata_init(void);
void irq_keyboard(void);
void irq_mouse(void);
void mouse_init(void);
int vga_set_mode(int r, int w, int h);

/* ports */
static inline void outb(u16 p, u8 v) { __asm__ volatile("outb %0,%1" : : "a"(v), "Nd"(p)); }
static inline u8 inb(u16 p) { u8 v; __asm__ volatile("inb %1,%0" : "=a"(v) : "Nd"(p)); return v; }
static inline void outw(u16 p, u16 v) { __asm__ volatile("outw %0,%1" : : "a"(v), "Nd"(p)); }
static inline void outl(u16 p, u32 v) { __asm__ volatile("outl %0,%1" : : "a"(v), "Nd"(p)); }
static inline u32 inl(u16 p) { u32 v; __asm__ volatile("inl %1,%0" : "=a"(v) : "Nd"(p)); return v; }
static inline u16 inw(u16 p) { u16 v; __asm__ volatile("inw %1,%0" : "=a"(v) : "Nd"(p)); return v; }
static inline int ui_in(int px, int py, int x, int y, int w, int h) { return px >= x && px < x + w && py >= y && py < y + h; }
static inline u32 app_mem_kb(u32 bytes) { return 4 + (bytes + 1023) / 1024; }

/* libc-lite */
void *memset(void *d, int c, u32 n);
void *memcpy(void *d, const void *s, u32 n);
void *memmove(void *d, const void *s, u32 n);
u32 strlen(const char *s);
int strcmp(const char *a, const char *b);
char *strcpy(char *d, const char *s);
void str_ncpy(char *d, const char *s, int n);
int str_eq_nocase(const char *a, const char *b);
char *fmt_u(char *d, u32 v);
char *fmt_hex(char *d, u32 v, int digits);
char *fmt_2d(char *d, u32 v);
char *fmt_str(char *d, const char *s);
void fmt_hms(char *d, u32 secs);

/* graphics (coordinates are relative to the current origin) */
void gfx_set_origin(int x, int y);
void gfx_set_clip(int x0, int y0, int x1, int y1);
void gfx_pixel(int x, int y, u8 c);
void gfx_rect(int x, int y, int w, int h, u8 c);
void gfx_hline(int x, int y, int w, u8 c);
void gfx_vline(int x, int y, int h, u8 c);
void gfx_frame(int x, int y, int w, int h, u8 c);
void gfx_bevel(int x, int y, int w, int h, int raised);
void gfx_sunken(int x, int y, int w, int h, u8 bg);
void gfx_button(int x, int y, int w, int h, const char *label, int pressed);
void gfx_char(int x, int y, int ch, u8 c);
void gfx_text(int x, int y, const char *s, u8 c);
void gfx_text_n(int x, int y, const char *s, u8 c, int n);
void gfx_text_big(int x, int y, const char *s, u8 c, int scale);
void gfx_blit(int x, int y, int w, int h, const u8 *src);
void gfx_vscroll(int x, int y, int w, int h, int pos, int total, int visible);
void gfx_flip(void);

/* windows */
Window *win_create(const char *title, int app, int x, int y, int cw, int ch, u32 mem_kb);
Window *win_find(int app);
Window *win_by_pid(int pid);
void win_close(Window *w);
void win_focus(Window *w);
Window *win_top(void);
void dwm_message(const char *text);

/* system */
u32 uptime_secs(void);
void rtc_read(int *h, int *m, int *s);
void rtc_date(int *y, int *mo, int *d);
int kbd_get(void);
int mouse_next(MouseEvt *e);
void draw_mouse(void);
void gfx_reset(void);
void gfx_wallpaper(void);
void icons_arrange(void);
int fs_format(const char *admin_pw, const char *user, const char *pass);
int fs_is_sys(int idx);
int fs_rename(int idx, const char *newname);
int fs_set_sys(int idx, int on);
int fs_flag(int idx, u8 flag, int on);                 /* DE_QUAR / DE_DESK (no admin needed), DE_SYS needs admin */
int fs_mkdir(const char *name, int parent);
int fs_create_in(const char *name, int parent);
int fs_media_present(void);                            /* install media payload found on the disk? */
int fs_copy(int src, const char *dst);
int fs_move(int idx, int newparent);                   /* newparent = folder index + 1, 0 = root; -5 admin, -9 invalid */
int fs_unique_name(const char *base, char *out);       /* base, or BASE_2.EXT ... : a name that is free right now */
int fs_is_under(int idx, int folder);                  /* 1 if entry idx lies inside folder (any depth) */
/* file clipboard shared by the File Manager and the desktop (Ctrl+C / Ctrl+X / Ctrl+V) */
void fclip_set(const int *list, int n, int cut);
int fclip_count(void);
int fclip_is_cut(void);
int fclip_has(int idx);
int fs_paste(int parent, int desk, int *count);        /* 0 ok, <0 first error; *count = items pasted */
/* text clipboard (Notepad, Command Prompt) */
#define CLIP_MAX 4096
extern char clip_buf[CLIP_MAX];
extern int clip_len;
void clip_set(const char *s, int n);
/* administrator permission: a password prompt instead of a plain "access denied" */
int dwm_elevate(const char *what);                     /* 1 = right admin password; locked for the whole session after a wrong one */
int dwm_sudo_enter(const char *what, int *saved);      /* 1 = may continue (cur_admin is forced on until dwm_sudo_leave) */
void dwm_sudo_leave(int saved);
void setup_run(void);
void sleep_ticks(u32 n);
void sys_reboot(void);
void sys_shutdown(void);
void bsod_manual(void);
void bsod_stop(const char *name, const char *detail);
int dwm_set_resolution(int r);
void vbe_init(void);
u32 gfx_fb_addr(void);
u32 read_cr0(void);
void wallpaper_rebuild(void);
void settings_save(void);
void settings_apply(void);

/* disk / file system */
int ata_read(u32 lba, u32 count, void *buf);
int ata_write(u32 lba, u32 count, const void *buf);
int fs_find(const char *name);
int fs_create(const char *name);
int fs_delete(int idx);
int fs_read(int idx, void *buf, u32 max);
int fs_write(int idx, const void *buf, u32 size);
int fs_rescan(void);

/* apps */
void calc_launch(void);
void cver_launch(void);
void filemgr_launch(void);
void notepad_launch(void);
void notepad_open_file(const char *name);
void paint_launch(void);
void settings_launch(void);
void taskman_launch(void);
void cmd_launch(int admin);
void filemgr_launch_dir(int idx);
void av_launch(void);
void minesweeper_launch(void);
void reversi_launch(void);
void clock_launch(void);
void hexview_launch(void);
void hexview_open(const char *name);
void disktool_launch(void);
void drvman_launch(void);
void volume_launch(void);
void volume_step(int delta);                                  /* hotkeys: change the volume by delta % and show the mixer */
void volume_toggle_mute(void);
void browser_launch(void);
void nettool_launch(void);
void sysmon_launch(void);
int disk_check(int repair, void (*say)(const char *line));   /* file-system check (CHKDSK); returns the number of problems found */
int fs_dir_flush(void);                                       /* write the whole directory back to disk */

/* ---- driver registry: every source file in System/Drivers announces itself with DRIVER(); Device Manager (drvman) lists them ---- */
typedef struct Driver {
    const char *name;              /* "Keyboard" */
    const char *file;              /* descriptor file in \DRIVERS, e.g. "KEYBOARD.DRV" */
    const char *desc;              /* one line, at most 37 characters */
    const char *src;               /* "Drivers/keyboard.c" */
    int required;                  /* 1 = the system cannot run without it: it cannot be ejected or removed */
    int (*start)(void);            /* (re)initialise the hardware, 0 = ok */
    void (*stop)(void);            /* quiesce the hardware (eject) */
    const char *(*info)(void);     /* live one-line status, at most 37 characters */
} Driver;
#define DRIVER(sym, ...) const Driver sym __attribute__((section(".drivers"), used)) = { __VA_ARGS__ }
extern const Driver __drivers_start[], __drivers_end[];
int drv_total(void);
const Driver *drv_at(int i);
int drv_state(int i);                                         /* 0 running, 1 ejected, 2 removed */
void drv_boot(void);                                          /* at login: \DRIVERS files, removed drivers stay unloaded */

/* ---- third-party apps: a source file in Apps/Third-party just adds  TP_APP("Name", TP_GAMES, launch_fn);  and is listed in the Start menu ---- */
#define TP_PROGRAMS 0
#define TP_GAMES 1
#define TP_SYSTEM 2
typedef struct { const char *name; int cat; void (*launch)(void); } TpApp;
#define TP_APP(nm, cat, fn) const TpApp tp_##fn __attribute__((section(".tpapps"), used)) = { nm, cat, fn }
extern const TpApp __tp_start[], __tp_end[];
const TpApp *tp_find(const char *name);

/* ---- PC speaker (Drivers/speaker.c) and PCI bus (Drivers/pci.c) ---- */
void spk_beep(int hz, int ms);                                /* non-blocking; spk_poll() switches it off again */
void spk_off(void);
void spk_poll(void);
typedef struct { u8 bus, dev, fn, cls, sub; u16 vendor, device; } PciDev;
void pci_scan(void);
int pci_count(void);
const PciDev *pci_get(int i);
const char *pci_class_name(int cls, int sub);
const char *pci_vendor_name(int vendor);
int kbd_held(int scancode, int ext);                          /* 1 while that key is physically held down */

/* ---- tiny fixed-point software 3D renderer (System/gfx3d.c, no FPU) ---- */
typedef struct { int x, y, z; } V3;
typedef struct { u8 n; u8 i[4]; u8 fam; } G3Face;             /* convex face, vertices counter-clockwise seen from outside */
typedef struct { int nv; const V3 *v; int nf; const G3Face *f; } G3Mesh;
#define G3_WIRE 1                                             /* flags for g3_mesh() */
#define G3_NOCULL 2
enum { G3_RED, G3_GREEN, G3_BLUE, G3_CYAN, G3_MAGENTA, G3_YELLOW, G3_GRAY, G3_WHITE, G3_BLACK, G3_FAMS };
int g3_sin(int a);                                            /* a: 0..255 = one turn, result -256..256 */
int g3_cos(int a);
void g3_view(int cx, int cy, int focal);                      /* projection centre (window coordinates) and focal length */
int g3_project(V3 v, int *sx, int *sy);                       /* 0 if the point is behind the camera */
V3 g3_rot(V3 v, int ax, int ay, int az);
void g3_line(int x0, int y0, int x1, int y1, u8 c);
void g3_poly(const int *xs, const int *ys, int n, u8 dark, u8 light, int shade);   /* shade 0 dark, 1 dithered, 2 light */
int g3_mesh(const G3Mesh *m, V3 pos, int ax, int ay, int az, int scale256, int flags);   /* returns polygons drawn */
int g3_isqrt(int v);
extern const G3Mesh g3_cube, g3_pyramid, g3_octa;             /* test meshes */
void cmd_run_file(const char *name);                    /* run a .CMD/.BAT script in the Command Prompt */

/* antivirus (av.c) */
extern int av_bypass;                                  /* set while the scanner itself reads files */
extern const char *av_last_threat;
int av_rt_on(void);
int av_scan_buf(const u8 *buf, u32 n, const char *name, const char **threat);   /* 1 = infected */
int av_scan_file(int idx, const char **threat);        /* 0 clean, 1 infected, -1 read error */
int av_check_boot(const char **threat);                /* boot sector: 0 clean, 1 infected, -1 error */
u32 av_hash_kernel(void);                              /* FNV-1a of the kernel on disk (0 on error) */
void av_log(const char *action, const char *name, const char *threat);

/* backup / recovery (recovery.c) */
typedef struct { int valid, y, mo, d, h, mi; u32 nfiles, sectors; } BkInfo;
int bk_info(int slot, BkInfo *out);
int bk_create(int slot, void (*prog)(int));            /* 0 ok, <0 error */
int bk_restore(int slot, void (*prog)(int));
int bk_delete(int slot);
void bk_progress_draw(int pct);
void recovery_run(void);

/* ---- sound (Drivers/speaker.c): Sound Blaster 16 PCM with real volume, PC speaker fallback (v1.1) ---- */
void snd_init(void);                                          /* probe the Sound Blaster (called once at boot) */
int snd_hw(void);                                             /* 1 = Sound Blaster 16 found (volume is real), 0 = PC speaker only */
const char *snd_name(void);
void snd_set_volume(int v);                                   /* 0..100, saved with the user settings */
void snd_set_mute(int m);
void snd_test(void);

/* ---- network (Drivers/net.c): RTL8139 + ARP/IPv4/ICMP/UDP/DNS/TCP, static QEMU user-mode address (v1.1) ---- */
int pci_cfg_read(int bus, int dev, int fn, int off);
void pci_cfg_write(int bus, int dev, int fn, int off, u32 v);
void net_init(void);                                           /* probe + initialise the RTL8139 (called once at boot) */
int net_up(void);                                             /* 1 = adapter found and initialised */
const char *net_name(void);
const u8 *net_mac(void);
u32 net_ip(void);                                             /* big-endian packed a.b.c.d helpers: NET_IP(a,b,c,d) */
#define NET_IP(a, b, c, d) (((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(c) << 8) | (u32)(d))
u32 net_gateway(void);
u32 net_dns(void);
int net_resolve(const char *host, u32 *ip);                   /* literal a.b.c.d or DNS; 0 ok */
int net_ping(u32 ip, int seq, u32 *ms);                       /* 0 reply, <0 timeout / error */
/* HTTP GET (plain http only). Returns the body length (>= 0) or a negative error. *status gets the HTTP code, loc the Location header. */
int net_http_get(const char *host, int port, const char *path, u8 *out, int max, int *status, char *loc, int locmax, void (*poll)(void));
const char *net_err(int code);
extern u32 net_rx_pkts, net_tx_pkts;
extern volatile int net_abort;                                /* set by dwm_busy_poll() when the user presses Esc / Alt+F4 while a transfer runs */
void dwm_busy_poll(void);                                     /* redraw the desktop from inside a blocking call; Esc cancels it */

#endif
