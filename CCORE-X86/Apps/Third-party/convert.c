/* CCORE v1.1 - Apps/Third-party/convert.c : Unit Converter. Length, weight, temperature and speed. Type a number (digits and '.'), pick the units. */
#include "../../System/DWM.h"
typedef struct { const char *n; u32 num, den; } Unit;
static const Unit len_u[] = { { "m", 1, 1 }, { "km", 1000, 1 }, { "mi", 201168, 125 }, { "ft", 381, 1250 }, { "in", 127, 5000 } };
static const Unit wt_u[] = { { "g", 1, 1 }, { "kg", 1000, 1 }, { "lb", 56699, 125 }, { "oz", 567, 20 }, { "mg", 1, 1000 } };
static const Unit sp_u[] = { { "m/h", 1, 1 }, { "km/h", 1000, 1 }, { "mph", 201168, 125 }, { "kn", 1852, 1 }, { "m/s", 3600, 1 } };
static const Unit tp_u[] = { { "C", 0, 0 }, { "F", 0, 0 }, { "K", 0, 0 } };
static const char *const cats[] = { "Length", "Weight", "Temp", "Speed" };
static struct { int cat, from, to, n; char in[9]; } c;
static const Unit *units(int *n) { *n = c.cat == 2 ? 3 : 5; return c.cat == 0 ? len_u : c.cat == 1 ? wt_u : c.cat == 2 ? tp_u : sp_u; }
static u32 muldiv(u32 v, u32 n, u32 d) { return (v / d) * n + ((v % d) * n) / d; }
static int parse(void) {                                      /* typed text -> hundredths */
    int v = 0, dec = -1;
    for (int i = 0; c.in[i]; i++) { if (c.in[i] == '.') dec = 0; else if (dec < 2) { v = v * 10 + c.in[i] - '0'; if (dec >= 0) dec++; } }
    if (dec < 0) dec = 0;
    for (; dec < 2; dec++) v *= 10;
    return v;
}
static void convert(char *out) {                              /* result in thousandths of the target unit */
    int v = parse(), nn; const Unit *u = units(&nn), *t = &u[c.to]; int r;
    if (c.cat == 2) {                                         /* temperature via Celsius (hundredths) */
        int cc = c.from == 0 ? v : c.from == 1 ? (v - 3200) * 5 / 9 : v - 27315;
        r = (c.to == 0 ? cc : c.to == 1 ? cc * 9 / 5 + 3200 : cc + 27315) * 10;
    } else {
        u32 base = muldiv(v, u[c.from].num, u[c.from].den);
        if (base > 400000000u) { strcpy(out, "Too large"); return; }
        r = muldiv(base, t->den * 10, t->num);
    }
    char *p = out; if (r < 0) { *p++ = '-'; r = -r; }
    p = fmt_u(p, r / 1000); *p++ = '.'; *p++ = '0' + (r / 100) % 10; *p++ = '0' + (r / 10) % 10; *p++ = '0' + r % 10; *p++ = ' '; fmt_str(p, t->n);
}
static void draw(Window *w) {
    (void)w; int n; const Unit *u = units(&n); char b[24];
    for (int i = 0; i < 4; i++) gfx_button(4 + i * 66, 4, 62, 14, cats[i], c.cat == i);
    gfx_text(8, 26, "Value:", C_BLACK); gfx_sunken(60, 23, 100, 12, C_WHITE); gfx_text(63, 25, c.in, C_BLACK);
    gfx_text(8, 42, "From", C_BLUE); gfx_text(148, 42, "To", C_BLUE);
    for (int i = 0; i < n; i++) { gfx_button(8, 52 + i * 15, 60, 14, u[i].n, c.from == i); gfx_button(148, 52 + i * 15, 60, 14, u[i].n, c.to == i); }
    convert(b); gfx_sunken(4, 130, 264, 14, C_BLACK); gfx_text(8, 133, "=", C_LGREEN); gfx_text(24, 133, b, C_LGREEN);
}
static void mouse(Window *w, int t, int x, int y, int b) {
    (void)w; (void)b; if (t != MOUSE_DOWN) return;
    int n; units(&n);
    for (int i = 0; i < 4; i++) if (ui_in(x, y, 4 + i * 66, 4, 62, 14)) { c.cat = i; c.from = 0; c.to = 1; }
    for (int i = 0; i < n; i++) { if (ui_in(x, y, 8, 52 + i * 15, 60, 14)) c.from = i; if (ui_in(x, y, 148, 52 + i * 15, 60, 14)) c.to = i; }
}
static void key(Window *w, int k) {
    int l = strlen(c.in);
    if (k == KEY_ESC) win_close(w);
    else if (k == KEY_BS) { if (l) c.in[l - 1] = 0; }
    else if (((k >= '0' && k <= '9') || k == '.') && l < 8) { c.in[l] = k; c.in[l + 1] = 0; }
}
void convert_launch(void) {
    Window *w = win_find(APP_THIRD + 6);
    if (w) { win_focus(w); return; }
    w = win_create("Unit Converter", APP_THIRD + 6, 20, 8, 272, 150, app_mem_kb(sizeof c));
    if (!w) return;
    memset(&c, 0, sizeof c); c.to = 1; strcpy(c.in, "1");
    w->draw = draw; w->mouse = mouse; w->key = key;
}
TP_APP("Unit Converter", TP_PROGRAMS, convert_launch);
