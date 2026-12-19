/* CCORE v1.1 - Drivers/keyboard.c : PS/2 keyboard (IRQ1) with Shift/Caps/Ctrl/Alt/Super tracking
 *   Ctrl+letter   -> KEY_CTRL(letter)         Ctrl+Alt+Del -> KEY_CAD
 *   Super+D       -> KEY_WIN_D                Super alone  -> KEY_WIN (on release)
 *   Alt+F4        -> KEY_ALT_F4               Ctrl+Alt+Up/Down/End or media keys -> volume (v1.1)             */
#include "../DWM.h"

#define KQ 64
static volatile int kq[KQ];
static volatile u32 kq_h, kq_t;
static int k_shift, k_caps, k_ext, k_ctrl, k_alt, k_super, win_pending;
volatile int kbd_mods;
static u8 held[128], held_ext[128];                      /* physically held keys (scancode set 1), used by games */
int kbd_held(int sc, int ext) { return (sc >= 0 && sc < 128) ? (ext ? held_ext[sc] : held[sc]) : 0; }
static void kq_push(int k) { u32 n = (kq_h + 1) % KQ; if (n != kq_t) { kq[kq_h] = k; kq_h = n; } }
int kbd_get(void) { if (kq_t == kq_h) return -1; int k = kq[kq_t]; kq_t = (kq_t + 1) % KQ; return k; }
static const char sc_lo[58] = { 0,27,'1','2','3','4','5','6','7','8','9','0','-','=',8,9,
    'q','w','e','r','t','y','u','i','o','p','[',']',10,0,'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\',
    'z','x','c','v','b','n','m',',','.','/',0,'*',0,' ' };
static int shift_char(int c) {
    switch (c) {
    case '1': return '!'; case '2': return '@'; case '3': return '#'; case '4': return '$'; case '5': return '%';
    case '6': return '^'; case '7': return '&'; case '8': return '*'; case '9': return '('; case '0': return ')';
    case '-': return '_'; case '=': return '+'; case '[': return '{'; case ']': return '}'; case ';': return ':';
    case '\'': return '"'; case '`': return '~'; case '\\': return '|'; case ',': return '<'; case '.': return '>';
    case '/': return '?';
    }
    return c;
}
static void upd_mods(void) { kbd_mods = (k_shift ? MOD_SHIFT : 0) | (k_ctrl ? MOD_CTRL : 0) | (k_alt ? MOD_ALT : 0) | (k_super ? MOD_SUPER : 0); }
void irq_keyboard(void) {
    u8 sc = inb(0x60);
    if (sc == 0xE0) { k_ext = 1; return; }
    int ext = k_ext, rel = sc & 0x80; k_ext = 0; sc &= 0x7F;
    if (ext) held_ext[sc] = !rel; else held[sc] = !rel;
    if (sc == 0x2A || sc == 0x36) { if (!ext) { k_shift = !rel; upd_mods(); } return; }
    if (sc == 0x1D) { k_ctrl = !rel; upd_mods(); return; }                    /* left / right Ctrl */
    if (sc == 0x38) { k_alt = !rel; upd_mods(); return; }                     /* Alt / AltGr */
    if (ext && (sc == 0x5B || sc == 0x5C)) {                                  /* left / right Super (Windows) key */
        if (!rel) { k_super = 1; win_pending = 1; }
        else { k_super = 0; if (win_pending) kq_push(KEY_WIN); win_pending = 0; }
        upd_mods(); return;
    }
    if (!ext && sc == 0x3A) { if (!rel) k_caps ^= 1; return; }
    if (rel) return;
    if (k_super) win_pending = 0;                                             /* Super was used as a modifier */
    int k = 0;
    if (ext) {
        switch (sc) {
        case 0x48: k = (k_ctrl && k_alt) ? KEY_VOL_UP : KEY_UP; break; case 0x50: k = (k_ctrl && k_alt) ? KEY_VOL_DN : KEY_DOWN; break;
        case 0x30: k = KEY_VOL_UP; break; case 0x2E: k = KEY_VOL_DN; break; case 0x20: k = KEY_VOL_MUTE; break;      /* media keys */ case 0x4B: k = KEY_LEFT; break;
        case 0x4D: k = KEY_RIGHT; break; case 0x47: k = KEY_HOME; break; case 0x4F: k = (k_ctrl && k_alt) ? KEY_VOL_MUTE : KEY_END; break;
        case 0x53: k = (k_ctrl && k_alt) ? KEY_CAD : KEY_DEL; break; case 0x49: k = KEY_PGUP; break; case 0x51: k = KEY_PGDN; break;
        case 0x1C: k = KEY_ENTER; break; case 0x35: k = '/'; break;
        }
    } else if (sc >= 0x47 && sc <= 0x53) {
        if (sc == 0x53 && k_ctrl && k_alt) k = KEY_CAD;                       /* keypad Del */
        else k = "789-456+1230."[sc - 0x47];
    } else if (sc == 0x3E) {
        k = k_alt ? KEY_ALT_F4 : KEY_F4;
    } else if (sc == 0x42) {
        k = KEY_F8;
    } else if (sc == 0x3C) {
        k = KEY_F2;
    } else if (sc == 0x3F) {
        k = KEY_F5;
    } else if (sc < 58) {
        k = sc_lo[sc];
        if (k >= 'a' && k <= 'z') {
            if (k_super) k = (k == 'd') ? KEY_WIN_D : 0;
            else if (k_ctrl && !k_alt) k = KEY_CTRL(k);
            else if (k_shift ^ k_caps) k -= 32;
        } else if (k_super) k = 0;
        else if (k_shift) k = shift_char(k);
    }
    if (k) kq_push(k);
}

static int kbd_drv_start(void) {                                   /* "restart": forget modifier state, drain the controller */
    k_shift = k_ctrl = k_alt = k_super = k_ext = win_pending = 0; kq_h = kq_t = 0;
    for (int i = 0; i < 128; i++) held[i] = held_ext[i] = 0;
    upd_mods();
    for (int t = 0; t < 16 && (inb(0x64) & 1); t++) inb(0x60);
    return 0;
}
static void kbd_drv_stop(void) {}
static const char *kbd_drv_info(void) { return "PS/2 keyboard, IRQ1: working"; }
DRIVER(drv_keyboard, "Keyboard", "KEYBOARD.DRV", "PS/2 keyboard, Shift/Ctrl/Alt/Super", "Drivers/keyboard.c", 1, kbd_drv_start, kbd_drv_stop, kbd_drv_info);
