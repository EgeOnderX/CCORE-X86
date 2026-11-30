/* CCORE v1.0 - Drivers/vga.c : VGA mode 13h + Bochs/QEMU VBE ("dispi") linear-framebuffer modes */
#include "../DWM.h"

u8 *vga_fb = (u8 *)0xA0000;                 /* where gfx_flip() copies the back buffer to */
static u32 lfb_addr;
static void dispi(u16 i, u16 v) { outw(0x1CE, i); outw(0x1CF, v); }
u32 gfx_fb_addr(void) { return (u32)vga_fb; }
void vbe_init(void) {
    vbe_ok = 0;
    for (u32 dev = 0; dev < 32; dev++) {
        u32 a = 0x80000000u | (dev << 11);
        outl(0xCF8, a); if (inl(0xCFC) == 0xFFFFFFFFu) continue;
        outl(0xCF8, a | 8); if ((inl(0xCFC) >> 24) != 3) continue;          /* display controller */
        outl(0xCF8, a | 0x10); u32 bar = inl(0xCFC);
        if ((bar & 1) || !(bar & ~0xFu)) continue;
        outw(0x1CE, 0); u16 id = inw(0x1CF);
        if (id < 0xB0C0 || id > 0xB0CF) continue;
        outl(0xCF8, a | 4); u32 cmd = inl(0xCFC); outl(0xCF8, a | 4); outl(0xCFC, cmd | 7);
        lfb_addr = bar & ~0xFu; vbe_ok = 1; return;
    }
}

/* switch the video hardware to resolution index r (0 = VGA 320x200 mode 13h); -1 if not possible */
int vga_set_mode(int r, int w, int h) {
    if (r > 0) {
        if (!vbe_ok) return -1;
        dispi(4, 0); dispi(1, w); dispi(2, h); dispi(3, 8); dispi(6, w); dispi(4, 0x41);
        vga_fb = (u8 *)lfb_addr;
    } else {
        if (vbe_ok) dispi(4, 0);
        vga_fb = (u8 *)0xA0000;
    }
    return 0;
}

static int vga_drv_start(void) { vbe_init(); return 0; }
static void vga_drv_stop(void) {}
static const char *vga_drv_info(void) { static char b[40]; char *p = fmt_str(b, vbe_ok ? "Bochs VBE, " : "VGA 13h only, "); str_ncpy(p, res_names[cur_res], 20); return b; }
DRIVER(drv_vga, "Display Adapter", "VGA.DRV", "VGA 13h + Bochs/QEMU VBE to 1024x768", "Drivers/vga.c", 1, vga_drv_start, vga_drv_stop, vga_drv_info);
