/* CCORE v1.1 - DWM.c : desktop window manager, drivers & core loop */
#include "DWM.h"

/* ===================== libc-lite ===================== */
void *memset(void *d, int c, u32 n) { void *r = d; __asm__ volatile("rep stosb" : "+D"(d), "+c"(n) : "a"(c) : "memory"); return r; }
void *memcpy(void *d, const void *s, u32 n) { void *r = d; __asm__ volatile("rep movsb" : "+D"(d), "+S"(s), "+c"(n) : : "memory"); return r; }
void *memmove(void *d, const void *s, u32 n) {
    if (d <= s || (u8 *)d >= (u8 *)s + n) return memcpy(d, s, n);
    u8 *dd = (u8 *)d + n; const u8 *ss = (const u8 *)s + n;
    while (n--) *--dd = *--ss;
    return d;
}
u32 strlen(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (u8)*a - (u8)*b; }
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
void str_ncpy(char *d, const char *s, int n) { int i = 0; while (i < n - 1 && s[i]) { d[i] = s[i]; i++; } d[i] = 0; }
static int up(int c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }
int str_eq_nocase(const char *a, const char *b) { while (*a && up(*a) == up(*b)) { a++; b++; } return *a == *b; }
char *fmt_u(char *d, u32 v) { char t[11]; int n = 0; do { t[n++] = '0' + v % 10; v /= 10; } while (v); while (n) *d++ = t[--n]; *d = 0; return d; }
char *fmt_hex(char *d, u32 v, int digits) { for (int i = digits - 1; i >= 0; i--) *d++ = "0123456789ABCDEF"[(v >> (i * 4)) & 15]; *d = 0; return d; }
char *fmt_2d(char *d, u32 v) { *d++ = '0' + (v / 10) % 10; *d++ = '0' + v % 10; *d = 0; return d; }
char *fmt_str(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
void fmt_hms(char *d, u32 s) { d = fmt_2d(d, s / 3600); *d++ = ':'; d = fmt_2d(d, (s / 60) % 60); *d++ = ':'; fmt_2d(d, s % 60); }

/* ===================== 8x8 font (bit0 = left pixel) ===================== */
static const u8 font8x8[95][8] = {
{0,0,0,0,0,0,0,0},{0x18,0x3C,0x3C,0x18,0x18,0,0x18,0},{0x36,0x36,0,0,0,0,0,0},{0x36,0x36,0x7F,0x36,0x7F,0x36,0x36,0},
{0x0C,0x3E,3,0x1E,0x30,0x1F,0x0C,0},{0,0x63,0x33,0x18,0x0C,0x66,0x63,0},{0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0},{6,6,3,0,0,0,0,0},
{0x18,0x0C,6,6,6,0x0C,0x18,0},{6,0x0C,0x18,0x18,0x18,0x0C,6,0},{0,0x66,0x3C,0xFF,0x3C,0x66,0,0},{0,0x0C,0x0C,0x3F,0x0C,0x0C,0,0},
{0,0,0,0,0,0x0C,0x0C,6},{0,0,0,0x3F,0,0,0,0},{0,0,0,0,0,0x0C,0x0C,0},{0x60,0x30,0x18,0x0C,6,3,1,0},
{0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0},{0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0},{0x1E,0x33,0x30,0x1C,6,0x33,0x3F,0},{0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0},
{0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0},{0x3F,3,0x1F,0x30,0x30,0x33,0x1E,0},{0x1C,6,3,0x1F,0x33,0x33,0x1E,0},{0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0},
{0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0},{0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0},{0,0x0C,0x0C,0,0,0x0C,0x0C,0},{0,0x0C,0x0C,0,0,0x0C,0x0C,6},
{0x18,0x0C,6,3,6,0x0C,0x18,0},{0,0,0x3F,0,0,0x3F,0,0},{6,0x0C,0x18,0x30,0x18,0x0C,6,0},{0x1E,0x33,0x30,0x18,0x0C,0,0x0C,0},
{0x3E,0x63,0x7B,0x7B,0x7B,3,0x1E,0},{0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0},{0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0},{0x3C,0x66,3,3,3,0x66,0x3C,0},
{0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0},{0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0},{0x7F,0x46,0x16,0x1E,0x16,6,0x0F,0},{0x3C,0x66,3,3,0x73,0x66,0x7C,0},
{0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0},{0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0},{0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0},
{0x0F,6,6,6,0x46,0x66,0x7F,0},{0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0},{0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0},{0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0},
{0x3F,0x66,0x66,0x3E,6,6,0x0F,0},{0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0},{0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0},{0x1E,0x33,7,0x0E,0x38,0x33,0x1E,0},
{0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0},{0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0},{0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0},
{0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0},{0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0},{0x7F,0x63,0x31,0x18,0x4C,0x66,0x7F,0},{0x1E,6,6,6,6,6,0x1E,0},
{3,6,0x0C,0x18,0x30,0x60,0x40,0},{0x1E,0x18,0x18,0x18,0x18,0x18,0x1E,0},{8,0x1C,0x36,0x63,0,0,0,0},{0,0,0,0,0,0,0,0xFF},
{0x0C,0x0C,0x18,0,0,0,0,0},{0,0,0x1E,0x30,0x3E,0x33,0x6E,0},{7,6,6,0x3E,0x66,0x66,0x3B,0},{0,0,0x1E,0x33,3,0x33,0x1E,0},
{0x38,0x30,0x30,0x3E,0x33,0x33,0x6E,0},{0,0,0x1E,0x33,0x3F,3,0x1E,0},{0x1C,0x36,6,0x0F,6,6,0x0F,0},{0,0,0x6E,0x33,0x33,0x3E,0x30,0x1F},
{7,6,0x36,0x6E,0x66,0x66,0x67,0},{0x0C,0,0x0E,0x0C,0x0C,0x0C,0x1E,0},{0x30,0,0x30,0x30,0x30,0x33,0x33,0x1E},{7,6,0x66,0x36,0x1E,0x36,0x67,0},
{0x0E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0,0,0x33,0x7F,0x7F,0x6B,0x63,0},{0,0,0x1F,0x33,0x33,0x33,0x33,0},{0,0,0x1E,0x33,0x33,0x33,0x1E,0},
{0,0,0x3B,0x66,0x66,0x3E,6,0x0F},{0,0,0x6E,0x33,0x33,0x3E,0x30,0x78},{0,0,0x3B,0x6E,0x66,6,0x0F,0},{0,0,0x3E,3,0x1E,0x30,0x1F,0},
{8,0x0C,0x3E,0x0C,0x0C,0x2C,0x18,0},{0,0,0x33,0x33,0x33,0x33,0x6E,0},{0,0,0x33,0x33,0x33,0x1E,0x0C,0},{0,0,0x63,0x6B,0x7F,0x7F,0x36,0},
{0,0,0x63,0x36,0x1C,0x36,0x63,0},{0,0,0x33,0x33,0x33,0x3E,0x30,0x1F},{0,0,0x3F,0x19,0x0C,0x26,0x3F,0},{0x38,0x0C,0x0C,7,0x0C,0x0C,0x38,0},
{0x18,0x18,0x18,0,0x18,0x18,0x18,0},{7,0x0C,0x0C,0x38,0x0C,0x0C,7,0},{0x6E,0x3B,0,0,0,0,0,0}
};

/* ===================== graphics ===================== */
#define backbuf ((u8 *)0x200000)             /* up to 1024x768 backbuffer, above 1 MB */
#define wallbuf ((u8 *)0x400000)
#define dimbuf ((u8 *)0x600000)                 /* darkened copy of the desktop behind modal dialogs */
int scr_w = 320, scr_h = 200, cur_res, vbe_ok;
const int res_w[RES_COUNT] = { 320, 640, 720, 800, 1024 }, res_h[RES_COUNT] = { 200, 480, 480, 600, 768 };
const char *const res_names[RES_COUNT] = { "320 x 200 VGA", "640 x 480", "720 x 480", "800 x 600", "1024 x 768" };
#define fb vga_fb                              /* video driver: System/Drivers/vga.c */
static int gx0, gy0, cl_x0 = 0, cl_y0 = 0, cl_x1 = 320, cl_y1 = 200;
int press_x = -1, press_y = -1, pressing;
u32 release_tick;
/* a button looks pressed (sunken) while held, and briefly after release */
int btn_hot(int x, int y, int w, int h) {
    if (!pressing && sys_ticks - release_tick >= 8) return 0;
    if (!ui_in(press_x, press_y, x, y, w, h)) return 0;
    return !pressing || ui_in(mouse_x, mouse_y, x, y, w, h);
}

void gfx_set_origin(int x, int y) { gx0 = x; gy0 = y; }
void gfx_set_clip(int x0, int y0, int x1, int y1) {
    cl_x0 = x0 < 0 ? 0 : x0; cl_y0 = y0 < 0 ? 0 : y0;
    cl_x1 = x1 > SCR_W ? SCR_W : x1; cl_y1 = y1 > SCR_H ? SCR_H : y1;
}
void gfx_pixel(int x, int y, u8 c) {
    x += gx0; y += gy0;
    if (x < cl_x0 || x >= cl_x1 || y < cl_y0 || y >= cl_y1) return;
    backbuf[y * SCR_W + x] = c;
}
void gfx_rect(int x, int y, int w, int h, u8 c) {
    x += gx0; y += gy0;
    int x1 = x + w, y1 = y + h;
    if (x < cl_x0) x = cl_x0;
    if (y < cl_y0) y = cl_y0;
    if (x1 > cl_x1) x1 = cl_x1;
    if (y1 > cl_y1) y1 = cl_y1;
    if (x1 <= x || y1 <= y) return;
    for (int j = y; j < y1; j++) memset(&backbuf[j * SCR_W + x], c, x1 - x);
}
void gfx_hline(int x, int y, int w, u8 c) { gfx_rect(x, y, w, 1, c); }
void gfx_vline(int x, int y, int h, u8 c) { gfx_rect(x, y, 1, h, c); }
void gfx_frame(int x, int y, int w, int h, u8 c) {
    gfx_hline(x, y, w, c); gfx_hline(x, y + h - 1, w, c);
    gfx_vline(x, y, h, c); gfx_vline(x + w - 1, y, h, c);
}
void gfx_bevel(int x, int y, int w, int h, int raised) {
    u8 tl = raised ? C_WHITE : C_DGRAY, br = raised ? C_DGRAY : C_WHITE;
    gfx_rect(x, y, w, h, C_LGRAY);
    gfx_hline(x, y, w, tl); gfx_vline(x, y, h, tl);
    gfx_hline(x, y + h - 1, w, br); gfx_vline(x + w - 1, y, h, br);
}
void gfx_sunken(int x, int y, int w, int h, u8 bg) {
    gfx_rect(x, y, w, h, bg);
    gfx_hline(x, y, w, C_DGRAY); gfx_vline(x, y, h, C_DGRAY);
    gfx_hline(x, y + h - 1, w, C_WHITE); gfx_vline(x + w - 1, y, h, C_WHITE);
}
void gfx_char(int x, int y, int ch, u8 c) {
    if (ch < 32 || ch > 126) return;
    const u8 *g = font8x8[ch - 32];
    for (int r = 0; r < 8; r++)
        for (int k = 0; k < 7; k++)
            if (g[r] & (1 << k)) gfx_pixel(x + k, y + r, c);
}
void gfx_text(int x, int y, const char *s, u8 c) { for (; *s; s++, x += 8) gfx_char(x, y, *s, c); }
void gfx_text_n(int x, int y, const char *s, u8 c, int n) { for (; *s && n > 0; s++, x += 8, n--) gfx_char(x, y, *s, c); }
void gfx_text_big(int x, int y, const char *s, u8 c, int sc) {
    for (; *s; s++, x += 8 * sc) {
        if (*s < 32 || *s > 126) continue;
        const u8 *g = font8x8[*s - 32];
        for (int r = 0; r < 8; r++)
            for (int k = 0; k < 7; k++)
                if (g[r] & (1 << k)) gfx_rect(x + k * sc, y + r * sc, sc, sc, c);
    }
}
/* Push-button press effect, selectable in Control Panel > Interface (cfg.btnfx):
 *   Modern (default, unchanged from before)  : sinks in over BTN_LVL frames when pressed, springs back on release.
 *                                               lvl 0 raised | 1 flattening | 2 sunken | 3 sunken+shadow, text pushed in | 4 deepest
 *   Classic                                  : instant two-state look (no animation), same as the very first CCORE releases.
 *   None                                     : buttons never show a pressed state at all.
 * anim_level()/tbtn_level() are shared by gfx_button() (regular buttons) and by the window title-bar
 * close/maximize/minimize controls, so every push button in every app - and every window control - follows the
 * same setting. */
#define BTN_ANIM_MAX 48
#define BTN_LVL 4
static struct { int x, y, w, h, lvl; u32 frame; } banim[BTN_ANIM_MAX];
static u32 frame_no = 1;
static int anim_level(int sx, int sy, int w, int h, int pressed) {
    if (cfg.btnfx == BTNFX_NONE) return 0;
    int hot = pressed || btn_hot(sx, sy, w, h);
    if (cfg.btnfx == BTNFX_CLASSIC) return hot ? 2 : 0;             /* instant, no intermediate frames */
    int target = hot ? BTN_LVL : 0, lvl = target, slot = -1, oldest = 0;
    for (int i = 0; i < BTN_ANIM_MAX; i++) {
        if (banim[i].frame && banim[i].x == sx && banim[i].y == sy && banim[i].w == w && banim[i].h == h) { slot = i; break; }
        if (banim[i].frame < banim[oldest].frame) oldest = i;
    }
    if (slot < 0 && banim[oldest].frame != frame_no) {            /* new button: start at its target state */
        slot = oldest;
        banim[slot].x = sx; banim[slot].y = sy; banim[slot].w = w; banim[slot].h = h; banim[slot].lvl = target; banim[slot].frame = 0;
    }
    if (slot >= 0) {
        if (banim[slot].frame && frame_no - banim[slot].frame > 3) banim[slot].lvl = target;   /* was not on screen */
        if (banim[slot].frame != frame_no) {                       /* advance one step per frame */
            if (banim[slot].lvl < target) banim[slot].lvl++; else if (banim[slot].lvl > target) banim[slot].lvl--;
            banim[slot].frame = frame_no;
        }
        lvl = banim[slot].lvl;
    }
    return lvl;
}
void gfx_button(int x, int y, int w, int h, const char *label, int pressed) {
    int lvl = anim_level(x + gx0, y + gy0, w, h, pressed);
    gfx_frame(x, y, w, h, C_BLACK);
    if (lvl == 0) gfx_bevel(x + 1, y + 1, w - 2, h - 2, 1);
    else if (lvl == 1) {
        gfx_rect(x + 1, y + 1, w - 2, h - 2, C_LGRAY);
        gfx_hline(x + 1, y + h - 2, w - 2, C_DGRAY); gfx_vline(x + w - 2, y + 1, h - 2, C_DGRAY);
    } else {
        gfx_bevel(x + 1, y + 1, w - 2, h - 2, 0);
        if (lvl >= 3 && w > 8 && h > 8) { gfx_hline(x + 2, y + 2, w - 4, C_DGRAY); gfx_vline(x + 2, y + 2, h - 4, C_DGRAY); }
        if (lvl >= 4 && w > 8 && h > 8) { gfx_hline(x + 3, y + 3, w - 6, C_DGRAY); gfx_vline(x + 3, y + 3, h - 6, C_DGRAY); }
    }
    int tw = strlen(label) * 8 - 1, o = (cfg.btnfx == BTNFX_CLASSIC ? lvl >= 2 : lvl >= 3) ? 1 : 0;   /* Modern: exact original timing; Classic: its own 2-state timing */
    gfx_text(x + (w - tw) / 2 + o, y + (h - 8) / 2 + o, label, C_BLACK);
}
void gfx_blit(int x, int y, int w, int h, const u8 *src) {
    for (int j = 0; j < h; j++) {
        int dy = y + j + gy0, dx = x + gx0, sx = 0, n = w;
        if (dy < cl_y0 || dy >= cl_y1) continue;
        if (dx < cl_x0) { sx = cl_x0 - dx; n -= sx; dx = cl_x0; }
        if (dx + n > cl_x1) n = cl_x1 - dx;
        if (n > 0) memcpy(&backbuf[dy * SCR_W + dx], src + j * w + sx, n);
    }
}
void gfx_vscroll(int x, int y, int w, int h, int pos, int total, int visible) {
    gfx_sunken(x, y, w, h, C_LGRAY);
    if (total <= visible || total <= 0) return;
    int th = (h - 2) * visible / total; if (th < 6) th = 6;
    int ty = y + 1 + (h - 2 - th) * pos / (total - visible);
    gfx_bevel(x + 1, ty, w - 2, th, 1);
}
void gfx_flip(void) {
    void *d = fb; const void *s = backbuf; u32 n = SCR_W * SCR_H / 4;
    __asm__ volatile("rep movsl" : "+D"(d), "+S"(s), "+c"(n) : : "memory");
    frame_no++;                                   /* next animation frame */
}

static int gfx_set_res(int r) {
    if (r < 0 || r >= RES_COUNT) return -1;
    if (r == cur_res) return 0;
    if (vga_set_mode(r, res_w[r], res_h[r])) return -1;
    scr_w = res_w[r]; scr_h = res_h[r]; cur_res = r;
    cl_x0 = 0; cl_y0 = 0; cl_x1 = scr_w; cl_y1 = scr_h;
    mouse_x = scr_w / 2; mouse_y = scr_h / 2;
    return 0;
}

/* ===================== settings / themes / wallpaper ===================== */
Settings cfg = { .wall_color = C_CYAN, .wall_pattern = 0, .theme = 0, .trails = 0, .trail_len = 6, .mouse_speed = 4, .res = 0, .btnfx = BTNFX_MODERN,
                .np_fg = C_BLACK, .np_bg = C_WHITE, .np_scale = 1, .np_flags = NPF_WRAP | NPF_STATUS, .vol = 60 };
const char *const theme_names[NUM_THEMES] = { "Default Theme", "Ocean", "Plum", "Forest", "Hot Dog Stand" };
const u8 theme_active[NUM_THEMES] = { C_BLUE, C_CYAN, C_MAGENTA, C_GREEN, C_RED };
const u8 theme_text[NUM_THEMES] = { C_WHITE, C_BLACK, C_WHITE, C_WHITE, C_YELLOW };
const char *const pattern_names[NUM_PATTERNS] = { "Solid", "Checker", "Diagonal", "Dots", "Grid" };
const char *const btnfx_names[NUM_BTNFX] = { "Modern", "Classic", "None" };
char cur_user[16] = "", acct_user[16] = "", acct_pass[16] = "", admin_pass[16] = "admin";
int cur_admin, cur_guest;
int has_user;

void wallpaper_rebuild(void) {
    u8 a = cfg.wall_color, b = (a == C_WHITE) ? C_LGRAY : (a == C_BLACK ? C_DGRAY : (a < 8 ? a + 8 : a - 8));
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++) {
            u8 c = a;
            switch (cfg.wall_pattern) {
            case 1: if ((x + y) & 1) c = b; break;
            case 2: if (((x + y) & 7) < 2) c = b; break;
            case 3: if ((x & 7) < 2 && (y & 7) < 2) c = b; break;
            case 4: if ((x & 15) == 0 || (y & 15) == 0) c = b; break;
            }
            wallbuf[y * SCR_W + x] = c;
        }
}

int fs_ok;
/* ===================== CFS: tiny file system on top of ATA ===================== */
#define FS_MAGIC 0x53464343u   /* "CCFS" */
#define NICONS 8
#define ICON_W 64                                  /* v1.1: icon cell width (was 56: "Notepad" + "TaskMgr" labels touched each other) */
static int icon_x[NICONS], icon_y[NICONS];
static char icon_name[NICONS][9];
static const char *const icon_def_name[NICONS] = { "Calc", "Notepad", "Paint", "Files", "Control", "TaskMgr", "About", "Cmd" };
static int icons_old_layout(void) {                 /* disks saved by v1.0 still hold the cramped 56 px default layout */
    for (int i = 0; i < NICONS; i++) if (icon_x[i] != (i < 4 ? 6 : 62) || icon_y[i] != 6 + (i % 4) * 36) return 0;
    return 1;
}
void icons_arrange(void) {
    for (int i = 0; i < NICONS; i++) {
        icon_x[i] = i < 4 ? 4 : 4 + ICON_W; icon_y[i] = 6 + (i % 4) * 36;
        str_ncpy(icon_name[i], icon_def_name[i], 9);
    }
}
static union { struct { u32 magic, version; char user[16], pass[16]; SettingsDisk cfg; u16 ix[NICONS], iy[NICONS]; char iname[NICONS][9]; u8 icons_set, has_user; char apass[16]; u32 khash; } d; u8 raw[512]; } sb;
DirEntry fs_dir[MAX_FILES];

u32 av_khash;
static int fs_dir_save(void) { return ata_write(FS_DIR_LBA, FS_DIR_SECTS, fs_dir); }
int fs_dir_flush(void) { return fs_ok ? fs_dir_save() : -1; }
static int fs_dir_save_one(int idx) { int sec = idx / 16; return ata_write(FS_DIR_LBA + sec, 1, &fs_dir[sec * 16]); }   /* 16 entries (32 B) per sector */
int fs_rescan(void) { return ata_read(FS_DIR_LBA, FS_DIR_SECTS, fs_dir); }
int fs_dir_flush(void);
static void ucfg_save(void);
void settings_save(void) {
    if (!fs_ok) return;
    memcpy(&sb.d.cfg, &cfg, sizeof sb.d.cfg); str_ncpy(sb.d.user, acct_user, 16); str_ncpy(sb.d.pass, acct_pass, 16);
    sb.d.has_user = has_user; sb.d.icons_set = 1; str_ncpy(sb.d.apass, admin_pass, 16); sb.d.khash = av_khash;
    for (int i = 0; i < NICONS; i++) { sb.d.ix[i] = icon_x[i]; sb.d.iy[i] = icon_y[i]; str_ncpy(sb.d.iname[i], icon_name[i], 9); }
    ata_write(FS_SUPER_LBA, 1, sb.raw);
    ucfg_save();                                                           /* + this user's own settings/desktop file */
}
int fs_find(const char *name) {
    for (int i = 0; i < MAX_FILES; i++) if (fs_dir[i].used && str_eq_nocase(fs_dir[i].name, name)) return i;
    return -1;
}
int fs_create_in(const char *name, int parent) {
    if (!fs_ok) return -3;
    int n = strlen(name);
    if (n == 0 || n > NAME_MAX_LEN) return -4;
    if (fs_find(name) >= 0) return -2;
    for (int i = 0; i < MAX_FILES; i++)
        if (!fs_dir[i].used) {
            memset(&fs_dir[i], 0, sizeof(DirEntry));
            str_ncpy(fs_dir[i].name, name, 20);
            fs_dir[i].lba = FS_DATA_LBA + i * FILE_SECT; fs_dir[i].used = 1;
            de_set_parent(&fs_dir[i], parent);
            return fs_dir_save_one(i) ? -3 : i;
        }
    return -1;
}
int fs_create(const char *name) { return fs_create_in(name, 0); }
int fs_mkdir(const char *name, int parent) {
    int i = fs_create_in(name, parent);
    if (i < 0) return i;
    fs_dir[i].pad[0] |= DE_DIR;
    return fs_dir_save_one(i) ? -3 : i;
}
int fs_is_sys(int idx) { return idx >= 0 && idx < MAX_FILES && fs_dir[idx].used && (fs_dir[idx].pad[0] & DE_SYS); }
int fs_delete(int idx) {
    if (!fs_ok || idx < 0 || idx >= MAX_FILES || !fs_dir[idx].used) return -1;
    if (fs_is_sys(idx) && !cur_admin) return -5;
    if (fs_dir[idx].pad[0] & DE_DIR)                                   /* folders must be empty */
        for (int i = 0; i < MAX_FILES; i++) if (fs_dir[i].used && de_parent(&fs_dir[i]) == idx + 1) return -7;
    fs_dir[idx].used = 0; fs_dir[idx].size = 0; fs_dir[idx].pad[0] = 0;
    return fs_dir_save_one(idx);
}
int fs_read(int idx, void *buf, u32 max) {
    if (!fs_ok || idx < 0 || idx >= MAX_FILES || !fs_dir[idx].used) return -1;
    if ((fs_dir[idx].pad[0] & DE_QUAR) && !av_bypass) return -6;      /* quarantined by the antivirus */
    u32 size = fs_dir[idx].size < max ? fs_dir[idx].size : max, done = 0;
    static u8 sec[512];
    for (u32 s = 0; done < size; s++) {
        if (ata_read(fs_dir[idx].lba + s, 1, sec)) return -1;
        u32 n = size - done > 512 ? 512 : size - done;
        memcpy((u8 *)buf + done, sec, n); done += n;
    }
    return (int)size;
}
static int fs_write_raw(int idx, const void *buf, u32 size) {
    if (!fs_ok || idx < 0 || !fs_dir[idx].used || size > FILE_MAXB) return -1;
    static u8 sec[512];
    for (u32 done = 0, s = 0; done < size; s++) {
        u32 n = size - done > 512 ? 512 : size - done;
        memset(sec, 0, 512); memcpy(sec, (const u8 *)buf + done, n);
        if (ata_write(fs_dir[idx].lba + s, 1, sec)) return -1;
        done += n;
    }
    fs_dir[idx].size = size;
    return fs_dir_save_one(idx);
}
int fs_write(int idx, const void *buf, u32 size) {
    if (fs_is_sys(idx) && !cur_admin) return -5;
    if (idx >= 0 && idx < MAX_FILES && fs_dir[idx].used) {
        if ((fs_dir[idx].pad[0] & DE_QUAR) && !av_bypass) return -6;
        const char *th;                                                /* real-time protection: scan before it hits the disk */
        if (size && !av_bypass && av_rt_on() && av_scan_buf((const u8 *)buf, size, fs_dir[idx].name, &th)) {
            av_log("Blocked write", fs_dir[idx].name, th);
            return -6;
        }
    }
    return fs_write_raw(idx, buf, size);
}
int fs_rename(int idx, const char *nn) {
    if (!fs_ok || idx < 0 || idx >= MAX_FILES || !fs_dir[idx].used) return -1;
    if (fs_is_sys(idx) && !cur_admin) return -5;
    int n = strlen(nn), o = fs_find(nn);
    if (n == 0 || n > NAME_MAX_LEN) return -4;
    if (o >= 0 && o != idx) return -2;
    str_ncpy(fs_dir[idx].name, nn, 20);
    return fs_dir_save_one(idx) ? -3 : 0;
}
int fs_flag(int idx, u8 flag, int on) {
    if (!fs_ok || idx < 0 || idx >= MAX_FILES || !fs_dir[idx].used) return -1;
    if ((flag & DE_SYS) && !cur_admin) return -5;
    if (on) fs_dir[idx].pad[0] |= flag; else fs_dir[idx].pad[0] &= ~flag;
    return fs_dir_save_one(idx) ? -3 : 0;
}
int fs_set_sys(int idx, int on) { return fs_flag(idx, DE_SYS, on); }
int fs_copy(int src, const char *dst) {
    static u8 cbuf[FILE_MAXB];
    if (fs_is_sys(src) && !cur_admin) return -5;
    if (src < 0 || src >= MAX_FILES || !fs_dir[src].used) return -1;
    if (fs_dir[src].pad[0] & DE_DIR) return -8;                        /* folders cannot be copied */
    int n = fs_read(src, cbuf, FILE_MAXB);
    if (n < 0) return n == -6 ? -6 : -1;
    const char *th;
    if (n > 0 && av_rt_on() && av_scan_buf(cbuf, n, fs_dir[src].name, &th)) { av_log("Blocked copy", fs_dir[src].name, th); return -6; }
    int d = fs_create_in(dst, de_parent(&fs_dir[src]));
    if (d < 0) return d;
    if (fs_write_raw(d, cbuf, n)) return -3;
    return d;
}

/* ---- text clipboard + file clipboard (shared by every app) ---- */
char clip_buf[CLIP_MAX]; int clip_len;
void clip_set(const char *t, int n) { if (n > CLIP_MAX - 1) n = CLIP_MAX - 1; if (n < 0) n = 0; memcpy(clip_buf, t, n); clip_buf[n] = 0; clip_len = n; }
static int fclip_l[MAX_FILES], fclip_n, fclip_cut_mode;
void fclip_set(const int *list, int n, int cut) { if (n > MAX_FILES) n = MAX_FILES; for (int i = 0; i < n; i++) fclip_l[i] = list[i]; fclip_n = n; fclip_cut_mode = cut; }
int fclip_count(void) { return fclip_n; }
int fclip_is_cut(void) { return fclip_cut_mode; }
int fclip_has(int idx) { for (int i = 0; i < fclip_n; i++) if (fclip_l[i] == idx) return 1; return 0; }
int fs_is_under(int idx, int folder) {                             /* walk up the parent chain of idx */
    for (int guard = 0; guard < 32 && idx >= 0 && idx < MAX_FILES; guard++) {
        int p = de_parent(&fs_dir[idx]);
        if (p == 0) return 0;
        if (p - 1 == folder) return 1;
        idx = p - 1;
    }
    return 0;
}
int fs_unique_name(const char *base, char *out) {
    if (fs_find(base) < 0) { str_ncpy(out, base, NAME_MAX_LEN + 1); return 0; }
    int bl = strlen(base), dot = bl;
    for (int i = bl - 1; i > 0; i--) if (base[i] == '.') { dot = i; break; }
    for (int k = 2; k < 1000; k++) {
        char suf[8], *p = fmt_u(fmt_str(suf, "_"), k); int sl = (int)(p - suf), el = bl - dot;
        int stem = dot; if (stem + sl + el > NAME_MAX_LEN) stem = NAME_MAX_LEN - sl - el;
        if (stem < 1) return -4;
        memcpy(out, base, stem); memcpy(out + stem, suf, sl); memcpy(out + stem + sl, base + dot, el); out[stem + sl + el] = 0;
        if (fs_find(out) < 0) return 0;
    }
    return -4;
}
int fs_move(int idx, int newparent) {
    if (!fs_ok || idx < 0 || idx >= MAX_FILES || !fs_dir[idx].used) return -1;
    if (fs_is_sys(idx) && !cur_admin) return -5;
    if (newparent && (newparent - 1 == idx || fs_is_under(newparent - 1, idx))) return -9;   /* a folder cannot go into itself */
    de_set_parent(&fs_dir[idx], newparent);
    if (newparent != cur_home) fs_dir[idx].pad[0] &= ~DE_DESK;
    return fs_dir_save_one(idx) ? -3 : 0;
}
static int copy_tree(int src, int dstparent, int depth, int desk) {      /* returns new index or <0 */
    static u8 cbuf2[FILE_MAXB];
    if (depth > 8) return -9;
    if (fs_is_sys(src) && !cur_admin) return -5;
    char nm[NAME_MAX_LEN + 1];
    int r = fs_unique_name(fs_dir[src].name, nm);
    if (r) return r;
    if (fs_dir[src].pad[0] & DE_DIR) {
        int d = fs_mkdir(nm, dstparent);
        if (d < 0) return d;
        if (desk) fs_flag(d, DE_DESK, 1);
        for (int i = 0; i < MAX_FILES; i++)
            if (fs_dir[i].used && i != d && de_parent(&fs_dir[i]) == src + 1) { int e = copy_tree(i, d + 1, depth + 1, 0); if (e < 0 && e != -5 && e != -6) return e; }
        return d;
    }
    int n = fs_read(src, cbuf2, FILE_MAXB);
    if (n < 0) return n == -6 ? -6 : -1;
    const char *th;
    if (n > 0 && av_rt_on() && av_scan_buf(cbuf2, n, fs_dir[src].name, &th)) { av_log("Blocked copy", fs_dir[src].name, th); return -6; }
    int d = fs_create_in(nm, dstparent);
    if (d < 0) return d;
    if (fs_write_raw(d, cbuf2, n)) return -3;
    if (desk) fs_flag(d, DE_DESK, 1);
    return d;
}
int fs_paste(int parent, int desk, int *count) {
    int done = 0, err = 0;
    for (int i = 0; i < fclip_n; i++) {
        int idx = fclip_l[i];
        if (idx < 0 || idx >= MAX_FILES || !fs_dir[idx].used) continue;
        int r;
        if (fclip_cut_mode) {
            if (de_parent(&fs_dir[idx]) == parent) { done++; continue; }
            r = fs_move(idx, parent);
            if (r == 0 && desk) fs_flag(idx, DE_DESK, 1);
        } else {
            if ((fs_dir[idx].pad[0] & DE_DIR) && parent && (parent - 1 == idx || fs_is_under(parent - 1, idx))) r = -9;
            else r = copy_tree(idx, parent, 0, desk);
        }
        if (r >= 0) done++; else if (!err) err = r;
    }
    if (fclip_cut_mode && done) fclip_n = 0;                       /* a cut can only be pasted once */
    if (count) *count = done;
    return done ? 0 : err;
}
static const char readme_txt[] =
    "Welcome to CCORE 1.1!\n\nThis file lives on the ATA disk image.\n"
    "Edit it in Notepad and press Save - it persists across reboots.\n";
static void put_file(const char *name, const char *txt, int sys) {
    int i = fs_create(name);
    if (i < 0) return;
    fs_write_raw(i, txt, strlen(txt));
    if (sys) { fs_dir[i].pad[0] |= DE_SYS; fs_dir_save(); }
}
int fs_format(const char *admin_pw, const char *user, const char *pass) {
    if (!ata_ok) return -1;
    str_ncpy(admin_pass, admin_pw && admin_pw[0] ? admin_pw : "admin", 16);
    memset(sb.raw, 0, 512); memset(fs_dir, 0, sizeof fs_dir);
    sb.d.magic = FS_MAGIC; sb.d.version = 3;
    str_ncpy(acct_user, user, 16); str_ncpy(acct_pass, pass, 16); has_user = acct_user[0] != 0;
    cfg.av = 0; av_khash = av_hash_kernel();                           /* antivirus: real-time ON, record kernel baseline */
    fs_ok = 1; settings_save();
    if (fs_dir_save()) { fs_ok = 0; return -1; }
    put_file("README.TXT", readme_txt, 0);
    put_file("CONFIG.SYS", "DEVICE=KEYBOARD.DRV\nDEVICE=MOUSE.DRV\nDEVICE=ATA.DRV\nDEVICE=VGA.DRV\nDEVICE=RTC.DRV\nDEVICE=PCI.DRV\nDEVICE=SPEAKER.DRV\nFILES=256\n", 1);
    put_file("AUTOEXEC.BAT", "@ECHO OFF\nREM CCORE startup file\nECHO Type HELP for a list of commands.\n", 1);
    put_file("DWM.SYS", "[DWM]\nSystem file of the desktop window manager.\nOnly an administrator may change it.\n", 1);
    return 0;
}
static void fs_mount(void) {
    fs_ok = 0;
    if (!ata_ok) return;
    if (ata_read(FS_SUPER_LBA, 1, sb.raw)) return;
    if (sb.d.magic != FS_MAGIC) { fs_format("admin", "", ""); return; }      /* first boot: format, no account yet */
    fs_ok = 1;
    memcpy(&cfg, &sb.d.cfg, sizeof sb.d.cfg); cfg.av &= AV_RT_OFF; av_khash = sb.d.khash;
    if (cfg.theme >= NUM_THEMES) cfg.theme = 0;
    if (cfg.wall_pattern >= NUM_PATTERNS) cfg.wall_pattern = 0;
    if (cfg.wall_color > 15) cfg.wall_color = C_CYAN;
    if (cfg.trail_len < 1 || cfg.trail_len > 15) cfg.trail_len = 6;
    if (cfg.mouse_speed < 1 || cfg.mouse_speed > 8) cfg.mouse_speed = 4;
    str_ncpy(acct_user, sb.d.user, 16); str_ncpy(acct_pass, sb.d.pass, 16); str_ncpy(admin_pass, sb.d.apass, 16);
    if (!admin_pass[0]) strcpy(admin_pass, "admin");
    has_user = sb.d.has_user && acct_user[0];
    if (sb.d.icons_set)
        for (int i = 0; i < NICONS; i++) {
            if (sb.d.ix[i] <= 1024 - 56 && sb.d.iy[i] <= 768 - 45) { icon_x[i] = sb.d.ix[i]; icon_y[i] = sb.d.iy[i]; }
            sb.d.iname[i][8] = 0;
            if (sb.d.iname[i][0]) str_ncpy(icon_name[i], sb.d.iname[i], 9);
        }
    if (icons_old_layout()) icons_arrange();
    fs_rescan();
}
void settings_apply(void) { wallpaper_rebuild(); }
int fs_media_present(void) {                                       /* install-media payload (made by Setup/Makefile) on the disk? */
    static u8 msec[512];
    if (!ata_ok) return 0;
    if (ata_read(MEDIA_BOOT_LBA, 1, msec) || msec[510] != 0x55 || msec[511] != 0xAA) return 0;
    if (ata_read(MEDIA_SETUP_LBA, 1, msec)) return 0;
    for (int i = 0; i < 512; i++) if (msec[i]) return 1;
    return 0;
}

/* ===================== Users: \USERS\ADMIN, \USERS\<account>, \USERS\GUEST + \DRIVERS ===================== */
/* Every user owns a folder holding <NAME>.CFG (that user's own settings: colors, theme, pattern, mouse, button effect, Notepad style,
 * desktop icon positions and names). Files/folders created on the desktop belong to the folder of the user who made them. */
int cur_home, cur_cfg;                           /* folder index+1 of the logged-in user, index+1 of its .CFG file (0 = none) */
typedef struct { u32 magic; u16 ver; u8 wall_color, wall_pattern, theme, trails, trail_len, mouse_speed, btnfx, np_fg, np_bg, np_scale, np_flags, pad;
                 u16 ix[NICONS], iy[NICONS]; char iname[NICONS][9]; } UserCfg;
#define UCFG_MAGIC 0x47464355u                   /* "UCFG" */
static int has_ext_n(const char *n, const char *e) { int a = strlen(n), b = strlen(e); return a > b && str_eq_nocase(n + a - b, e); }
static void upper_name(char *d, const char *s, int max) { int i = 0; for (; s[i] && i < max - 1; i++) d[i] = (s[i] >= 'a' && s[i] <= 'z') ? s[i] - 32 : s[i]; d[i] = 0; }
static int mk_sys_dir(const char *name, int parent) {          /* find or create a protected folder; -1 if the name is taken by something else */
    int i = fs_find(name);
    if (i >= 0) return ((fs_dir[i].pad[0] & DE_DIR) && de_parent(&fs_dir[i]) == parent) ? i : -1;
    i = fs_mkdir(name, parent);
    if (i < 0) return -1;
    fs_dir[i].pad[0] |= DE_SYS; fs_dir_save_one(i);
    return i;
}
static void ucfg_defaults(void) {
    cfg.wall_color = C_CYAN; cfg.wall_pattern = 0; cfg.theme = 0; cfg.trails = 0; cfg.trail_len = 6; cfg.mouse_speed = 4; cfg.btnfx = BTNFX_MODERN;
    cfg.np_fg = C_BLACK; cfg.np_bg = C_WHITE; cfg.np_scale = 1; cfg.np_flags = NPF_WRAP | NPF_STATUS; cfg.vol = 60; cfg.vmute = 0;
    icons_arrange();
}
static void ucfg_apply(const UserCfg *u) {
    cfg.wall_color = u->wall_color > 15 ? C_CYAN : u->wall_color;
    cfg.wall_pattern = u->wall_pattern >= NUM_PATTERNS ? 0 : u->wall_pattern;
    cfg.theme = u->theme >= NUM_THEMES ? 0 : u->theme;
    cfg.trails = u->trails ? 1 : 0;
    cfg.trail_len = (u->trail_len < 1 || u->trail_len > 15) ? 6 : u->trail_len;
    cfg.mouse_speed = (u->mouse_speed < 1 || u->mouse_speed > 8) ? 4 : u->mouse_speed;
    cfg.btnfx = u->btnfx > 2 ? 0 : u->btnfx;
    cfg.np_fg = u->np_fg > 15 ? C_BLACK : u->np_fg; cfg.np_bg = u->np_bg > 15 ? C_WHITE : u->np_bg;
    cfg.np_scale = (u->np_scale < 1 || u->np_scale > 2) ? 1 : u->np_scale; cfg.np_flags = u->np_flags;
    { int v = u->pad & 127; cfg.vol = (v >= 1 && v <= 101) ? v - 1 : 60; cfg.vmute = (u->pad >> 7) & 1; }
    for (int i = 0; i < NICONS; i++) {
        if (u->ix[i] <= 1024 - 56 && u->iy[i] <= 768 - 45) { icon_x[i] = u->ix[i]; icon_y[i] = u->iy[i]; }
        char nm[9]; str_ncpy(nm, u->iname[i], 9); nm[8] = 0;
        if (nm[0]) str_ncpy(icon_name[i], nm, 9);
    }
    if (icons_old_layout()) icons_arrange();
}
static void ucfg_save(void) {
    if (!cur_cfg || !fs_ok) return;
    UserCfg u; memset(&u, 0, sizeof u);
    u.magic = UCFG_MAGIC; u.ver = 1;
    u.wall_color = cfg.wall_color; u.wall_pattern = cfg.wall_pattern; u.theme = cfg.theme; u.trails = cfg.trails; u.trail_len = cfg.trail_len;
    u.mouse_speed = cfg.mouse_speed; u.btnfx = cfg.btnfx; u.np_fg = cfg.np_fg; u.np_bg = cfg.np_bg; u.np_scale = cfg.np_scale; u.np_flags = cfg.np_flags; u.pad = (cfg.vol + 1) | (cfg.vmute << 7);
    for (int i = 0; i < NICONS; i++) { u.ix[i] = icon_x[i]; u.iy[i] = icon_y[i]; str_ncpy(u.iname[i], icon_name[i], 9); }
    fs_write_raw(cur_cfg - 1, &u, sizeof u);
}
static int users_have_cfg(void) {
    for (int i = 0; i < MAX_FILES; i++)
        if (fs_dir[i].used && !(fs_dir[i].pad[0] & DE_DIR) && de_parent(&fs_dir[i]) && has_ext_n(fs_dir[i].name, ".CFG")) return 1;
    return 0;
}
void users_enter(void) {                                        /* called right after a successful login */
    cur_home = cur_cfg = 0;
    if (!fs_ok) return;
    drv_boot();                                                  /* \DRIVERS + driver states (System/drvman.c) */
    int root = mk_sys_dir("USERS", 0);
    if (root < 0) return;
    char fn[20];
    mk_sys_dir("ADMIN", root + 1); mk_sys_dir("GUEST", root + 1);
    if (has_user) { upper_name(fn, acct_user, 20); mk_sys_dir(fn, root + 1); }
    upper_name(fn, cur_guest ? "guest" : cur_admin ? "admin" : cur_user, 20);
    int h = mk_sys_dir(fn, root + 1);
    if (h < 0) return;
    cur_home = h + 1;
    for (int i = 0; i < MAX_FILES; i++)                         /* desktop items made before \USERS existed go to the first user */
        if (fs_dir[i].used && (fs_dir[i].pad[0] & DE_DESK) && de_parent(&fs_dir[i]) == 0) { de_set_parent(&fs_dir[i], cur_home); fs_dir_save_one(i); }
    char cn[24]; fmt_str(fmt_str(cn, fn), ".CFG");
    UserCfg u; int ci = fs_find(cn);
    if (ci >= 0 && fs_dir[ci].size == sizeof u && fs_read(ci, &u, sizeof u) == (int)sizeof u && u.magic == UCFG_MAGIC) {
        cur_cfg = ci + 1; ucfg_apply(&u);
    } else {
        int first = !users_have_cfg();                           /* the very first account keeps what Setup chose; later accounts start fresh */
        if (ci < 0) ci = fs_create_in(cn, cur_home);
        if (ci < 0) return;
        fs_dir[ci].pad[0] |= DE_SYS; fs_dir_save_one(ci);
        cur_cfg = ci + 1;
        if (!first) ucfg_defaults();
        ucfg_save();
    }
    wallpaper_rebuild();
}

/* ===================== input: keyboard (IRQ1) & PS/2 mouse (IRQ12) ===================== */
volatile u32 sys_ticks;
u32 ram_kb;
char cpu_name[49];
int cpu_ok;

/* ===================== time, RTC, reboot, shutdown ===================== */
u32 uptime_secs(void) { return sys_ticks / 100; }
/* Recovery trigger: while the boot screens run, F4/F8 presses are counted (kbd queue is polled in sleep_ticks) */
int rec_hits, rec_watch;
static void rec_poll(void) { int k; while ((k = kbd_get()) >= 0) if (k == KEY_F4 || k == KEY_F8) rec_hits++; }
void sleep_ticks(u32 n) {
    u32 t = sys_ticks;
    while (sys_ticks - t < n) { __asm__ volatile("hlt"); if (rec_watch) rec_poll(); }
}
u32 read_cr0(void) { u32 v; __asm__ volatile("mov %%cr0,%0" : "=r"(v)); return v; }
void sys_reboot(void) {
    __asm__ volatile("cli");
    for (int i = 0; i < 100000 && (inb(0x64) & 2); i++) {}
    outb(0x64, 0xFE);
    struct { u16 l; u32 b; } __attribute__((packed)) nul = { 0, 0 };
    __asm__ volatile("lidt %0; int3" : : "m"(nul));     /* triple fault fallback */
    for (;;) __asm__ volatile("hlt");
}
void sys_shutdown(void) {
    __asm__ volatile("cli");
    if (cur_res) gfx_set_res(0);
    gfx_set_origin(0, 0); gfx_set_clip(0, 0, SCR_W, SCR_H);
    gfx_rect(0, 0, SCR_W, SCR_H, C_BLACK);
    gfx_text(40, 92, "It's now safe to turn off", C_LRED);
    gfx_text(88, 102, "your computer.", C_LRED);
    gfx_flip();
    outw(0x604, 0x2000); outw(0xB004, 0x2000); outw(0x4004, 0x3400);   /* QEMU/Bochs/VBox ACPI off */
    for (;;) __asm__ volatile("hlt");
}

/* ===================== BSOD ===================== */
static const char *const exc_names[20] = { "DIVIDE BY ZERO", "DEBUG", "NMI", "BREAKPOINT", "OVERFLOW", "BOUND RANGE",
    "INVALID OPCODE", "DEVICE NOT AVAILABLE", "DOUBLE FAULT", "COPROCESSOR OVERRUN", "INVALID TSS", "SEGMENT NOT PRESENT",
    "STACK FAULT", "GENERAL PROTECTION FAULT", "PAGE FAULT", "RESERVED", "X87 FPU ERROR", "ALIGNMENT CHECK", "MACHINE CHECK", "SIMD FP ERROR" };
static void bsod_line(int row, const char *l, const char *a, u32 av, const char *l2, u32 bv, int two) {
    char b[48], *p = b;
    p = fmt_str(p, l); p = fmt_hex(p, av, 8);
    if (two) { p = fmt_str(p, "  "); p = fmt_str(p, l2); fmt_hex(p, bv, 8); }
    (void)a;
    gfx_text(8, 52 + row * 10, b, C_WHITE);
}
static const char *bsod_detail = "";
static void bsod_core(const Regs *r, const char *name, u32 cr2) {
    __asm__ volatile("cli");
    /* Fix: this used to force the screen back to 320x200 (gfx_set_res(0)) before drawing, which could leave the
     * BSOD garbled or only partly visible at 640x480/720x480/800x600/1024x768, since switching VBE modes while
     * an exception is already in progress is exactly the kind of thing that can go wrong. The BSOD is drawn for
     * a 320x200 canvas, so instead of touching the video mode at all we now just center that canvas, at whatever
     * resolution is already active (on a plain 320x200 screen ox=oy=0 and nothing changes). */
    int ox = scr_w > 320 ? (scr_w - 320) / 2 : 0, oy = scr_h > 200 ? (scr_h - 200) / 2 : 0;
    gfx_set_origin(0, 0); gfx_set_clip(0, 0, SCR_W, SCR_H);
    gfx_rect(0, 0, SCR_W, SCR_H, C_BLUE);                                  /* fill the WHOLE real screen, any resolution */
    gfx_set_origin(ox, oy);                                                /* then draw the 320x200 BSOD content centered */
    gfx_rect(120, 8, 80, 10, C_LGRAY);
    gfx_text(132, 9, "CCORE 1.1", C_BLUE);
    gfx_text(8, 26, "A fatal exception has occurred.", C_WHITE);
    char b[48], *p;
    if (r->int_no >= 0xFE) { p = fmt_str(b, "Stop: "); fmt_str(p, name); }
    else { p = fmt_str(b, "Exception "); p = fmt_hex(p, r->int_no, 2); p = fmt_str(p, ": "); fmt_str(p, name); }
    gfx_text(8, 36, b, C_YELLOW);
    gfx_text(8, 44, bsod_detail, C_LGRAY);
    bsod_line(0, "EAX=", NULL, r->eax, "EBX=", r->ebx, 1);
    bsod_line(1, "ECX=", NULL, r->ecx, "EDX=", r->edx, 1);
    bsod_line(2, "ESI=", NULL, r->esi, "EDI=", r->edi, 1);
    bsod_line(3, "EBP=", NULL, r->ebp, "ESP=", r->esp_d, 1);
    bsod_line(4, "EIP=", NULL, r->eip, "CS =", r->cs, 1);
    bsod_line(5, "EFLAGS=", NULL, r->eflags, "ERR=", r->err_code, 1);
    if (r->int_no == 14) bsod_line(6, "CR2=", NULL, cr2, NULL, 0, 0);
    gfx_text(8, 130, "The system has been halted to prevent", C_WHITE);
    gfx_text(8, 140, "damage. Unsaved data may be lost.", C_WHITE);
    gfx_text(8, 164, "Press any key to restart your computer", C_WHITE);
    gfx_flip();
    while (inb(0x64) & 1) inb(0x60);
    for (;;) { u8 st = inb(0x64); if ((st & 1) && !(st & 0x20)) { if (!(inb(0x60) & 0x80)) break; } else if (st & 1) inb(0x60); }
    sys_reboot();
}
void bsod_stop(const char *name, const char *detail) {
    Regs r; memset(&r, 0, sizeof r);
    __asm__ volatile("movl %%eax,%0; movl %%ebx,%1; movl %%ecx,%2; movl %%edx,%3"
                     : "=m"(r.eax), "=m"(r.ebx), "=m"(r.ecx), "=m"(r.edx));
    __asm__ volatile("movl %%esi,%0; movl %%edi,%1; movl %%ebp,%2; movl %%esp,%3"
                     : "=m"(r.esi), "=m"(r.edi), "=m"(r.ebp), "=m"(r.esp_d));
    __asm__ volatile("movl %%cs,%0; pushfl; popl %1" : "=r"(r.cs), "=r"(r.eflags));
    r.eip = (u32)__builtin_return_address(0); r.int_no = 0xFE; r.err_code = 0;
    bsod_detail = detail;
    bsod_core(&r, name, 0);
}
void bsod_manual(void) { bsod_stop("MANUALLY_INITIATED_CRASH", "Crash requested by the user."); }
void isr_dispatch(Regs *r) {
    if (r->int_no < 32) {
        u32 cr2; __asm__ volatile("mov %%cr2,%0" : "=r"(cr2));
        bsod_core(r, r->int_no < 20 ? exc_names[r->int_no] : "RESERVED", cr2);
        return;
    }
    switch (r->int_no - 32) {
    case 0: sys_ticks++; break;
    case 1: irq_keyboard(); break;
    case 12: irq_mouse(); break;
    }
    if (r->int_no >= 40) outb(0xA0, 0x20);
    outb(0x20, 0x20);
}

/* ===================== window manager ===================== */
Window wins[MAX_WINDOWS];
int zorder[MAX_WINDOWS], zcount;
static int next_pid = 1;
static int cap_win = -1, drag_win = -1, drag_dx, drag_dy;

Window *win_create(const char *title, int app, int x, int y, int cw, int ch, u32 mem_kb) {
    for (int i = 0; i < MAX_WINDOWS; i++)
        if (!wins[i].used) {
            Window *w = &wins[i];
            memset(w, 0, sizeof *w);
            w->used = 1; w->pid = next_pid++; w->app = app; w->cw = cw; w->ch = ch;
            int ow = cw + 2 * BORDER, oh = ch + CLI_Y + BORDER;
            if (x + ow > SCR_W) x = SCR_W - ow;
            if (y + oh > DESK_H) y = DESK_H - oh;
            w->x = x < 0 ? 0 : x; w->y = y < 0 ? 0 : y;
            w->bg = C_LGRAY; w->mem_kb = mem_kb; w->start_tick = sys_ticks;
            str_ncpy(w->title, title, 32);
            zorder[zcount++] = i;
            return w;
        }
    return NULL;
}
Window *win_find(int app) { for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used && wins[i].app == app) return &wins[i]; return NULL; }
Window *win_by_pid(int pid) { for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used && wins[i].pid == pid) return &wins[i]; return NULL; }
Window *win_top(void) {
    for (int z = zcount - 1; z >= 0; z--) if (!wins[zorder[z]].minimized) return &wins[zorder[z]];
    return NULL;
}
static void z_remove(int idx) {
    int j = 0;
    for (int z = 0; z < zcount; z++) if (zorder[z] != idx) zorder[j++] = zorder[z];
    zcount = j;
}
void win_focus(Window *w) {
    int idx = w - wins;
    w->minimized = 0;
    z_remove(idx); zorder[zcount++] = idx;
}
void win_close(Window *w) {
    int idx = w - wins;
    if (!w->used) return;
    if (w->onclose) w->onclose(w);
    z_remove(idx);
    if (cap_win == idx) cap_win = -1;
    if (drag_win == idx) drag_win = -1;
    w->used = 0;
}
static void win_toggle_max(Window *w) {
    if (!w->maximized) {
        w->rx = w->x; w->ry = w->y; w->rcw = w->cw; w->rch = w->ch;
        w->x = 0; w->y = 0; w->cw = SCR_W - 2 * BORDER; w->ch = DESK_H - CLI_Y - BORDER; w->maximized = 1;
    } else {
        w->x = w->rx; w->y = w->ry; w->cw = w->rcw; w->ch = w->rch; w->maximized = 0;
    }
}
int dwm_set_resolution(int r) {
    if (gfx_set_res(r)) return -1;
    cfg.res = r;
    wallpaper_rebuild();
    for (int i = 0; i < NICONS; i++) {
        if (icon_x[i] > SCR_W - ICON_W) icon_x[i] = SCR_W - ICON_W;
        if (icon_y[i] > DESK_H - 30) icon_y[i] = DESK_H - 30;
    }
    for (int i = 0; i < MAX_WINDOWS; i++) {
        Window *w = &wins[i];
        if (!w->used) continue;
        if (w->maximized) { w->x = 0; w->y = 0; w->cw = SCR_W - 2 * BORDER; w->ch = DESK_H - CLI_Y - BORDER; }
        int ow = w->cw + 2 * BORDER, oh = w->ch + CLI_Y + BORDER;
        if (w->x + ow > SCR_W) w->x = SCR_W - ow;
        if (w->y + oh > DESK_H) w->y = DESK_H - oh;
        if (w->x < 0) w->x = 0;
        if (w->y < 0) w->y = 0;
    }
    return 0;
}
static void win_draw(Window *w, int focused) {
    int ow = w->cw + 2 * BORDER, oh = w->ch + CLI_Y + BORDER, x = w->x, y = w->y;
    gfx_set_origin(0, 0); gfx_set_clip(0, 0, SCR_W, DESK_H);
    gfx_frame(x, y, ow, oh, C_BLACK);
    gfx_bevel(x + 1, y + 1, ow - 2, oh - 2, 1);
    int tx = x + BORDER, ty = y + BORDER;
    u8 tb = focused ? theme_active[cfg.theme] : C_WHITE, tc = focused ? theme_text[cfg.theme] : C_BLACK;
    gfx_rect(tx, ty, w->cw, TITLE_H, tb);
    gfx_hline(tx, ty + TITLE_H, w->cw, C_BLACK);
    int maxc = (w->cw - 3 * TITLE_H) / 8, tl = strlen(w->title); if (tl > maxc) tl = maxc;
    gfx_text_n(tx + (w->cw - tl * 8) / 2, ty + 1, w->title, tc, tl);
    /* close/maximize/minimize now animate the same way as every other button (anim_level, cfg.btnfx-aware);
     * an icon offset of 1px is added while sunken so the icon "moves with" the button like a label does. */
    int clvl = anim_level(tx, ty, TITLE_H, TITLE_H, 0), co = clvl >= 2 ? 1 : 0;
    gfx_bevel(tx, ty, TITLE_H, TITLE_H, clvl < 2);                              /* control (close) box */
    gfx_rect(tx + 2 + co, ty + 4 + co, TITLE_H - 4, 2, C_DGRAY); gfx_hline(tx + 2 + co, ty + 3 + co, TITLE_H - 4, C_BLACK);
    int mx = tx + w->cw - TITLE_H, nx = mx - TITLE_H;
    int mlvl = anim_level(mx, ty, TITLE_H, TITLE_H, 0), mo = mlvl >= 2 ? 1 : 0;
    gfx_bevel(mx, ty, TITLE_H, TITLE_H, mlvl < 2);
    for (int i = 0; i < 3; i++) gfx_hline(mx + 4 - i + mo, ty + 3 + i + mo, 1 + 2 * i, C_BLACK);          /* ^ maximize */
    if (w->maximized) for (int i = 0; i < 2; i++) gfx_hline(mx + 4 - i + mo, ty + 6 + i + mo, 1 + 2 * i, C_BLACK);
    int nlvl = anim_level(nx, ty, TITLE_H, TITLE_H, 0), nf = nlvl >= 2 ? 1 : 0;
    gfx_bevel(nx, ty, TITLE_H, TITLE_H, nlvl < 2);
    for (int i = 0; i < 3; i++) gfx_hline(nx + 2 + i + nf, ty + 3 + i + nf, 5 - 2 * i, C_BLACK);          /* v minimize */
    int cx = x + CLI_X, cy = y + CLI_Y;
    int x1 = cx + w->cw, y1 = cy + w->ch; if (y1 > DESK_H) y1 = DESK_H;
    gfx_set_clip(cx, cy, x1, y1);
    gfx_rect(cx, cy, w->cw, w->ch, w->bg);
    gfx_set_origin(cx, cy);
    if (w->draw) w->draw(w);
    gfx_set_origin(0, 0); gfx_set_clip(0, 0, SCR_W, SCR_H);
}
static int win_at(int px, int py) {
    for (int z = zcount - 1; z >= 0; z--) {
        Window *w = &wins[zorder[z]];
        if (!w->minimized && ui_in(px, py, w->x, w->y, w->cw + 2 * BORDER, w->ch + CLI_Y + BORDER)) return zorder[z];
    }
    return -1;
}

/* generic message box */
static char msgtext[40];
static void msg_draw(Window *w) { gfx_text(8, 8, msgtext, C_BLACK); gfx_button((w->cw - 40) / 2, 26, 40, 14, "OK", 0); }
static void msg_mouse(Window *w, int t, int x, int y, int b) { (void)b; if (t == MOUSE_DOWN && ui_in(x, y, (w->cw - 40) / 2, 26, 40, 14)) win_close(w); }
static void msg_key(Window *w, int k) { if (k == KEY_ENTER || k == KEY_ESC) win_close(w); }
void dwm_message(const char *text) {
    str_ncpy(msgtext, text, 40);
    int cw = strlen(msgtext) * 8 + 16;
    if (cw < 100) cw = 100;
    if (cw > 300) cw = 300;
    Window *w = win_find(APP_MSG);
    if (w) w->cw = cw;
    if (!w) {
        w = win_create("CCORE", APP_MSG, (SCR_W - cw - 2 * BORDER) / 2, 60, cw, 46, app_mem_kb(sizeof msgtext));
        if (!w) return;
        w->draw = msg_draw; w->mouse = msg_mouse; w->key = msg_key;
    }
    win_focus(w);
}

/* ===================== desktop: icons, menus, taskbar, cursor ===================== */
typedef struct { const char *label; int act; } MenuItem;
enum { ACT_NONE, ACT_CALC, ACT_NOTEPAD, ACT_PAINT, ACT_FILES, ACT_SETTINGS, ACT_TASKMAN, ACT_ABOUT, ACT_LOGOFF, ACT_RESTART, ACT_SHUTDOWN, ACT_ICON_OPEN, ACT_ICON_RENAME, ACT_ARRANGE, ACT_CMD, ACT_CMDADMIN,
       ACT_AV, ACT_NEW_SUB, ACT_NEW_FOLDER, ACT_NEW_TXT, ACT_NEW_C, ACT_NEW_CMD, ACT_DF_OPEN, ACT_DF_EDIT, ACT_DF_RENAME, ACT_DF_DELETE,
       ACT_SUB_PROG, ACT_SUB_GAMES, ACT_SUB_SYS, ACT_MINES, ACT_REVERSI,
       ACT_CLOCK, ACT_HEXVIEW, ACT_DISKTOOL, ACT_DRVMAN, ACT_VOLUME, ACT_BROWSER, ACT_NETTOOL, ACT_SYSMON, ACT_TP0 = 100 };   /* ACT_TP0 + n = n-th third-party app */
/* Start menu (bottom -> top): Shut Down, Restart, Log Off, ----, Control Panel, Programs >, Games >, System >
 * The prompt entry inside Programs depends on who is logged in: admin -> "Admin Prompt", user -> "Command Prompt", guest -> none. */
static MenuItem start_dyn[8];
static int start_n;
static MenuItem sub_prog[20], sub_games[16], sub_sys[16];
static int sub_prog_n, sub_games_n, sub_sys_n;
static void add_tp(MenuItem *arr, int *n, int cat) {            /* third-party apps (Apps/Third-party) join the matching submenu */
    for (const TpApp *t = __tp_start; t < __tp_end && *n < 14; t++)
        if (t->cat == cat) { arr[*n].label = t->name; arr[*n].act = ACT_TP0 + (int)(t - __tp_start); (*n)++; }
}
static void build_start(void) {
    static const MenuItem main_items[8] = { {"System", ACT_SUB_SYS}, {"Games", ACT_SUB_GAMES}, {"Programs", ACT_SUB_PROG}, {"Control Panel", ACT_SETTINGS},
        {"-", 0}, {"Log Off", ACT_LOGOFF}, {"Restart", ACT_RESTART}, {"Shut Down", ACT_SHUTDOWN} };
    for (int i = 0; i < 8; i++) start_dyn[i] = main_items[i];
    start_n = 8;
    int n = 0;
    sub_prog[n].label = "Calculator"; sub_prog[n++].act = ACT_CALC;
    sub_prog[n].label = "Notepad"; sub_prog[n++].act = ACT_NOTEPAD;
    sub_prog[n].label = "Paint"; sub_prog[n++].act = ACT_PAINT;
    sub_prog[n].label = "File Manager"; sub_prog[n++].act = ACT_FILES;
    sub_prog[n].label = "Clock"; sub_prog[n++].act = ACT_CLOCK;
    sub_prog[n].label = "Hex Viewer"; sub_prog[n++].act = ACT_HEXVIEW;
    sub_prog[n].label = "Disk Tools"; sub_prog[n++].act = ACT_DISKTOOL;
    if (!cur_guest) { sub_prog[n].label = cur_admin ? "Admin Prompt" : "Command Prompt"; sub_prog[n++].act = cur_admin ? ACT_CMDADMIN : ACT_CMD; }
    sub_prog[n].label = "Web Browser"; sub_prog[n++].act = ACT_BROWSER;
    add_tp(sub_prog, &n, TP_PROGRAMS); sub_prog_n = n;
    n = 0;
    sub_games[n].label = "Minesweeper"; sub_games[n++].act = ACT_MINES;
    sub_games[n].label = "Reversi"; sub_games[n++].act = ACT_REVERSI;
    add_tp(sub_games, &n, TP_GAMES); sub_games_n = n;
    n = 0;
    sub_sys[n].label = "Task Manager"; sub_sys[n++].act = ACT_TASKMAN;
    sub_sys[n].label = "Device Manager"; sub_sys[n++].act = ACT_DRVMAN;
    sub_sys[n].label = "Antivirus"; sub_sys[n++].act = ACT_AV;
    sub_sys[n].label = "System Monitor"; sub_sys[n++].act = ACT_SYSMON;
    sub_sys[n].label = "Network Tools"; sub_sys[n++].act = ACT_NETTOOL;
    sub_sys[n].label = "Volume Control"; sub_sys[n++].act = ACT_VOLUME;
    sub_sys[n].label = "About CCORE"; sub_sys[n++].act = ACT_ABOUT;
    add_tp(sub_sys, &n, TP_SYSTEM); sub_sys_n = n;
}
static const MenuItem desk_items[] = { {"New", ACT_NEW_SUB}, {"Control Panel", ACT_SETTINGS}, {"Task Manager", ACT_TASKMAN}, {"About CCORE", ACT_ABOUT}, {"Arrange Icons", ACT_ARRANGE} };
static const MenuItem new_items[] = { {"Folder", ACT_NEW_FOLDER}, {"Text File .txt", ACT_NEW_TXT}, {"C Code .c", ACT_NEW_C}, {"Cmd Script .cmd", ACT_NEW_CMD} };
#define NEW_N 4
#define SUB_W 128
static const MenuItem icon_items[] = { {"Open", ACT_ICON_OPEN}, {"Rename", ACT_ICON_RENAME} };
static const MenuItem dfile_items[] = { {"Open", ACT_DF_OPEN}, {"Rename", ACT_DF_RENAME}, {"Delete", ACT_DF_DELETE} };
static const MenuItem dcmd_items[] = { {"Run", ACT_DF_OPEN}, {"Edit", ACT_DF_EDIT}, {"Rename", ACT_DF_RENAME}, {"Delete", ACT_DF_DELETE} };
#define START_W 54
#define TB_BH 12
static const MenuItem *menu_items; static int menu_n, menu_x, menu_y, menu_w = 128;
static int logoff, sel_icon = -1, last_click_id = -1; static u32 last_click_tick;
static int sub_row = -1, sub_x, sub_y;                                /* open submenu: row of the main menu it belongs to */
static int sel_dfile = -1, ctx_dfile = -1, rename_dfile = -1, rf_len; static char rf_buf[NAME_MAX_LEN + 2];
static const int icon_acts[NICONS] = { ACT_CALC, ACT_NOTEPAD, ACT_PAINT, ACT_FILES, ACT_SETTINGS, ACT_TASKMAN, ACT_ABOUT, ACT_CMD };
static int ctx_icon, rename_icon = -1, icon_drag = -1, icon_dx, icon_dy, icon_sx, icon_sy, icon_moved;

static void menu_open(const MenuItem *it, int n, int x, int y, int bottom) {
    menu_items = it; menu_n = n; menu_w = 128; sub_row = -1;
    int h = n * 10 + 4;
    menu_x = x; menu_y = bottom ? y - h : y;
    if (menu_x + menu_w > SCR_W) menu_x = SCR_W - menu_w;
    if (menu_y + h > DESK_H) menu_y = DESK_H - h;
}
static int menu_hit(int px, int py) {
    if (!menu_items || !ui_in(px, py, menu_x, menu_y, menu_w, menu_n * 10 + 4)) return -1;
    int i = (py - menu_y - 2) / 10;
    return (i >= 0 && i < menu_n && menu_items[i].act) ? i : -1;
}
static int is_sub(int act) { return act == ACT_NEW_SUB || act == ACT_SUB_PROG || act == ACT_SUB_GAMES || act == ACT_SUB_SYS; }
static const MenuItem *sub_list(int act, int *n) {
    switch (act) {
    case ACT_NEW_SUB: *n = NEW_N; return new_items;
    case ACT_SUB_PROG: *n = sub_prog_n; return sub_prog;
    case ACT_SUB_GAMES: *n = sub_games_n; return sub_games;
    case ACT_SUB_SYS: *n = sub_sys_n; return sub_sys;
    }
    *n = 0; return NULL;
}
static int sub_geom(int *n, const MenuItem **it) {                   /* position of the open submenu; 0 if there is none */
    if (!menu_items || sub_row < 0 || sub_row >= menu_n) return 0;
    *it = sub_list(menu_items[sub_row].act, n);
    if (!*it || *n <= 0) return 0;
    int h = *n * 10 + 4;
    sub_x = menu_x + menu_w - 2; sub_y = menu_y + 2 + sub_row * 10 - 2;
    if (sub_x + SUB_W > SCR_W) sub_x = menu_x - SUB_W + 2;
    if (sub_y + h > DESK_H) sub_y = DESK_H - h;
    if (sub_y < 0) sub_y = 0;
    return 1;
}
static int sub_hit(int px, int py) {
    int n; const MenuItem *it;
    if (!sub_geom(&n, &it) || !ui_in(px, py, sub_x, sub_y, SUB_W, n * 10 + 4)) return -1;
    int i = (py - sub_y - 2) / 10;
    return (i >= 0 && i < n) ? i : -1;
}
static void sub_update(void) {                                        /* opens while hovering a ">" row, closes when the mouse leaves both */
    if (!menu_items) { sub_row = -1; return; }
    int hi = menu_hit(mouse_x, mouse_y);
    if (hi >= 0 && is_sub(menu_items[hi].act)) sub_row = hi;
    else if (hi >= 0) sub_row = -1;
    else if (sub_row >= 0) { int n; const MenuItem *it; if (!sub_geom(&n, &it) || !ui_in(mouse_x, mouse_y, sub_x, sub_y, SUB_W, n * 10 + 4)) sub_row = -1; }
}

/* ---- desktop files / folders (DirEntry with DE_DESK) ---- */
#define DESK_COL_X (4 + 2 * ICON_W + 4)
static int dfile_list[MAX_FILES], dfile_n;
static void dfiles_gather(void) {
    dfile_n = 0;
    for (int i = 0; i < MAX_FILES; i++) if (fs_dir[i].used && (fs_dir[i].pad[0] & DE_DESK) && de_parent(&fs_dir[i]) == cur_home) dfile_list[dfile_n++] = i;
}
static int dfile_rows(void) { int r = (DESK_H - 6) / 36; return r < 1 ? 1 : r; }
static int dfile_cols(void) { int c = (SCR_W - DESK_COL_X) / ICON_W; return c < 1 ? 1 : c; }
static void dfile_pos(int k, int *x, int *y) { int r = dfile_rows(); *x = DESK_COL_X + (k / r) * ICON_W; *y = 6 + (k % r) * 36; }
static int dfile_visible(int k) { return k < dfile_rows() * dfile_cols(); }
static int has_ext(const char *n, const char *e) { int a = strlen(n), b = strlen(e); return a > b && str_eq_nocase(n + a - b, e); }
static int dfile_is_script(int idx) { return has_ext(fs_dir[idx].name, ".CMD") || has_ext(fs_dir[idx].name, ".BAT"); }
static void desk_new(const char *base, const char *ext, int folder) {
    if (!fs_ok) { dwm_message("No disk detected"); return; }
    char nm[NAME_MAX_LEN + 1];
    for (int k = 0; k < 200; k++) {
        char *p = fmt_str(nm, base);
        if (k) p = fmt_u(p, k + 1);
        fmt_str(p, ext);
        if (fs_find(nm) < 0) break;
    }
    int r = folder ? fs_mkdir(nm, cur_home) : fs_create_in(nm, cur_home);
    if (r == -1) { dwm_message("Directory full"); return; }
    if (r == -2) { dwm_message("Name already exists"); return; }
    if (r < 0) { dwm_message("Disk error"); return; }
    if (!folder && has_ext(nm, ".C")) { static const char t[] = "#include <stdio.h>\n\nint main(void)\n{\n    return 0;\n}\n"; fs_write(r, t, sizeof t - 1); }
    if (!folder && has_ext(nm, ".CMD")) { static const char t[] = "@ECHO OFF\nREM New command script\nECHO Hello from CCORE\n"; fs_write(r, t, sizeof t - 1); }
    fs_flag(r, DE_DESK, 1); sel_dfile = r; sel_icon = -1;
}
static void dfile_open(int idx, int edit) {
    if (idx < 0 || idx >= MAX_FILES || !fs_dir[idx].used) return;
    if (fs_dir[idx].pad[0] & DE_DIR) { filemgr_launch_dir(idx); return; }
    if (fs_dir[idx].pad[0] & DE_QUAR) { dwm_message("Quarantined by antivirus"); return; }
    if (!edit && dfile_is_script(idx)) { cmd_run_file(fs_dir[idx].name); return; }
    notepad_open_file(fs_dir[idx].name);
}
static void dfile_delete(int idx) {
    if (idx < 0 || idx >= MAX_FILES || !fs_dir[idx].used) return;
    int r = fs_delete(idx);
    if (r == -5) { int sv; if (!dwm_sudo_enter("Delete a protected item", &sv)) return; r = fs_delete(idx); dwm_sudo_leave(sv); }
    if (r == -7) dwm_message("Folder is not empty");
    else if (r) dwm_message("Disk error");
    else if (sel_dfile == idx) sel_dfile = -1;
}
static void dfile_rename_commit(void) {
    if (rename_dfile < 0) return;
    int idx = rename_dfile; rename_dfile = -1;
    if (idx >= MAX_FILES || !fs_dir[idx].used || !rf_len || str_eq_nocase(rf_buf, fs_dir[idx].name)) return;
    int r = fs_rename(idx, rf_buf);
    if (r == -5) { int sv; if (!dwm_sudo_enter("Rename a protected item", &sv)) return; r = fs_rename(idx, rf_buf); dwm_sudo_leave(sv); }
    if (r == -2) dwm_message("Name already exists");
    else if (r) dwm_message("Cannot rename");
}
static void dfile_rename_key(int k) {
    if (k == KEY_ENTER) dfile_rename_commit();
    else if (k == KEY_ESC) rename_dfile = -1;
    else if (k == KEY_BS) { if (rf_len) rf_buf[--rf_len] = 0; }
    else if (k > 32 && k < 127 && rf_len < NAME_MAX_LEN) { rf_buf[rf_len++] = (k >= 'a' && k <= 'z') ? k - 32 : k; rf_buf[rf_len] = 0; }
}

static void launch(int act) {
    switch (act) {
    case ACT_CALC: calc_launch(); break; case ACT_NOTEPAD: notepad_launch(); break; case ACT_PAINT: paint_launch(); break;
    case ACT_FILES: filemgr_launch(); break; case ACT_SETTINGS: settings_launch(); break; case ACT_TASKMAN: taskman_launch(); break;
    case ACT_ABOUT: cver_launch(); break; case ACT_LOGOFF: logoff = 1; break; case ACT_RESTART: sys_reboot(); break;
    case ACT_SHUTDOWN: sys_shutdown(); break;
    case ACT_ICON_OPEN: launch(icon_acts[ctx_icon]); break;
    case ACT_ICON_RENAME: rename_icon = ctx_icon; break;
    case ACT_ARRANGE: icons_arrange(); settings_save(); break;
    case ACT_CMD: cmd_launch(0); break;
    case ACT_CMDADMIN: cmd_launch(1); break;
    case ACT_AV: av_launch(); break;
    case ACT_CLOCK: clock_launch(); break;
    case ACT_HEXVIEW: hexview_launch(); break;
    case ACT_DISKTOOL: disktool_launch(); break;
    case ACT_DRVMAN: drvman_launch(); break;
    case ACT_VOLUME: volume_launch(); break;
    case ACT_BROWSER: browser_launch(); break;
    case ACT_NETTOOL: nettool_launch(); break;
    case ACT_SYSMON: sysmon_launch(); break;
    case ACT_MINES: minesweeper_launch(); break;
    case ACT_REVERSI: reversi_launch(); break;
    case ACT_NEW_FOLDER: desk_new("NEWDIR", "", 1); break;
    case ACT_NEW_TXT: desk_new("NEWTXT", ".TXT", 0); break;
    case ACT_NEW_C: desk_new("NEWCODE", ".C", 0); break;
    case ACT_NEW_CMD: desk_new("NEWCMD", ".CMD", 0); break;
    case ACT_DF_OPEN: dfile_open(ctx_dfile, 0); break;
    case ACT_DF_EDIT: dfile_open(ctx_dfile, 1); break;
    case ACT_DF_RENAME:
        if (ctx_dfile >= 0 && fs_dir[ctx_dfile].used) { rename_dfile = ctx_dfile; str_ncpy(rf_buf, fs_dir[ctx_dfile].name, NAME_MAX_LEN + 2); rf_len = strlen(rf_buf); }
        break;
    case ACT_DF_DELETE: dfile_delete(ctx_dfile); break;
    default:
        if (act >= ACT_TP0 && act < ACT_TP0 + 64 && __tp_start + (act - ACT_TP0) < __tp_end) __tp_start[act - ACT_TP0].launch();
        break;
    }
}
static void draw_icon_art(int act, int x, int y) {
    switch (act) {
    case ACT_CALC: gfx_rect(x + 2, y, 12, 16, C_LGRAY); gfx_frame(x + 2, y, 12, 16, C_BLACK); gfx_rect(x + 4, y + 2, 8, 3, C_LGREEN);
        for (int j = 0; j < 3; j++) { for (int i = 0; i < 3; i++) gfx_rect(x + 4 + i * 3, y + 7 + j * 3, 2, 2, C_BLACK); }
        break;
    case ACT_NOTEPAD: gfx_rect(x + 2, y + 1, 12, 15, C_WHITE); gfx_frame(x + 2, y + 1, 12, 15, C_BLACK); gfx_rect(x + 2, y, 12, 3, C_RED);
        for (int j = 0; j < 4; j++) { gfx_hline(x + 4, y + 6 + j * 2, 8, C_BLUE); }
        break;
    case ACT_PAINT: gfx_rect(x + 1, y + 2, 14, 12, C_WHITE); gfx_frame(x + 1, y + 2, 14, 12, C_BLACK); gfx_rect(x + 3, y + 4, 4, 4, C_RED);
        gfx_rect(x + 8, y + 5, 4, 4, C_BLUE); gfx_rect(x + 5, y + 9, 5, 3, C_GREEN); break;
    case ACT_FILES: gfx_rect(x + 1, y + 3, 6, 3, C_YELLOW); gfx_rect(x + 1, y + 5, 14, 10, C_YELLOW); gfx_frame(x + 1, y + 5, 14, 10, C_BLACK); break;
    case ACT_SETTINGS: gfx_rect(x + 1, y + 2, 14, 12, C_LGRAY); gfx_frame(x + 1, y + 2, 14, 12, C_BLACK);
        gfx_hline(x + 3, y + 5, 10, C_BLACK); gfx_rect(x + 5, y + 4, 2, 3, C_RED); gfx_hline(x + 3, y + 9, 10, C_BLACK); gfx_rect(x + 9, y + 8, 2, 3, C_BLUE); break;
    case ACT_TASKMAN: gfx_rect(x + 1, y + 2, 14, 12, C_WHITE); gfx_frame(x + 1, y + 2, 14, 12, C_BLACK);
        gfx_rect(x + 3, y + 9, 2, 3, C_GREEN); gfx_rect(x + 7, y + 6, 2, 6, C_GREEN); gfx_rect(x + 11, y + 4, 2, 8, C_GREEN); break;
    case ACT_CMD: gfx_rect(x + 1, y + 2, 14, 12, C_BLACK); gfx_frame(x + 1, y + 2, 14, 12, C_LGRAY); gfx_text(x + 3, y + 4, ">", C_LGRAY); gfx_hline(x + 8, y + 10, 4, C_LGRAY); break;
    default: gfx_rect(x + 1, y + 1, 14, 14, C_BLUE); gfx_frame(x + 1, y + 1, 14, 14, C_BLACK); gfx_text(x + 4, y + 4, "C", C_WHITE); break;
    }
}
static void draw_dfile_art(int idx, int x, int y) {
    const DirEntry *d = &fs_dir[idx];
    if (d->pad[0] & DE_DIR) draw_icon_art(ACT_FILES, x, y);
    else if (dfile_is_script(idx)) draw_icon_art(ACT_CMD, x, y);
    else if (has_ext(d->name, ".C")) {
        gfx_rect(x + 2, y + 1, 12, 15, C_WHITE); gfx_frame(x + 2, y + 1, 12, 15, C_BLACK);
        gfx_rect(x + 2, y, 12, 3, C_BLUE); gfx_text(x + 4, y + 6, "C", C_BLUE);
    } else draw_icon_art(ACT_NOTEPAD, x, y);
    if (d->pad[0] & DE_QUAR) { gfx_rect(x + 9, y + 8, 7, 8, C_RED); gfx_text(x + 9, y + 8, "!", C_WHITE); }
}
static void draw_dfiles(void) {
    for (int k = 0; k < dfile_n; k++) {
        if (!dfile_visible(k)) break;
        int idx = dfile_list[k], x, y; dfile_pos(k, &x, &y);
        char lab[NAME_MAX_LEN + 1]; str_ncpy(lab, fs_dir[idx].name, NAME_MAX_LEN + 1);
        for (int q = (int)strlen(lab) - 1; q > 0; q--) if (lab[q] == '.') { lab[q] = 0; break; }          /* label without extension */
        lab[7] = 0;
        int tw = strlen(lab) * 8, lx = x + (ICON_W - tw) / 2, ly = y + 18;
        draw_dfile_art(idx, x + (ICON_W - 16) / 2, y);
        if (rename_dfile == idx) {
            int bw = rf_len * 8 + 10, bx = x + (ICON_W - bw) / 2; if (bx < 0) bx = 0;
            gfx_rect(bx, ly - 1, bw, 10, C_WHITE); gfx_frame(bx, ly - 1, bw, 10, C_BLACK);
            gfx_text(bx + 2, ly, rf_buf, C_BLACK);
            if ((sys_ticks / 50) & 1) gfx_vline(bx + 2 + rf_len * 8, ly, 8, C_BLACK);
            continue;
        }
        if (idx == sel_dfile) gfx_rect(lx - 1, ly, tw + 1, 9, C_BLUE);
        else gfx_text(lx + 1, ly + 1, lab, C_BLACK);
        gfx_text(lx, ly, lab, C_WHITE);
    }
}
static void draw_icons(void) {
    for (int i = 0; i < NICONS; i++) {
        if (icon_acts[i] == ACT_CMD && cur_guest) continue;                      /* guest: no prompt */
        int tw = strlen(icon_name[i]) * 8, lx = icon_x[i] + (ICON_W - tw) / 2, ly = icon_y[i] + 18;
        draw_icon_art(icon_acts[i], icon_x[i] + (ICON_W - 16) / 2, icon_y[i]);
        if (rename_icon == i) {
            int bw = tw + 10, bx = icon_x[i] + (ICON_W - bw) / 2;
            gfx_rect(bx, ly - 1, bw, 10, C_WHITE); gfx_frame(bx, ly - 1, bw, 10, C_BLACK);
            gfx_text(bx + 2, ly, icon_name[i], C_BLACK);
            if ((sys_ticks / 50) & 1) gfx_vline(bx + 2 + tw, ly, 8, C_BLACK);
            continue;
        }
        if (i == sel_icon) gfx_rect(lx - 1, ly, tw + 1, 9, C_BLUE);
        else gfx_text(lx + 1, ly + 1, icon_name[i], C_BLACK);
        gfx_text(lx, ly, icon_name[i], C_WHITE);
    }
}
static void rename_end(void) {
    dfile_rename_commit();
    if (rename_icon < 0) return;
    if (!icon_name[rename_icon][0]) str_ncpy(icon_name[rename_icon], icon_def_name[rename_icon], 9);
    rename_icon = -1; settings_save();
}
static void rename_key(int k) {
    char *n = icon_name[rename_icon]; int l = strlen(n);
    if (k == KEY_ENTER || k == KEY_ESC) rename_end();
    else if (k == KEY_BS) { if (l) n[l - 1] = 0; }
    else if (k > 32 && k < 127 && l < 7) { n[l] = k; n[l + 1] = 0; }
}
static int tb_layout(int *idx, int *xs, int *ws) {
    int n = 0;
    for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used) idx[n++] = i;
    if (!n) return 0;
    int bw = (SCR_W - START_W - 100) / n; if (bw > 64) bw = 64;
    for (int k = 0; k < n; k++) { xs[k] = START_W + 6 + k * bw; ws[k] = bw - 2; }
    return n;
}
static char clock_str[9];
static u32 clock_sec = 0xFFFFFFFF;
static void draw_taskbar(void) {
    gfx_rect(0, DESK_H, SCR_W, TASKBAR_H, C_LGRAY);
    gfx_hline(0, DESK_H, SCR_W, C_BLACK);
    gfx_button(2, DESK_H + 2, START_W, TB_BH, "Start", menu_items == start_dyn);
    int idx[MAX_WINDOWS], xs[MAX_WINDOWS], ws[MAX_WINDOWS], n = tb_layout(idx, xs, ws);
    Window *top = win_top();
    for (int k = 0; k < n; k++) {
        Window *w = &wins[idx[k]];
        gfx_button(xs[k], DESK_H + 2, ws[k], TB_BH, "", w == top);
        gfx_text_n(xs[k] + 3, DESK_H + 4, w->title, C_BLACK, (ws[k] - 4) / 8);
    }
    if (clock_sec != sys_ticks / 100) {
        clock_sec = sys_ticks / 100;
        int h, m, s; rtc_read(&h, &m, &s);
        char *p = fmt_2d(clock_str, h); *p++ = ':'; p = fmt_2d(p, m); *p++ = ':'; fmt_2d(p, s);
    }
    gfx_sunken(SCR_W - 70, DESK_H + 2, 68, TB_BH, C_LGRAY);
    gfx_text(SCR_W - 67, DESK_H + 4, clock_str, C_BLACK);
    {   /* volume tray icon (click: Volume Control) */
        int ix = SCR_W - 86, iy = DESK_H + 3;
        gfx_sunken(ix - 2, DESK_H + 2, 16, TB_BH, C_LGRAY);
        gfx_rect(ix, iy + 4, 3, 4, C_BLACK); gfx_rect(ix + 3, iy + 2, 2, 8, C_BLACK); gfx_rect(ix + 5, iy, 1, 11, C_BLACK);
        if (cfg.vmute || !cfg.vol) { gfx_hline(ix + 7, iy + 2, 5, C_RED); for (int k = 0; k < 6; k++) { gfx_pixel(ix + 7 + k, iy + 2 + k, C_RED); gfx_pixel(ix + 12 - k, iy + 2 + k, C_RED); } }
        else { gfx_vline(ix + 8, iy + 3, 5, C_BLUE); if (cfg.vol > 33) gfx_vline(ix + 10, iy + 2, 7, C_BLUE); if (cfg.vol > 66) gfx_vline(ix + 12, iy, 11, C_BLUE); }
    }
}
static void draw_menu(void) {
    if (!menu_items) return;
    gfx_rect(menu_x, menu_y, menu_w, menu_n * 10 + 4, C_BLACK);
    gfx_bevel(menu_x + 1, menu_y + 1, menu_w - 2, menu_n * 10 + 2, 1);
    int hi = menu_hit(mouse_x, mouse_y);
    for (int i = 0; i < menu_n; i++) {
        int y = menu_y + 2 + i * 10;
        if (!menu_items[i].act) { gfx_hline(menu_x + 3, y + 5, menu_w - 6, C_DGRAY); continue; }
        if (i == hi) gfx_rect(menu_x + 2, y, menu_w - 4, 10, C_BLUE);
        gfx_text(menu_x + 6, y + 1, menu_items[i].label, i == hi ? C_WHITE : C_BLACK);
        if (is_sub(menu_items[i].act)) gfx_text(menu_x + menu_w - 12, y + 1, ">", i == hi ? C_WHITE : C_BLACK);
    }
    int sn; const MenuItem *sit;
    if (sub_geom(&sn, &sit)) {
        int h = sn * 10 + 4, shi = sub_hit(mouse_x, mouse_y);
        gfx_rect(sub_x, sub_y, SUB_W, h, C_BLACK);
        gfx_bevel(sub_x + 1, sub_y + 1, SUB_W - 2, h - 2, 1);
        for (int i = 0; i < sn; i++) {
            int y = sub_y + 2 + i * 10;
            if (i == shi) gfx_rect(sub_x + 2, y, SUB_W - 4, 10, C_BLUE);
            gfx_text(sub_x + 6, y + 1, sit[i].label, i == shi ? C_WHITE : C_BLACK);
        }
    }
}
static const char *const cur_spr[14] = { "X         ", "XX        ", "X.X       ", "X..X      ", "X...X     ", "X....X    ", "X.....X   ",
    "X......X  ", "X...XXXXX ", "X.X.X     ", "XX X.X    ", "X  X.X    ", "    X.X   ", "    XX    " };
static void draw_cursor_at(int x, int y, int mono) {
    for (int j = 0; j < 14; j++)
        for (int i = 0; i < 10; i++) {
            char c = cur_spr[j][i];
            if (c == 'X') gfx_pixel(x + i, y + j, mono ? mono : C_BLACK);
            else if (c == '.') gfx_pixel(x + i, y + j, mono ? mono : C_WHITE);
        }
}
static struct { int x, y; } trail[16];
static int trail_head;
void draw_mouse(void) {
    gfx_set_origin(0, 0); gfx_set_clip(0, 0, SCR_W, SCR_H);
    trail[trail_head].x = mouse_x; trail[trail_head].y = mouse_y; trail_head = (trail_head + 1) & 15;
    if (cfg.trails) {
        int len = cfg.trail_len;
        for (int age = len; age >= 1; age--) {
            int i = (trail_head - 1 - age) & 15;
            draw_cursor_at(trail[i].x, trail[i].y, 0);                              /* same look, no darkening */
        }
    }
    draw_cursor_at(mouse_x, mouse_y, 0);
}
static void render_scene(void) {
    gfx_set_origin(0, 0); gfx_set_clip(0, 0, SCR_W, SCR_H);
    memcpy(backbuf, wallbuf, SCR_W * SCR_H);
    gfx_set_clip(0, 0, SCR_W, DESK_H);
    dfiles_gather();
    draw_icons();
    draw_dfiles();
    Window *top = win_top();
    for (int z = 0; z < zcount; z++) { Window *w = &wins[zorder[z]]; if (!w->minimized) win_draw(w, w == top); }
    gfx_set_origin(0, 0); gfx_set_clip(0, 0, SCR_W, SCR_H);
    draw_taskbar();
    sub_update();
    draw_menu();
}
static void render_frame(void) { render_scene(); draw_mouse(); gfx_flip(); }
void dwm_busy_poll(void) {                                   /* called from long network waits: keeps the screen alive, Esc / Alt+F4 cancel */
    static u32 last; int k; MouseEvt e;
    if (sys_ticks - last < 4) return;
    last = sys_ticks;
    while (mouse_next(&e)) {}
    while ((k = kbd_get()) >= 0) if (k == KEY_ESC || k == KEY_ALT_F4) net_abort = 1;
    render_frame();
}

/* ---------- administrator password prompt (replaces the plain "admin only" warnings) ----------
 * A small window centered on a darkened desktop; its title bar can be dragged. A wrong password locks administrator
 * elevation for the rest of this login session. */
static int elev_locked;
static const u8 dark_map[16] = { 0, 0, 0, 1, 0, 0, 0, 8, 0, 1, 2, 3, 4, 5, 6, 7 };
static void dim_backdrop(void) {
    render_scene();
    for (int y = 0; y < SCR_H; y++) {
        u8 *r = &backbuf[y * SCR_W];
        for (int x = 0; x < SCR_W; x++) r[x] = ((x ^ y) & 1) ? C_BLACK : dark_map[r[x] & 15];
    }
    memcpy(dimbuf, backbuf, SCR_W * SCR_H);
}
int dwm_elevate(const char *what) {
    if (cur_admin) return 1;
    if (elev_locked) { dwm_message("Admin access is locked (this session)"); return 0; }
    const int dw = 232, dh = 90;
    int dx = (SCR_W - dw) / 2, dy = (SCR_H - dh) / 2, drag = 0, gx = 0, gy = 0, pl = 0, ok = 0, done = 0;
    u32 fin = 0; char pw[16] = "", msg[28] = "";
    menu_items = NULL; sub_row = -1;
    dim_backdrop();
    while (kbd_get() >= 0) {}
    while (!done) {
        MouseEvt e; int k, submit = 0;
        while (mouse_next(&e)) {
            if (fin) continue;
            if (e.type == MOUSE_DOWN && e.btn == BTN_L) {
                if (ui_in(e.x, e.y, dx + 3, dy + 3, dw - 6, TITLE_H)) { drag = 1; gx = e.x - dx; gy = e.y - dy; }
                else if (ui_in(e.x, e.y, dx + 30, dy + 66, 70, 16)) submit = 1;
                else if (ui_in(e.x, e.y, dx + 130, dy + 66, 70, 16)) done = 1;
            } else if (e.type == MOUSE_UP) drag = 0;
            else if (e.type == MOUSE_MOVE && drag) {
                dx = e.x - gx; dy = e.y - gy;
                if (dx < 30 - dw) dx = 30 - dw;
                if (dx > SCR_W - 30) dx = SCR_W - 30;
                if (dy < 0) dy = 0;
                if (dy > SCR_H - 14) dy = SCR_H - 14;
            }
        }
        while ((k = kbd_get()) >= 0) {
            if (fin) continue;
            if (k == KEY_ESC) done = 1;
            else if (k == KEY_ENTER) submit = 1;
            else if (k == KEY_BS) { if (pl) pw[--pl] = 0; }
            else if (k == KEY_CTRL('v')) { for (int i = 0; i < clip_len && pl < 15 && clip_buf[i] >= 32 && clip_buf[i] < 127; i++) { pw[pl++] = clip_buf[i]; pw[pl] = 0; } }
            else if (k >= 32 && k < 127 && pl < 15) { pw[pl++] = k; pw[pl] = 0; }
        }
        if (submit && !fin) {
            if (strcmp(pw, admin_pass) == 0) { ok = 1; done = 1; }
            else { elev_locked = 1; strcpy(msg, "Wrong password - locked."); fin = sys_ticks + 110; }
        }
        if (fin && sys_ticks >= fin) done = 1;
        memcpy(backbuf, dimbuf, SCR_W * SCR_H); gfx_reset();
        gfx_frame(dx, dy, dw, dh, C_BLACK); gfx_bevel(dx + 1, dy + 1, dw - 2, dh - 2, 1);
        gfx_rect(dx + 3, dy + 3, dw - 6, TITLE_H, theme_active[cfg.theme]);
        gfx_text(dx + 3 + (dw - 6 - 15 * 8) / 2, dy + 4, "Administrator", theme_text[cfg.theme]);
        gfx_text_n(dx + 10, dy + 18, what, C_BLACK, 26);
        gfx_text(dx + 10, dy + 28, "Enter the admin password:", C_BLACK);
        gfx_sunken(dx + 10, dy + 40, dw - 20, 12, C_WHITE);
        for (int i = 0; i < pl; i++) gfx_text(dx + 13 + i * 8, dy + 42, "*", C_BLACK);
        if (!fin && ((sys_ticks / 50) & 1)) gfx_vline(dx + 13 + pl * 8, dy + 42, 8, C_BLACK);
        gfx_text(dx + 10, dy + 54, msg, C_RED);
        gfx_button(dx + 30, dy + 66, 70, 16, "OK", 0); gfx_button(dx + 130, dy + 66, 70, 16, "Cancel", 0);
        draw_mouse(); gfx_flip();
        sleep_ticks(2);
    }
    return ok;
}
int dwm_sudo_enter(const char *what, int *saved) { *saved = cur_admin; if (cur_admin) return 1; if (!dwm_elevate(what)) return 0; cur_admin = 1; return 1; }
void dwm_sudo_leave(int saved) { cur_admin = saved; }

/* ---------- Ctrl+Alt+Del: security screen, covers everything with the desktop color ---------- */
static int dark_bg(int c) { return c == C_BLACK || c == C_BLUE || c == C_GREEN || c == C_RED || c == C_MAGENTA || c == C_BROWN || c == C_DGRAY; }
static void cad_menu(void) {
    const char *lab[6]; int act[6], n = 0, down = -1, pick = -1, done = 0;
    lab[n] = "Task Manager"; act[n++] = ACT_TASKMAN;
    if (!cur_guest) { lab[n] = cur_admin ? "Admin Prompt" : "Command Prompt"; act[n++] = cur_admin ? ACT_CMDADMIN : ACT_CMD; }
    lab[n] = "Log Off"; act[n++] = ACT_LOGOFF;
    lab[n] = "Shut Down"; act[n++] = ACT_SHUTDOWN;
    lab[n] = "Restart"; act[n++] = ACT_RESTART;
    lab[n] = "Cancel"; act[n++] = 0;
    const int bw = 144, bh = 16, gap = 5;
    int total = 34 + n * (bh + gap), top = (SCR_H - total) / 2, bx = (SCR_W - bw) / 2;
    if (top < 2) top = 2;
    u8 fg = dark_bg(cfg.wall_color) ? C_WHITE : C_BLACK;
    menu_items = NULL; sub_row = -1;
    while (kbd_get() >= 0) {}
    while (!done) {
        MouseEvt e; int k;
        while (mouse_next(&e)) {
            int hit = -1;
            for (int i = 0; i < n; i++) if (ui_in(e.x, e.y, bx, top + 34 + i * (bh + gap), bw, bh)) hit = i;
            if (e.type == MOUSE_DOWN && e.btn == BTN_L) down = hit;
            else if (e.type == MOUSE_UP && e.btn == BTN_L) { if (down >= 0 && down == hit) { pick = hit; done = 1; } down = -1; }
        }
        while ((k = kbd_get()) >= 0) {
            if (k == KEY_ESC) done = 1;
            else if (k == KEY_CAD) done = 1;
            else if (k >= 'A' && k <= 'Z') k += 32;
            for (int i = 0; i < n && !done; i++) if (k == (lab[i][0] | 32) && i != n - 1 && lab[i][0] != 'C') { pick = i; done = 1; }
        }
        gfx_reset(); gfx_rect(0, 0, SCR_W, SCR_H, cfg.wall_color);
        const char *t = "CCORE Security";
        gfx_text_big((SCR_W - 14 * 16) / 2, top, t, fg, 2);
        { char b[32], *p = fmt_str(b, "Logged on: "); fmt_str(p, cur_user); gfx_text_n((SCR_W - (int)strlen(b) * 8) / 2, top + 20, b, fg, 28); }
        for (int i = 0; i < n; i++) gfx_button(bx, top + 34 + i * (bh + gap), bw, bh, lab[i], 0);
        draw_mouse(); gfx_flip();
        sleep_ticks(2);
    }
    if (pick >= 0 && act[pick]) {
        if (act[pick] == ACT_CMD || act[pick] == ACT_CMDADMIN) cmd_launch(cur_admin);
        else launch(act[pick]);
    }
}
/* ---------- Super+D: show desktop / bring the windows back ---------- */
static void show_desktop(void) {
    int any = 0;
    for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used && !wins[i].minimized) any = 1;
    if (any) { for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used && !wins[i].minimized) { wins[i].minimized = 1; wins[i].hid = 1; } }
    else for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used && wins[i].hid) { wins[i].minimized = 0; wins[i].hid = 0; }
    menu_items = NULL; sub_row = -1;
}
static void desk_paste_err(int r) {
    if (r == -5) dwm_message("Protected item: use File Manager");
    else if (r == -6) dwm_message("Blocked by the antivirus");
    else if (r == -1) dwm_message("Directory full");
    else if (r == -9) dwm_message("Cannot paste here");
    else if (r) dwm_message("Paste failed");
}
static void handle_mouse(MouseEvt *e) {
    if (e->type == MOUSE_MOVE) {
        if (icon_drag >= 0) {
            int ax = e->x - icon_sx, ay = e->y - icon_sy;
            if ((ax < 0 ? -ax : ax) + (ay < 0 ? -ay : ay) > 3) icon_moved = 1;
            if (icon_moved) {
                int nx = e->x - icon_dx, ny = e->y - icon_dy;
                if (nx < 0) nx = 0;
                if (nx > SCR_W - ICON_W) nx = SCR_W - ICON_W;
                if (ny < 0) ny = 0;
                if (ny > DESK_H - 30) ny = DESK_H - 30;
                icon_x[icon_drag] = nx; icon_y[icon_drag] = ny;
            }
            return;
        }
        if (drag_win >= 0) {
            Window *w = &wins[drag_win]; int ow = w->cw + 2 * BORDER;
            w->x = e->x - drag_dx; w->y = e->y - drag_dy;
            if (w->x < 20 - ow) w->x = 20 - ow;
            if (w->x > SCR_W - 20) w->x = SCR_W - 20;
            if (w->y < 0) w->y = 0;
            if (w->y > DESK_H - 12) w->y = DESK_H - 12;
        } else if (cap_win >= 0) {
            Window *w = &wins[cap_win];
            if (w->used && w->mouse) w->mouse(w, MOUSE_MOVE, e->x - w->x - CLI_X, e->y - w->y - CLI_Y, e->btn);
        }
        return;
    }
    if (e->type == MOUSE_UP) {
        if (icon_drag >= 0) {
            if (icon_moved) {
                icon_x[icon_drag] = (icon_x[icon_drag] + 2) / 4 * 4; icon_y[icon_drag] = (icon_y[icon_drag] + 2) / 4 * 4;
                last_click_id = -1; settings_save();
            }
            icon_drag = -1;
            return;
        }
        if (drag_win >= 0) { drag_win = -1; return; }
        if (cap_win >= 0) {
            int ci = cap_win; cap_win = -1;
            Window *w = &wins[ci];
            if (w->used && w->mouse) w->mouse(w, MOUSE_UP, e->x - w->x - CLI_X, e->y - w->y - CLI_Y, e->btn);
        }
        return;
    }
    /* button down */
    rename_end();
    if (menu_items) {
        sub_update();
        int shi = sub_hit(e->x, e->y);
        if (shi >= 0) { int n; const MenuItem *it; sub_geom(&n, &it); int a = it[shi].act; menu_items = NULL; sub_row = -1; launch(a); return; }   /* submenu item */
        int hi = menu_hit(e->x, e->y), act = hi >= 0 ? menu_items[hi].act : 0;
        if (is_sub(act)) return;                                                                                      /* stay open */
        menu_items = NULL; sub_row = -1;
        if (act) launch(act);
        return;
    }
    if (e->y >= DESK_H) {
        if (e->btn != BTN_L) return;
        if (ui_in(e->x, e->y, 2, DESK_H + 2, START_W, TB_BH)) { build_start(); menu_open(start_dyn, start_n, 2, DESK_H, 1); return; }
        if (ui_in(e->x, e->y, SCR_W - 88, DESK_H + 2, 16, TB_BH)) { volume_launch(); return; }
        int idx[MAX_WINDOWS], xs[MAX_WINDOWS], ws[MAX_WINDOWS], n = tb_layout(idx, xs, ws);
        for (int k = 0; k < n; k++)
            if (ui_in(e->x, e->y, xs[k], DESK_H + 2, ws[k], TB_BH)) {
                Window *w = &wins[idx[k]];
                if (w->minimized) win_focus(w);
                else if (w == win_top()) w->minimized = 1;
                else win_focus(w);
                return;
            }
        return;
    }
    int wi = win_at(e->x, e->y);
    if (wi >= 0) {
        Window *w = &wins[wi];
        if (w != win_top()) win_focus(w);
        int lx = e->x - w->x, ly = e->y - w->y;
        if (ly >= BORDER && ly < BORDER + TITLE_H && lx >= BORDER && lx < BORDER + w->cw) {
            if (e->btn != BTN_L) return;
            if (lx < BORDER + TITLE_H) { win_close(w); return; }
            if (lx >= BORDER + w->cw - TITLE_H) { win_toggle_max(w); return; }
            if (lx >= BORDER + w->cw - 2 * TITLE_H) { w->minimized = 1; return; }
            if (last_click_id == 100 + wi && sys_ticks - last_click_tick < 40) { win_toggle_max(w); last_click_id = -1; return; }
            last_click_id = 100 + wi; last_click_tick = sys_ticks;
            if (!w->maximized) { drag_win = wi; drag_dx = e->x - w->x; drag_dy = e->y - w->y; }
        } else if (ly >= CLI_Y && lx >= CLI_X && lx < CLI_X + w->cw && ly < CLI_Y + w->ch) {
            cap_win = wi;
            if (w->mouse) w->mouse(w, MOUSE_DOWN, lx - CLI_X, ly - CLI_Y, e->btn);
        }
        return;
    }
    int hit = -1, dhit = -1;
    for (int i = 0; i < NICONS; i++) {
        if (icon_acts[i] == ACT_CMD && cur_guest) continue;
        if (ui_in(e->x, e->y, icon_x[i], icon_y[i], ICON_W, 28)) hit = i;
    }
    for (int k = 0; k < dfile_n && dhit < 0; k++) {
        int dx, dy; if (!dfile_visible(k)) break;
        dfile_pos(k, &dx, &dy);
        if (ui_in(e->x, e->y, dx, dy, ICON_W, 28)) dhit = dfile_list[k];
    }
    if (e->btn == BTN_R) {
        if (hit >= 0) { sel_icon = ctx_icon = hit; sel_dfile = -1; menu_open(icon_items, 2, e->x, e->y, 0); }
        else if (dhit >= 0) {
            sel_dfile = ctx_dfile = dhit; sel_icon = -1;
            if (dfile_is_script(dhit) && !(fs_dir[dhit].pad[0] & DE_DIR)) menu_open(dcmd_items, 4, e->x, e->y, 0);
            else menu_open(dfile_items, 3, e->x, e->y, 0);
        } else { sel_icon = sel_dfile = -1; menu_open(desk_items, 5, e->x, e->y, 0); }
        return;
    }
    if (hit < 0 && dhit >= 0) {                                      /* left click on a desktop file / folder */
        sel_dfile = dhit; sel_icon = -1;
        if (last_click_id == 200 + dhit && sys_ticks - last_click_tick < 50) { last_click_id = -1; dfile_open(dhit, 0); return; }
        last_click_id = 200 + dhit; last_click_tick = sys_ticks;
        return;
    }
    sel_icon = hit; sel_dfile = -1;
    if (hit < 0) { last_click_id = -1; return; }
    if (last_click_id == hit && sys_ticks - last_click_tick < 50) { last_click_id = -1; launch(icon_acts[hit]); return; }
    last_click_id = hit; last_click_tick = sys_ticks;
    icon_drag = hit; icon_dx = e->x - icon_x[hit]; icon_dy = e->y - icon_y[hit]; icon_sx = e->x; icon_sy = e->y; icon_moved = 0;
}
__attribute__((unused)) static void desktop_run(void) {
    logoff = 0; menu_items = NULL; cap_win = drag_win = icon_drag = -1; sel_icon = -1; rename_icon = -1; sel_dfile = rename_dfile = -1; sub_row = -1; elev_locked = 0;
    while (kbd_get() >= 0) {}
    u32 last = sys_ticks;
    while (!logoff) {
        MouseEvt e; int k;
        spk_poll();                                                                                    /* switch the PC speaker off after a beep */
        while (mouse_next(&e)) handle_mouse(&e);
        while ((k = kbd_get()) >= 0) {
            if (k == KEY_CAD) { cad_menu(); if (logoff) break; continue; }                         /* Ctrl+Alt+Del */
            if (k == KEY_WIN_D) { show_desktop(); continue; }                                        /* Super+D */
            if (k == KEY_WIN) {                                                                      /* Super: Start menu */
                if (menu_items == start_dyn) { menu_items = NULL; sub_row = -1; } else { build_start(); menu_open(start_dyn, start_n, 2, DESK_H, 1); }
                continue;
            }
            if (k == KEY_CTRL('t')) { taskman_launch(); continue; }                                  /* Ctrl+T */
            if (k == KEY_ALT_F4) {                                                                   /* Alt+F4: close the focused window */
                Window *tw = win_top();
                menu_items = NULL; sub_row = -1; rename_icon = rename_dfile = -1;
                if (tw) win_close(tw); else dwm_message("No window to close");
                continue;
            }
            if (k == KEY_VOL_UP) { volume_step(5); continue; }                                       /* media keys / Ctrl+Alt+Up, Down, End */
            if (k == KEY_VOL_DN) { volume_step(-5); continue; }
            if (k == KEY_VOL_MUTE) { volume_toggle_mute(); continue; }
            if (rename_icon >= 0) { rename_key(k); continue; }
            if (rename_dfile >= 0) { dfile_rename_key(k); continue; }
            if (menu_items) { if (k == KEY_ESC) { menu_items = NULL; sub_row = -1; } continue; }
            if (!win_top()) {                                                                        /* desktop has the focus */
                if (k == KEY_DEL && sel_dfile >= 0) { dfile_delete(sel_dfile); continue; }
                if ((k == KEY_CTRL('c') || k == KEY_CTRL('x')) && sel_dfile >= 0) { int l[1]; l[0] = sel_dfile; fclip_set(l, 1, k == KEY_CTRL('x')); continue; }
                if (k == KEY_CTRL('v') && cur_home) { int cnt; desk_paste_err(fs_paste(cur_home, 1, &cnt)); continue; }
            }
            Window *t = win_top();
            if (t && t->key) t->key(t, k);
        }
        for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used && wins[i].tick) wins[i].tick(&wins[i]);
        render_frame();
        while (sys_ticks - last < 2) __asm__ volatile("hlt");
        last = sys_ticks;
    }
    for (int i = 0; i < MAX_WINDOWS; i++) if (wins[i].used) win_close(&wins[i]);
}

/* ===================== boot: POST, loading screen, login ===================== */
static int post_y;
void gfx_reset(void) { gfx_set_origin(0, 0); gfx_set_clip(0, 0, SCR_W, SCR_H); }
static void post_print(const char *s, u8 c) { gfx_text(4, post_y, s, c); post_y += 9; gfx_flip(); sleep_ticks(4); }
static int mem_ok(u32 a) {
    volatile u32 *p = (volatile u32 *)a; u32 sv = *p; int ok = 1;
    *p = 0xA5A5A5A5; if (*p != 0xA5A5A5A5) ok = 0;
    *p = 0x5A5A5A5A; if (*p != 0x5A5A5A5A) ok = 0;
    *p = sv;
    return ok;
}
static void cpu_detect(void) {
    u32 a, b, c, d, r[12];
    cpu_ok = 0; cpu_name[0] = 0;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0x80000000u));
    if (a < 0x80000004u) return;
    for (int i = 0; i < 3; i++)
        __asm__ volatile("cpuid" : "=a"(r[i * 4]), "=b"(r[i * 4 + 1]), "=c"(r[i * 4 + 2]), "=d"(r[i * 4 + 3]) : "a"(0x80000002u + i));
    memcpy(cpu_name, r, 48); cpu_name[48] = 0;
    int st = 0; while (cpu_name[st] == ' ') st++;
    if (st) memmove(cpu_name, cpu_name + st, strlen(cpu_name + st) + 1);
    int n = strlen(cpu_name); while (n > 0 && cpu_name[n - 1] == ' ') cpu_name[--n] = 0;
    cpu_ok = n > 0;
}
static void post_screen(void) {
    gfx_reset(); gfx_rect(0, 0, SCR_W, SCR_H, C_BLACK); post_y = 4;
    post_print("CCORE BIOS v1.1", C_WHITE);
    cpu_detect();
    char buf[64], *p;
    if (cpu_ok) {
        p = fmt_str(buf, "CPU: "); str_ncpy(p, cpu_name, 34); post_print(buf, C_LGRAY);
        if (strlen(cpu_name) > 33) { p = fmt_str(buf, "     "); str_ncpy(p, cpu_name + 33, 16); post_print(buf, C_LGRAY); }
    } else post_print("CPU: Not detected", C_LRED);
    post_y += 4;
    int my = post_y; post_y += 13;
    u32 mb = 1;
    for (; mb < 512; mb++) {
        if (!mem_ok(mb << 20) || !mem_ok((mb << 20) + 0xFFFFC)) break;
        if (mb % 2 == 0 || mb < 8) {
            gfx_rect(4, my, 300, 8, C_BLACK);
            p = fmt_str(buf, "Memory Test: "); p = fmt_u(p, (mb + 1) * 1024); fmt_str(p, " KB");
            gfx_text(4, my, buf, C_WHITE); gfx_flip(); sleep_ticks(1);
        }
    }
    ram_kb = mb * 1024;
    gfx_rect(4, my, 300, 8, C_BLACK);
    p = fmt_str(buf, "Memory Test: "); p = fmt_u(p, ram_kb); fmt_str(p, " KB OK");
    gfx_text(4, my, buf, C_LGREEN); gfx_flip(); sleep_ticks(10);
    ata_init();
    if (ata_ok) { p = fmt_str(buf, "ATA0: "); str_ncpy(p, ata_model, 30); post_print(buf, C_LGRAY);
        p = fmt_u(buf, ata_sectors / 2048); fmt_str(p, " MB, LBA28 PIO"); post_print(buf, C_LGRAY); }
    else post_print("ATA0: no drive detected", C_LRED);
    post_print("Keyboard: PS/2 detected", C_LGRAY);
    post_print(mouse_found ? "Mouse: PS/2 detected" : "Mouse: not found", mouse_found ? C_LGRAY : C_LRED);
    post_y += 4; post_print("Booting CCORE from hard disk...", C_WHITE);
    sleep_ticks(10);
}
static void loading_screen(void) {
    u32 t0 = sys_ticks; int stage = 0;
    const char *msg[5] = { "Starting CCORE...", "Mounting ATA disk...", "Loading settings...", "Starting window manager...", "Preparing desktop..." };
    for (;;) {
        u32 el = sys_ticks - t0; int pct = el * 100 / 100; if (pct > 100) pct = 100;
        int want = pct / 20; if (want > 4) want = 4;
        while (stage < want) {
            stage++;
            if (stage == 1) fs_mount();
            if (stage == 2) { wallpaper_rebuild(); }
        }
        gfx_reset(); gfx_rect(0, 0, SCR_W, SCR_H, C_BLUE);
        for (int i = 0; i < SCR_H; i += 4) gfx_hline(0, i, SCR_W, C_LBLUE);
        gfx_rect(40, 28, 240, 60, C_BLUE); gfx_frame(40, 28, 240, 60, C_WHITE);
        gfx_text_big(66 + 3, 38 + 3, "CCORE", C_BLACK, 5); gfx_text_big(66, 38, "CCORE", C_WHITE, 5);
        gfx_text(100, 78, "Version 1.1", C_YELLOW);
        { const char *m = msg[stage < 5 ? stage : 4]; gfx_text((SCR_W - (int)strlen(m) * 8) / 2, 112, m, C_WHITE); }
        gfx_sunken(60, 124, 200, 14, C_LGRAY);
        for (int i = 0; i < pct * 192 / 100 / 8; i++) gfx_rect(64 + i * 8, 127, 7, 8, C_BLUE);
#ifndef SETUP_BUILD
        gfx_text((SCR_W - 35 * 8) / 2, SCR_H - 14, "Press F8 or F4 repeatedly: Recovery", C_LGRAY);
#endif
        gfx_flip();
        if (pct >= 100) break;
        sleep_ticks(2);
    }
    if (stage < 2) { if (!fs_ok) fs_mount(); wallpaper_rebuild(); }
    sleep_ticks(5);
}
void gfx_wallpaper(void) { memcpy(backbuf, wallbuf, SCR_W * SCR_H); }
#ifndef SETUP_BUILD
static void login_screen(void) {
    char user[16], pass[16], msg[40] = ""; int ul, pl, field = 1, first = !has_user;
    cur_admin = 0; cur_guest = 0;
    if (first) user[0] = 0; else str_ncpy(user, acct_user, 16);
    ul = strlen(user); pass[0] = 0; pl = 0;
    while (kbd_get() >= 0) {}
    const int dw = 236, dh = 118, dx = (SCR_W - dw) / 2, dy = (SCR_H - dh) / 2, fx = dx + 94, fw = 130;
    for (;;) {
        MouseEvt e; int k, submit = 0, guest = 0;
        while (mouse_next(&e))
            if (e.type == MOUSE_DOWN && e.btn == BTN_L) {
                if (ui_in(e.x, e.y, fx, dy + 40, fw, 12)) field = 1;
                else if (ui_in(e.x, e.y, fx, dy + 58, fw, 12)) field = 2;
                else if (first) { if (ui_in(e.x, e.y, dx + 88, dy + 82, 60, 16)) submit = 1; }
                else if (ui_in(e.x, e.y, dx + 50, dy + 82, 50, 16)) submit = 1;
                else if (ui_in(e.x, e.y, dx + 136, dy + 82, 50, 16)) guest = 1;
            }
        while ((k = kbd_get()) >= 0) {
            if (k == KEY_TAB) field = field == 1 ? 2 : 1;
            else if (k == KEY_ENTER) { if (field == 1) field = 2; else submit = 1; }
            else if (k == KEY_BS) { if (field == 1 && ul) user[--ul] = 0; else if (field == 2 && pl) pass[--pl] = 0; }
            else if (k >= 32 && k < 127) {
                if (field == 1 && ul < 15) { user[ul++] = k; user[ul] = 0; }
                else if (field == 2 && pl < 15) { pass[pl++] = k; pass[pl] = 0; }
            }
        }
        if (guest) { strcpy(cur_user, "guest"); cur_guest = 1; return; }
        if (submit) {
            if (first) {                                   /* first login creates the account */
                if (!ul) { strcpy(msg, "Enter a user name."); field = 1; }
                else if (str_eq_nocase(user, "admin")) { strcpy(msg, "Name is reserved."); field = 1; }
                else { str_ncpy(acct_user, user, 16); str_ncpy(acct_pass, pass, 16); has_user = 1; settings_save(); strcpy(cur_user, acct_user); return; }
            } else if (str_eq_nocase(user, "admin") && strcmp(pass, admin_pass) == 0) { strcpy(cur_user, "admin"); cur_admin = 1; return; }
            else if (str_eq_nocase(user, acct_user) && strcmp(pass, acct_pass) == 0) { strcpy(cur_user, acct_user); return; }
            else { strcpy(msg, "Invalid name or password."); pass[0] = 0; pl = 0; field = 2; }
        }
        gfx_reset(); gfx_wallpaper();
        gfx_frame(dx, dy, dw, dh, C_BLACK); gfx_bevel(dx + 1, dy + 1, dw - 2, dh - 2, 1);
        gfx_rect(dx + 3, dy + 3, dw - 6, TITLE_H, theme_active[cfg.theme]);
        const char *tt = first ? "Create Account" : "CCORE Login";
        gfx_text(dx + 3 + (dw - 6 - (int)strlen(tt) * 8) / 2, dy + 4, tt, theme_text[cfg.theme]);
        gfx_text(dx + 10, dy + 20, "Welcome to CCORE 1.1", C_BLACK);
        gfx_text(dx + 10, dy + 42, "User name:", C_BLACK); gfx_text(dx + 10, dy + 60, "Password:", C_BLACK);
        gfx_sunken(fx, dy + 40, fw, 12, C_WHITE); gfx_sunken(fx, dy + 58, fw, 12, C_WHITE);
        gfx_text(fx + 3, dy + 42, user, C_BLACK);
        for (int i = 0; i < pl; i++) gfx_text(fx + 3 + i * 8, dy + 60, "*", C_BLACK);
        if ((sys_ticks / 50) & 1) gfx_vline(fx + 3 + (field == 1 ? ul : pl) * 8, (field == 1 ? dy + 42 : dy + 60), 8, C_BLACK);
        if (first) gfx_button(dx + 88, dy + 82, 60, 16, "Create", 0);
        else { gfx_button(dx + 50, dy + 82, 50, 16, "OK", 0); gfx_button(dx + 136, dy + 82, 50, 16, "Guest", 0); }
        gfx_text(dx + 10, dy + 72, msg, C_RED);
        gfx_text(dx + 10, dy + 102, first ? "New account will be created" : "Press Enter to log in", C_DGRAY);
        draw_mouse(); gfx_flip();
        sleep_ticks(2);
    }
}
#endif

void kernel_main(void) {
    gfx_reset();
    icons_arrange();
    mouse_init();
    __asm__ volatile("sti");
    vbe_init();
    pci_scan();
    snd_init();
    net_init();
    rec_watch = 1;
    post_screen();
    loading_screen();
    rec_watch = 0;
#ifndef SETUP_BUILD
    if (rec_hits >= 2) { recovery_run(); }                           /* F8/F4 pressed repeatedly during boot */
#endif
    if (cfg.res && dwm_set_resolution(cfg.res)) cfg.res = 0;
#ifdef SETUP_BUILD
    setup_run();
#else
    for (;;) { login_screen(); users_enter(); desktop_run(); }
#endif
}
