/* CCORE v1.0 - Apps/Third-party/racer3d.c : "Racer 3D" - a 3D car game (third-party example app, also a test for the 3D renderer)
 *
 * Everything on screen is projected with the real perspective transform of System/gfx3d.c: the road is a chain of 3D quads
 * (curves and hills), the cars and trees are flat-shaded 3D polygon meshes, drawn far to near (painter's algorithm).
 *   Up / W accelerate     Down / S brake     Left / Right (A / D) steer     P pause     Enter / Space new game
 * Keep to the road: grass slows you down, hitting a car costs speed and time. Every checkpoint gives you more time.
 * This file is a complete third-party app: it only needs the line  TP_APP(...)  at the end to appear in Start > Games.  */
#include "../../System/DWM.h"

#define SEG 200                                  /* length of one road segment (world units) */
#define NSEG 480
#define DRAW 50                                  /* segments drawn ahead */
#define RW 1200                                  /* half road width */
#define CAMH 520                                 /* camera height above the road */
#define PLAYERZ 1100                             /* distance of the player's car in front of the camera */
#define MAXSPEED 12000                           /* world units per second */
#define VX 2
#define VY 2
#define VW 300
#define VH 144
#define NCARS 8
#define CHECK 120                                /* a checkpoint every CHECK segments */
enum { S_READY, S_RUN, S_PAUSE, S_OVER };

static const V3 car_player_v[] = { {-180,40,-320}, {180,40,-320}, {180,150,-320}, {-180,150,-320}, {-180,40,320}, {180,40,320}, {180,150,320}, {-180,150,320}, {-130,150,-120}, {130,150,-120}, {130,250,-120}, {-130,250,-120}, {-130,150,200}, {130,150,200}, {130,250,200}, {-130,250,200}, {-208,0,-250}, {-150,0,-250}, {-150,80,-250}, {-208,80,-250}, {-208,0,250}, {-150,0,250}, {-150,80,250}, {-208,80,250}, {150,0,-250}, {208,0,-250}, {208,80,-250}, {150,80,-250}, {150,0,250}, {208,0,250}, {208,80,250}, {150,80,250}, {-170,90,-322}, {-90,90,-322}, {-90,130,-322}, {-170,130,-322}, {90,90,-322}, {170,90,-322}, {170,130,-322}, {90,130,-322} };
static const G3Face car_player_f[] = { {4,{3,2,1,0},G3_RED}, {4,{4,5,6,7},G3_RED}, {4,{4,7,3,0},G3_RED}, {4,{1,2,6,5},G3_RED}, {4,{7,6,2,3},G3_RED}, {4,{0,1,5,4},G3_BLACK}, {4,{11,10,9,8},G3_BLUE}, {4,{12,13,14,15},G3_BLUE}, {4,{12,15,11,8},G3_BLUE}, {4,{9,10,14,13},G3_BLUE}, {4,{15,14,10,11},G3_RED}, {4,{19,18,17,16},G3_BLACK}, {4,{20,21,22,23},G3_BLACK}, {4,{20,23,19,16},G3_BLACK}, {4,{17,18,22,21},G3_BLACK}, {4,{23,22,18,19},G3_BLACK}, {4,{27,26,25,24},G3_BLACK}, {4,{28,29,30,31},G3_BLACK}, {4,{28,31,27,24},G3_BLACK}, {4,{25,26,30,29},G3_BLACK}, {4,{31,30,26,27},G3_BLACK}, {4,{35,34,33,32},G3_YELLOW}, {4,{39,38,37,36},G3_YELLOW} };
static const G3Mesh car_player = { 40, car_player_v, 23, car_player_f };
static const V3 car_a_v[] = { {-180,40,-320}, {180,40,-320}, {180,150,-320}, {-180,150,-320}, {-180,40,320}, {180,40,320}, {180,150,320}, {-180,150,320}, {-130,150,-120}, {130,150,-120}, {130,250,-120}, {-130,250,-120}, {-130,150,200}, {130,150,200}, {130,250,200}, {-130,250,200}, {-208,0,-250}, {-150,0,-250}, {-150,80,-250}, {-208,80,-250}, {-208,0,250}, {-150,0,250}, {-150,80,250}, {-208,80,250}, {150,0,-250}, {208,0,-250}, {208,80,-250}, {150,80,-250}, {150,0,250}, {208,0,250}, {208,80,250}, {150,80,250}, {-170,90,-322}, {-90,90,-322}, {-90,130,-322}, {-170,130,-322}, {90,90,-322}, {170,90,-322}, {170,130,-322}, {90,130,-322} };
static const G3Face car_a_f[] = { {4,{3,2,1,0},G3_BLUE}, {4,{4,5,6,7},G3_BLUE}, {4,{4,7,3,0},G3_BLUE}, {4,{1,2,6,5},G3_BLUE}, {4,{7,6,2,3},G3_BLUE}, {4,{0,1,5,4},G3_BLACK}, {4,{11,10,9,8},G3_BLUE}, {4,{12,13,14,15},G3_BLUE}, {4,{12,15,11,8},G3_BLUE}, {4,{9,10,14,13},G3_BLUE}, {4,{15,14,10,11},G3_BLUE}, {4,{19,18,17,16},G3_BLACK}, {4,{20,21,22,23},G3_BLACK}, {4,{20,23,19,16},G3_BLACK}, {4,{17,18,22,21},G3_BLACK}, {4,{23,22,18,19},G3_BLACK}, {4,{27,26,25,24},G3_BLACK}, {4,{28,29,30,31},G3_BLACK}, {4,{28,31,27,24},G3_BLACK}, {4,{25,26,30,29},G3_BLACK}, {4,{31,30,26,27},G3_BLACK}, {4,{35,34,33,32},G3_RED}, {4,{39,38,37,36},G3_RED} };
static const G3Mesh car_a = { 40, car_a_v, 23, car_a_f };
static const V3 car_b_v[] = { {-180,40,-320}, {180,40,-320}, {180,150,-320}, {-180,150,-320}, {-180,40,320}, {180,40,320}, {180,150,320}, {-180,150,320}, {-130,150,-120}, {130,150,-120}, {130,250,-120}, {-130,250,-120}, {-130,150,200}, {130,150,200}, {130,250,200}, {-130,250,200}, {-208,0,-250}, {-150,0,-250}, {-150,80,-250}, {-208,80,-250}, {-208,0,250}, {-150,0,250}, {-150,80,250}, {-208,80,250}, {150,0,-250}, {208,0,-250}, {208,80,-250}, {150,80,-250}, {150,0,250}, {208,0,250}, {208,80,250}, {150,80,250}, {-170,90,-322}, {-90,90,-322}, {-90,130,-322}, {-170,130,-322}, {90,90,-322}, {170,90,-322}, {170,130,-322}, {90,130,-322} };
static const G3Face car_b_f[] = { {4,{3,2,1,0},G3_YELLOW}, {4,{4,5,6,7},G3_YELLOW}, {4,{4,7,3,0},G3_YELLOW}, {4,{1,2,6,5},G3_YELLOW}, {4,{7,6,2,3},G3_YELLOW}, {4,{0,1,5,4},G3_BLACK}, {4,{11,10,9,8},G3_BLUE}, {4,{12,13,14,15},G3_BLUE}, {4,{12,15,11,8},G3_BLUE}, {4,{9,10,14,13},G3_BLUE}, {4,{15,14,10,11},G3_YELLOW}, {4,{19,18,17,16},G3_BLACK}, {4,{20,21,22,23},G3_BLACK}, {4,{20,23,19,16},G3_BLACK}, {4,{17,18,22,21},G3_BLACK}, {4,{23,22,18,19},G3_BLACK}, {4,{27,26,25,24},G3_BLACK}, {4,{28,29,30,31},G3_BLACK}, {4,{28,31,27,24},G3_BLACK}, {4,{25,26,30,29},G3_BLACK}, {4,{31,30,26,27},G3_BLACK}, {4,{35,34,33,32},G3_RED}, {4,{39,38,37,36},G3_RED} };
static const G3Mesh car_b = { 40, car_b_v, 23, car_b_f };
static const V3 car_c_v[] = { {-180,40,-320}, {180,40,-320}, {180,150,-320}, {-180,150,-320}, {-180,40,320}, {180,40,320}, {180,150,320}, {-180,150,320}, {-130,150,-120}, {130,150,-120}, {130,250,-120}, {-130,250,-120}, {-130,150,200}, {130,150,200}, {130,250,200}, {-130,250,200}, {-208,0,-250}, {-150,0,-250}, {-150,80,-250}, {-208,80,-250}, {-208,0,250}, {-150,0,250}, {-150,80,250}, {-208,80,250}, {150,0,-250}, {208,0,-250}, {208,80,-250}, {150,80,-250}, {150,0,250}, {208,0,250}, {208,80,250}, {150,80,250}, {-170,90,-322}, {-90,90,-322}, {-90,130,-322}, {-170,130,-322}, {90,90,-322}, {170,90,-322}, {170,130,-322}, {90,130,-322} };
static const G3Face car_c_f[] = { {4,{3,2,1,0},G3_WHITE}, {4,{4,5,6,7},G3_WHITE}, {4,{4,7,3,0},G3_WHITE}, {4,{1,2,6,5},G3_WHITE}, {4,{7,6,2,3},G3_WHITE}, {4,{0,1,5,4},G3_BLACK}, {4,{11,10,9,8},G3_BLUE}, {4,{12,13,14,15},G3_BLUE}, {4,{12,15,11,8},G3_BLUE}, {4,{9,10,14,13},G3_BLUE}, {4,{15,14,10,11},G3_WHITE}, {4,{19,18,17,16},G3_BLACK}, {4,{20,21,22,23},G3_BLACK}, {4,{20,23,19,16},G3_BLACK}, {4,{17,18,22,21},G3_BLACK}, {4,{23,22,18,19},G3_BLACK}, {4,{27,26,25,24},G3_BLACK}, {4,{28,29,30,31},G3_BLACK}, {4,{28,31,27,24},G3_BLACK}, {4,{25,26,30,29},G3_BLACK}, {4,{31,30,26,27},G3_BLACK}, {4,{35,34,33,32},G3_RED}, {4,{39,38,37,36},G3_RED} };
static const G3Mesh car_c = { 40, car_c_v, 23, car_c_f };
static const V3 tree_mesh_v[] = { {-25,0,-25}, {25,0,-25}, {25,200,-25}, {-25,200,-25}, {-25,0,25}, {25,0,25}, {25,200,25}, {-25,200,25}, {0,620,0}, {-140,180,-140}, {140,180,-140}, {140,180,140}, {-140,180,140} };
static const G3Face tree_mesh_f[] = { {4,{3,2,1,0},G3_YELLOW}, {4,{4,5,6,7},G3_YELLOW}, {4,{4,7,3,0},G3_YELLOW}, {4,{1,2,6,5},G3_YELLOW}, {3,{8,10,9,0},G3_GREEN}, {3,{8,11,10,0},G3_GREEN}, {3,{8,12,11,0},G3_GREEN}, {3,{8,9,12,0},G3_GREEN}, {4,{9,10,11,12},G3_GREEN} };
static const G3Mesh tree_mesh = { 13, tree_mesh_v, 9, tree_mesh_f };

static int curve16[NSEG], hy[NSEG + 1];
static struct { int z, pxn, speed, mesh; } car[NCARS];
static struct {
    int state, pos, speed, pxn, steer, crash, score, lap, passes, time_left, best;
    u32 last, crash_until, checks, msgt; int total; char msg[28]; int bgoff; u32 seed;
} g;
static const G3Mesh *const car_mesh[4] = { &car_player, &car_a, &car_b, &car_c };

static u32 rnd(void) { g.seed = g.seed * 1664525u + 1013904223u; return g.seed >> 10; }
static void build_track(void) {
    static const struct { u8 e, h, l; s8 c; } sec[] = {
        { 25, 0, 0, 0 }, { 20, 30, 20, 2 }, { 10, 10, 10, 0 }, { 20, 25, 20, -3 }, { 15, 40, 15, 0 },
        { 25, 30, 25, 4 }, { 10, 20, 10, 0 }, { 30, 40, 30, -4 } };
    int i = 0;
    for (unsigned s = 0; s < sizeof sec / sizeof sec[0]; s++) {
        int e = sec[s].e, h = sec[s].h, l = sec[s].l, c = sec[s].c * 16;
        for (int n = 0; n < e && i < NSEG; n++) curve16[i++] = c * n / e;
        for (int n = 0; n < h && i < NSEG; n++) curve16[i++] = c;
        for (int n = 0; n < l && i < NSEG; n++) curve16[i++] = c * (l - n) / l;
    }
    while (i < NSEG) curve16[i++] = 0;
    for (i = 0; i <= NSEG; i++) hy[i] = ((g3_sin(i * 256 / 120) * 700) >> 8) + ((g3_sin(i * 256 / 48 + 20) * 260) >> 8);   /* periodic: NSEG = 4 * 120 */
}
static void new_game(void) {
    u32 sd = g.seed ^ sys_ticks, best = g.best;
    memset(&g, 0, sizeof g);
    g.seed = sd * 2654435761u + 7; g.best = best; g.state = S_RUN; g.time_left = 60 * 100; g.last = sys_ticks; g.lap = 1;
    for (int i = 0; i < NCARS; i++) {
        car[i].z = (PLAYERZ + 2500 + i * (NSEG * SEG / NCARS)) % (NSEG * SEG);
        car[i].pxn = ((int)(rnd() % 3) - 1) * 150; car[i].speed = 3000 + (int)(rnd() % 4500); car[i].mesh = 1 + (int)(rnd() % 3);
    }
    strcpy(g.msg, "GO!"); g.msgt = sys_ticks + 100;
}
static int wrapz(int z) { int t = NSEG * SEG; z %= t; return z < 0 ? z + t : z; }
static void say(const char *m) { str_ncpy(g.msg, m, 28); g.msgt = sys_ticks + 150; }

/* ---------- one physics step = 20 ms ---------- */
static void step(Window *w) {
    int up = kbd_held(0x48, 1) || kbd_held(0x11, 0), dn = kbd_held(0x50, 1) || kbd_held(0x1F, 0);
    int lf = kbd_held(0x4B, 1) || kbd_held(0x1E, 0), rt = kbd_held(0x4D, 1) || kbd_held(0x20, 0);
    if (win_top() != w) up = dn = lf = rt = 0;                             /* only the focused window drives */
    int spct = g.speed * 256 / MAXSPEED, seg = (g.pos / SEG) % NSEG;
    int maxs = (g.pxn > 256 || g.pxn < -256) ? MAXSPEED / 3 : MAXSPEED;     /* grass */
    if (up) g.speed += 45; else if (dn) g.speed -= 130; else g.speed -= 22;
    if (g.speed > maxs) g.speed -= (g.speed - maxs > 300) ? 150 : (g.speed - maxs);
    if (g.speed < 0) g.speed = 0;
    int dir = rt - lf; g.steer = dir;
    g.pxn += (10 * spct >> 8) * dir;
    g.pxn -= (spct * curve16[seg] * 3) / 4000;                              /* centrifugal force pushes you out of curves */
    if (g.pxn > 560) { g.pxn = 520; g.speed /= 2; g.crash = 1; say("CRASH: scenery"); spk_beep(160, 150); }   /* trees beside the road */
    if (g.pxn < -560) { g.pxn = -520; g.speed /= 2; g.crash = 1; say("CRASH: scenery"); spk_beep(160, 150); }
    g.pos += g.speed / 50; g.total += g.speed / 50;
    if (g.pos >= NSEG * SEG) { g.pos -= NSEG * SEG; g.lap++; say("LAP!"); spk_beep(1200, 120); }
    g.time_left -= 2;
    int pz = g.pos + PLAYERZ;
    for (int i = 0; i < NCARS; i++) {
        int before = wrapz(car[i].z - pz);
        car[i].z = wrapz(car[i].z + car[i].speed / 50);
        int dz = wrapz(car[i].z - pz); if (dz > NSEG * SEG / 2) dz -= NSEG * SEG;
        int d0 = before > NSEG * SEG / 2 ? before - NSEG * SEG : before;
        if (d0 > 0 && dz <= 0 && g.speed > car[i].speed) g.passes++;               /* overtaken */
        if (dz > -520 && dz < 520 && (g.pxn - car[i].pxn < 95 && g.pxn - car[i].pxn > -95) && sys_ticks > g.crash_until) {
            g.speed = car[i].speed / 2; g.crash_until = sys_ticks + 120; g.crash = 1; g.time_left -= 300; say("CRASH! -3s"); spk_beep(120, 200);
        }
    }
    if ((int)(g.total / (CHECK * SEG)) > (int)g.checks) { g.checks = g.total / (CHECK * SEG); g.time_left += 1500; say("CHECKPOINT +15s"); spk_beep(990, 150); }
    if (g.time_left <= 0) { g.state = S_OVER; g.time_left = 0; int sc = g.total / 100 + g.passes * 25; if (sc > g.best) g.best = sc; spk_beep(300, 400); }
    g.score = g.total / 100 + g.passes * 25;
    g.bgoff += curve16[seg] * spct / 4096;
}
static void tick(Window *w) {
    if (g.state != S_RUN) { g.last = sys_ticks; return; }
    int n = 0;
    while (sys_ticks - g.last >= 2 && n < 6) { step(w); g.last += 2; n++; }
    if (n == 6) g.last = sys_ticks;
}

/* ---------- rendering ---------- */
static struct { int sx1, sy1, w1, sx2, sy2, w2, vis, z1, y1, y2, x1, x2; } sg[DRAW];
static int interp(int a, int b, int part, int whole) { return a + (b - a) * part / whole; }
static void quad(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3, u8 col) {
    int xs[4] = { x0, x1, x2, x3 }, ys[4] = { y0, y1, y2, y3 };
    g3_poly(xs, ys, 4, col, col, 0);
}
static void render(void) {
    int b = (g.pos / SEG) % NSEG, off = g.pos % SEG, hor = VY + 60;
    int camy = CAMH + interp(hy[b], hy[b + 1 > NSEG ? 0 : b + 1], off, SEG), px = g.pxn * RW / 256;
    int shake = (g.crash && sys_ticks < g.crash_until) ? (int)((sys_ticks & 1) ? 3 : -3) : 0;
    g3_view(VX + VW / 2 + shake, hor, 150);
    gfx_rect(VX, VY, VW, hor - VY, C_LBLUE); gfx_rect(VX, VY + 22, VW, hor - VY - 22, C_CYAN);       /* sky */
    gfx_rect(VX, hor, VW, VY + VH - hor, C_GREEN);                                                  /* ground under the far horizon */
    for (int k = 0; k < 7; k++) {                                                                   /* distant mountains, they slide with the curves */
        int cx0 = ((k * 70 - g.bgoff / 3) % 490 + 490) % 490 - 40 + VX;
        int xs[3] = { cx0 - 38, cx0, cx0 + 38 }, ys[3] = { hor, hor - 18 - (k * 7 % 16), hor };
        g3_poly(xs, ys, 3, C_DGRAY, C_LGRAY, k & 1 ? 0 : 1);
    }
    int x16 = 0, dx16 = -(curve16[b] * off / SEG), maxy = VY + VH + 400;
    for (int n = 0; n < DRAW; n++) {                                                                  /* pass 1: project, near to far */
        int s = (b + n) % NSEG, z1 = n * SEG - off, z2 = z1 + SEG, y1 = hy[s] - camy, y2 = hy[(s + 1) % NSEG] - camy;
        int xc1 = (x16 >> 4) - px; x16 += dx16; dx16 += curve16[s]; int xc2 = (x16 >> 4) - px;
        sg[n].z1 = z1; sg[n].y1 = y1; sg[n].y2 = y2; sg[n].x1 = xc1; sg[n].x2 = xc2; sg[n].vis = 0;
        int za = z1 < 24 ? 24 : z1;
        if (z2 <= 24) continue;
        V3 a = { xc1, y1, za }, c = { xc2, y2, z2 };
        int ax, ay, cx, cy;
        if (!g3_project(a, &ax, &ay) || !g3_project(c, &cx, &cy)) continue;
        if (cy >= ay || cy >= maxy) continue;                                                       /* hidden behind a hill crest */
        sg[n].sx1 = ax; sg[n].sy1 = ay; sg[n].w1 = RW * 150 / za; sg[n].sx2 = cx; sg[n].sy2 = cy; sg[n].w2 = RW * 150 / z2;
        sg[n].vis = 1; maxy = ay;
    }
    for (int n = DRAW - 1; n >= 0; n--) {                                                             /* pass 2: draw far to near */
        if (!sg[n].vis) continue;
        int s = (b + n) % NSEG, band = (s / 3) & 1, ya = sg[n].sy2, yb = sg[n].sy1;
        if (ya < VY) ya = VY;
        if (yb > VY + VH - 1) yb = VY + VH - 1;
        if (yb >= ya) gfx_rect(VX, ya, VW, yb - ya + 1, band ? C_GREEN : C_LGREEN);                    /* grass */
        int x1 = sg[n].sx1, y1 = sg[n].sy1, w1 = sg[n].w1, x2 = sg[n].sx2, y2 = sg[n].sy2, w2 = sg[n].w2;
        int r1 = w1 / 9, r2 = w2 / 9;
        quad(x1 - w1 - r1, y1, x1 - w1, y1, x2 - w2, y2, x2 - w2 - r2, y2, band ? C_RED : C_WHITE);       /* rumble strips */
        quad(x1 + w1, y1, x1 + w1 + r1, y1, x2 + w2 + r2, y2, x2 + w2, y2, band ? C_RED : C_WHITE);
        quad(x1 - w1, y1, x1 + w1, y1, x2 + w2, y2, x2 - w2, y2, band ? C_DGRAY : C_BLACK);               /* road */
        if (band) quad(x1 - w1 / 40, y1, x1 + w1 / 40, y1, x2 + w2 / 40, y2, x2 - w2 / 40, y2, C_WHITE);   /* dashed centre line */
        if ((s % 120) == 0) quad(x1 - w1, y1, x1 + w1, y1, x2 + w2, y2, x2 - w2, y2, C_YELLOW);           /* checkpoint line (every 120 segments) */
        if (n < 40 && s % 6 == 0) {                                                                    /* trees beside the road */
            int side = ((s / 6) & 1) ? 1 : -1; V3 tp = { sg[n].x1 + side * (RW * 17 / 10), sg[n].y1, sg[n].z1 + SEG / 2 };
            g3_mesh(&tree_mesh, tp, 0, 0, 0, 256, 0);
        }
        for (int i = 0; i < NCARS; i++) {                                                             /* traffic in this segment */
            if ((car[i].z / SEG) % NSEG != s) continue;
            int frac = car[i].z % SEG;
            V3 cp = { interp(sg[n].x1, sg[n].x2, frac, SEG) + car[i].pxn * RW / 256, interp(sg[n].y1, sg[n].y2, frac, SEG), sg[n].z1 + frac };
            g3_mesh(car_mesh[car[i].mesh], cp, 0, 0, 0, 256, 0);
        }
    }
    int pz = g.pos + PLAYERZ, ps = (pz / SEG) % NSEG, pf = pz % SEG;
    V3 pp = { 0, interp(hy[ps], hy[(ps + 1) % NSEG], pf, SEG) - camy, PLAYERZ };
    int yaw = g.steer * 5 + ((g.crash && sys_ticks < g.crash_until) ? ((sys_ticks & 2) ? 8 : -8) : 0);
    g3_mesh(&car_player, pp, 250, yaw & 255, 0, 256, 0);                                            /* the player's car, seen from behind */
    gfx_frame(0, 0, 304, VH + VY + 1, C_BLACK);
    gfx_rect(0, VY + VH + 1, 304, 166 - VY - VH - 1, C_LGRAY);                                       /* HUD panel (also hides any overdraw) */
}
static void draw(Window *w) {
    (void)w;
    render();
    char b[40], *p;
    p = fmt_str(b, "Speed "); p = fmt_u(p, g.speed / 50); p = fmt_str(p, " km/h  Time "); fmt_u(p, g.time_left / 100); gfx_text_n(4, VY + VH + 3, b, C_BLACK, 37);
    p = fmt_str(b, "Score "); p = fmt_u(p, g.score); p = fmt_str(p, "  Lap "); p = fmt_u(p, g.lap); p = fmt_str(p, "  Best "); fmt_u(p, g.best); gfx_text_n(4, VY + VH + 12, b, C_DGRAY, 37);
    int bar = g.speed * 80 / MAXSPEED; gfx_sunken(214, VY + VH + 3, 86, 12, C_BLACK); gfx_rect(217, VY + VH + 6, bar, 6, bar > 60 ? C_LRED : C_LGREEN);
    if (sys_ticks < g.msgt || g.state != S_RUN) {
        const char *m = g.state == S_OVER ? "GAME OVER - Enter" : g.state == S_PAUSE ? "PAUSED" : g.state == S_READY ? "Press Enter to start" : g.msg;
        int tw = (int)strlen(m) * 8; gfx_rect(152 - tw / 2 - 3, 36, tw + 6, 12, C_BLACK); gfx_text(152 - tw / 2, 38, m, C_YELLOW);
    }
}
static void key(Window *w, int k) {
    if (k == KEY_ESC) win_close(w);
    else if (k == KEY_ENTER || k == ' ') { if (g.state != S_RUN) new_game(); }
    else if (k == 'p' || k == 'P') { if (g.state == S_RUN) g.state = S_PAUSE; else if (g.state == S_PAUSE) { g.state = S_RUN; g.last = sys_ticks; } }
}
static void mouse(Window *w, int t, int x, int y, int b) { (void)w; (void)x; (void)y; (void)b; if (t == MOUSE_DOWN && g.state != S_RUN && g.state != S_PAUSE) new_game(); }
void racer_launch(void) {
    Window *w = win_find(APP_THIRD);
    if (w) { win_focus(w); return; }
    w = win_create("Racer 3D", APP_THIRD, 8, 4, 304, 166, app_mem_kb(sizeof g + sizeof car + sizeof curve16 + sizeof hy));
    if (!w) return;
    build_track();
    memset(&g, 0, sizeof g); g.seed = sys_ticks; g.state = S_READY; g.lap = 1; g.time_left = 6000;
    for (int i = 0; i < NCARS; i++) { car[i].z = 4000 + i * 12000; car[i].pxn = (i % 3 - 1) * 150; car[i].speed = 4000; car[i].mesh = 1 + i % 3; }
    w->draw = draw; w->mouse = mouse; w->key = key; w->tick = tick;
}
TP_APP("Racer 3D", TP_GAMES, racer_launch);
