/* CCORE v1.1 - volume.c : Volume Control. Slider 0-100, mute, test tone. Opened from the taskbar speaker icon, Start > System,
 * or by the hotkeys (media keys, Ctrl+Alt+Up / Down / End). With a Sound Blaster 16 the level changes the real loudness;
 * the PC speaker has a fixed amplitude, so there it can only be muted (the window says so). */
#include "../System/DWM.h"

#define SX 8
#define SW 164
static int dragging;

static void draw(Window *w) {
    (void)w;
    char b[32], *p;
    gfx_text_n(8, 4, snd_name(), C_BLACK, 22);
    p = fmt_str(b, "Volume "); p = fmt_u(p, cfg.vmute ? 0 : cfg.vol); fmt_str(p, "%");
    gfx_text(8, 16, b, cfg.vmute ? C_RED : C_BLUE);
    if (cfg.vmute) gfx_text(100, 16, "MUTED", C_RED);
    gfx_sunken(SX, 28, SW, 12, C_WHITE);
    gfx_rect(SX + 2, 30, (SW - 4) * (cfg.vmute ? 0 : cfg.vol) / 100, 8, cfg.vmute ? C_DGRAY : C_BLUE);
    int kx = SX + 2 + (SW - 4) * cfg.vol / 100 - 2;
    gfx_button(kx, 26, 6, 16, "", 0);
    gfx_button(8, 48, 22, 16, "-", 0); gfx_button(34, 48, 22, 16, "+", 0);
    gfx_button(62, 48, 52, 16, cfg.vmute ? "Unmute" : "Mute", 0); gfx_button(120, 48, 52, 16, "Test", 0);
}
static void slide(int x) { int v = (x - SX - 2) * 100 / (SW - 4); if (v < 0) v = 0; if (v > 100) v = 100; cfg.vol = v; cfg.vmute = 0; }
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b;
    if (t == MOUSE_DOWN) {
        if (ui_in(x, y, SX, 24, SW, 20)) { dragging = 1; slide(x); }
        else if (ui_in(x, y, 8, 48, 22, 16)) snd_set_volume(cfg.vol - 5);
        else if (ui_in(x, y, 34, 48, 22, 16)) snd_set_volume(cfg.vol + 5);
        else if (ui_in(x, y, 62, 48, 52, 16)) snd_set_mute(!cfg.vmute);
        else if (ui_in(x, y, 120, 48, 52, 16)) snd_test();
    } else if (t == MOUSE_MOVE && dragging) slide(x);
    else if (t == MOUSE_UP && dragging) { dragging = 0; snd_set_volume(cfg.vol); snd_test(); }
}
static void key(Window *w, int k) {
    if (k == KEY_ESC) win_close(w);
    else if (k == KEY_LEFT || k == KEY_DOWN || k == '-') snd_set_volume(cfg.vol - 5);
    else if (k == KEY_RIGHT || k == KEY_UP || k == '+' || k == '=') snd_set_volume(cfg.vol + 5);
    else if (k == 'm' || k == 'M') snd_set_mute(!cfg.vmute);
    else if (k == ' ' || k == KEY_ENTER) snd_test();
}
void volume_launch(void) {
    Window *w = win_find(APP_VOLUME);
    if (w) { win_focus(w); return; }
    w = win_create("Volume", APP_VOLUME, SCR_W - 190, DESK_H - 92, 180, 70, app_mem_kb(0));
    if (!w) return;
    dragging = 0; w->draw = draw; w->mouse = mouse; w->key = key;
}
void volume_step(int d) { snd_set_volume(cfg.vol + d); snd_test(); volume_launch(); }
void volume_toggle_mute(void) { snd_set_mute(!cfg.vmute); if (!cfg.vmute) snd_test(); volume_launch(); }
