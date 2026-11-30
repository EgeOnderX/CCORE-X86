/* CCORE v1.0 - Drivers/mouse.c : PS/2 mouse (IRQ12) + event queue */
#include "../DWM.h"

int mouse_found;
static int mouse_on = 1;                                  /* 0 = ejected in Device Manager: bytes are read and thrown away */
int mouse_x = 160, mouse_y = 100;
volatile int mouse_btn;
typedef struct { int x, y, btn; } MQ;
static MQ mq[64];
static u32 mq_h, mq_t;
static u8 mpkt[3];
static int mcnt;
void irq_mouse(void) {
    u8 d = inb(0x60);
    if (!mouse_on) return;
    if (mcnt == 0 && !(d & 8)) return;
    mpkt[mcnt++] = d;
    if (mcnt < 3) return;
    mcnt = 0;
    if (mpkt[0] & 0xC0) return;
    int dx = mpkt[1] - ((mpkt[0] & 0x10) ? 256 : 0), dy = mpkt[2] - ((mpkt[0] & 0x20) ? 256 : 0);
    dy = -dy;
    int nx = dx * cfg.mouse_speed / 4, ny = dy * cfg.mouse_speed / 4;
    if (!nx && dx) nx = dx > 0 ? 1 : -1;
    if (!ny && dy) ny = dy > 0 ? 1 : -1;
    mouse_btn = mpkt[0] & 3;
    mouse_x += nx; mouse_y += ny;
    if (mouse_x < 0) mouse_x = 0;
    if (mouse_x >= SCR_W) mouse_x = SCR_W - 1;
    if (mouse_y < 0) mouse_y = 0;
    if (mouse_y >= SCR_H) mouse_y = SCR_H - 1;
    u32 n = (mq_h + 1) % 64;
    if (n != mq_t) { mq[mq_h].x = mouse_x; mq[mq_h].y = mouse_y; mq[mq_h].btn = mpkt[0] & 3; mq_h = n; }
}
static int mq_pending, prev_btn, last_x = -1, last_y = -1;
static MQ cur_ev;
int mouse_next(MouseEvt *e) {
    for (;;) {
        if (!mq_pending) {
            if (mq_h == mq_t) return 0;
            cur_ev = mq[mq_t]; mq_t = (mq_t + 1) % 64; mq_pending = 1;
        }
        int diff = (cur_ev.btn ^ prev_btn) & 3;
        if (diff) {
            int bit = (diff & 1) ? 1 : 2;
            e->type = (cur_ev.btn & bit) ? MOUSE_DOWN : MOUSE_UP;
            e->btn = bit; e->x = cur_ev.x; e->y = cur_ev.y;
            prev_btn ^= bit;
            if (bit == 1) {
                if (e->type == MOUSE_DOWN) { pressing = 1; press_x = e->x; press_y = e->y; }
                else { pressing = 0; release_tick = sys_ticks; }
            }
            return 1;
        }
        mq_pending = 0;
        if (cur_ev.x != last_x || cur_ev.y != last_y) {
            last_x = cur_ev.x; last_y = cur_ev.y;
            e->type = MOUSE_MOVE; e->btn = prev_btn; e->x = cur_ev.x; e->y = cur_ev.y;
            return 1;
        }
    }
}
static void kbc_wait_in(void) { for (int t = 0; t < 100000 && (inb(0x64) & 2); t++) {} }
static int kbc_wait_out(void) { for (int t = 0; t < 100000; t++) if (inb(0x64) & 1) return 1; return 0; }
static int mouse_cmd(u8 v) {
    kbc_wait_in(); outb(0x64, 0xD4); kbc_wait_in(); outb(0x60, v);
    return kbc_wait_out() && inb(0x60) == 0xFA;
}
void mouse_init(void) {
    while (inb(0x64) & 1) inb(0x60);
    kbc_wait_in(); outb(0x64, 0xA8);
    kbc_wait_in(); outb(0x64, 0x20); kbc_wait_out();
    u8 st = inb(0x60); st |= 2; st &= ~0x20;
    kbc_wait_in(); outb(0x64, 0x60); kbc_wait_in(); outb(0x60, st);
    mouse_found = mouse_cmd(0xF6) && mouse_cmd(0xF4);
}


static int mouse_drv_start(void) { mouse_on = 1; mq_h = mq_t = 0; mcnt = 0; mq_pending = 0; mouse_init(); return mouse_found ? 0 : -1; }
static void mouse_drv_stop(void) { mouse_cmd(0xF5); mouse_on = 0; mouse_found = 0; mouse_btn = 0; pressing = 0; mq_h = mq_t = 0; mcnt = 0; mq_pending = 0; }
static const char *mouse_drv_info(void) { return !mouse_on ? "Ejected: no pointer events" : mouse_found ? "PS/2 mouse, IRQ12: working" : "PS/2 mouse not found"; }
DRIVER(drv_mouse, "Mouse", "MOUSE.DRV", "PS/2 mouse, IRQ12", "Drivers/mouse.c", 0, mouse_drv_start, mouse_drv_stop, mouse_drv_info);
