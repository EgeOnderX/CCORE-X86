/* CCORE v1.0 - gfx3d.c : small fixed-point software 3D renderer (no FPU needed)
 *   - 8.8 fixed point sine table, rotation about X/Y/Z, perspective projection (x*f/z)
 *   - convex polygon filler with 3-level flat shading (dark / dithered / light of one of 9 colour families)
 *   - mesh renderer: back-face culling, directional light, painter's algorithm (far to near)
 * Used by Device Manager's 3D test, the Clock, and the Racer 3D game in Apps/Third-party.                           */
#include "DWM.h"

static const short sin_tab[256] = {
    0, 6, 13, 19, 25, 31, 38, 44, 50, 56, 62, 68, 74, 80, 86, 92,
    98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
    181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
    237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256,
    256, 256, 256, 255, 255, 254, 253, 252, 251, 250, 248, 247, 245, 243, 241, 239,
    237, 234, 231, 229, 226, 223, 220, 216, 213, 209, 206, 202, 198, 194, 190, 185,
    181, 177, 172, 167, 162, 157, 152, 147, 142, 137, 132, 126, 121, 115, 109, 104,
    98, 92, 86, 80, 74, 68, 62, 56, 50, 44, 38, 31, 25, 19, 13, 6,
    0, -6, -13, -19, -25, -31, -38, -44, -50, -56, -62, -68, -74, -80, -86, -92,
    -98, -104, -109, -115, -121, -126, -132, -137, -142, -147, -152, -157, -162, -167, -172, -177,
    -181, -185, -190, -194, -198, -202, -206, -209, -213, -216, -220, -223, -226, -229, -231, -234,
    -237, -239, -241, -243, -245, -247, -248, -250, -251, -252, -253, -254, -255, -255, -256, -256,
    -256, -256, -256, -255, -255, -254, -253, -252, -251, -250, -248, -247, -245, -243, -241, -239,
    -237, -234, -231, -229, -226, -223, -220, -216, -213, -209, -206, -202, -198, -194, -190, -185,
    -181, -177, -172, -167, -162, -157, -152, -147, -142, -137, -132, -126, -121, -115, -109, -104,
    -98, -92, -86, -80, -74, -68, -62, -56, -50, -44, -38, -31, -25, -19, -13, -6,
};
int g3_sin(int a) { return sin_tab[a & 255]; }
int g3_cos(int a) { return sin_tab[(a + 64) & 255]; }
int g3_isqrt(int v) {
    if (v <= 0) return 0;
    int r = 0, bit = 1 << 30;
    while (bit > v) bit >>= 2;
    while (bit) { if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1; bit >>= 2; }
    return r;
}
static int vcx = 160, vcy = 100, vfoc = 200;
#define G3_NEAR 16
void g3_view(int cx, int cy, int focal) { vcx = cx; vcy = cy; vfoc = focal; }
int g3_project(V3 v, int *sx, int *sy) {
    if (v.z < G3_NEAR) return 0;
    *sx = vcx + v.x * vfoc / v.z; *sy = vcy - v.y * vfoc / v.z;
    return 1;
}
V3 g3_rot(V3 v, int ax, int ay, int az) {
    int s, c, t;
    s = g3_sin(ax); c = g3_cos(ax); t = (v.y * c - v.z * s) >> 8; v.z = (v.y * s + v.z * c) >> 8; v.y = t;
    s = g3_sin(ay); c = g3_cos(ay); t = (v.x * c + v.z * s) >> 8; v.z = (-v.x * s + v.z * c) >> 8; v.x = t;
    s = g3_sin(az); c = g3_cos(az); t = (v.x * c - v.y * s) >> 8; v.y = (v.x * s + v.y * c) >> 8; v.x = t;
    return v;
}
void g3_line(int x0, int y0, int x1, int y1, u8 c) {                         /* Bresenham */
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1, sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx - dy;
    if (dx > 4000 || dy > 4000) return;
    for (;;) {
        gfx_pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}
#define G3_MAXH 512
static int xl[G3_MAXH], xr[G3_MAXH];
void g3_poly(const int *xs, const int *ys, int n, u8 dark, u8 light, int shade) {
    if (n < 3 || n > 8) return;
    int ymin = 1 << 30, ymax = -(1 << 30);
    for (int i = 0; i < n; i++) { if (ys[i] < ymin) ymin = ys[i]; if (ys[i] > ymax) ymax = ys[i]; }
    if (ymin < 0) ymin = 0;
    if (ymax >= G3_MAXH) ymax = G3_MAXH - 1;
    if (ymin > ymax) return;
    for (int y = ymin; y <= ymax; y++) { xl[y] = 1 << 30; xr[y] = -(1 << 30); }
    for (int i = 0; i < n; i++) {
        int x0 = xs[i], y0 = ys[i], x1 = xs[(i + 1) % n], y1 = ys[(i + 1) % n];
        if (y0 == y1) { if (y0 >= ymin && y0 <= ymax) { if (x0 < xl[y0]) xl[y0] = x0; if (x1 < xl[y0]) xl[y0] = x1; if (x0 > xr[y0]) xr[y0] = x0; if (x1 > xr[y0]) xr[y0] = x1; } continue; }
        if (y0 > y1) { int t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
        int ya = y0 < ymin ? ymin : y0, yb = y1 > ymax ? ymax : y1;
        for (int y = ya; y <= yb; y++) {
            int x = x0 + (x1 - x0) * (y - y0) / (y1 - y0);
            if (x < xl[y]) xl[y] = x;
            if (x > xr[y]) xr[y] = x;
        }
    }
    for (int y = ymin; y <= ymax; y++) {
        if (xl[y] > xr[y]) continue;
        if (shade == 1) for (int x = xl[y]; x <= xr[y]; x++) gfx_pixel(x, y, ((x + y) & 1) ? dark : light);
        else gfx_hline(xl[y], y, xr[y] - xl[y] + 1, shade >= 2 ? light : dark);
    }
}
static const u8 fam_dark[G3_FAMS]  = { C_RED,  C_GREEN,  C_BLUE,  C_CYAN,  C_MAGENTA,  C_BROWN,  C_DGRAY, C_LGRAY, C_BLACK };
static const u8 fam_light[G3_FAMS] = { C_LRED, C_LGREEN, C_LBLUE, C_LCYAN, C_LMAGENTA, C_YELLOW, C_LGRAY, C_WHITE, C_DGRAY };
#define G3_MAXV 40
#define G3_MAXF 32
int g3_mesh(const G3Mesh *m, V3 pos, int ax, int ay, int az, int scale, int flags) {
    static V3 tv[G3_MAXV]; static int sx[G3_MAXV], sy[G3_MAXV], ok[G3_MAXV];
    static struct { int key, f, shade; } vis[G3_MAXF];
    if (m->nv > G3_MAXV || m->nf > G3_MAXF) return 0;
    for (int i = 0; i < m->nv; i++) {
        V3 v = m->v[i]; v.x = v.x * scale >> 8; v.y = v.y * scale >> 8; v.z = v.z * scale >> 8;
        v = g3_rot(v, ax, ay, az); v.x += pos.x; v.y += pos.y; v.z += pos.z;
        tv[i] = v; ok[i] = g3_project(v, &sx[i], &sy[i]);
    }
    int nv = 0;
    for (int f = 0; f < m->nf; f++) {
        const G3Face *fc = &m->f[f]; int good = 1, zs = 0;
        for (int k = 0; k < fc->n; k++) { if (!ok[fc->i[k]]) good = 0; zs += tv[fc->i[k]].z; }
        if (!good) continue;
        V3 a = tv[fc->i[0]], b = tv[fc->i[1]], c = tv[fc->i[2]];
        int ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, wx = c.x - a.x, wy = c.y - a.y, wz = c.z - a.z;
        int nx = uy * wz - uz * wy, ny = uz * wx - ux * wz, nz = ux * wy - uy * wx;
        int facing = nx * a.x + ny * a.y + nz * a.z;                  /* < 0: the face looks at the camera at the origin */
        while (((nx < 0 ? -nx : nx) | (ny < 0 ? -ny : ny) | (nz < 0 ? -nz : nz)) > 8000) { nx >>= 1; ny >>= 1; nz >>= 1; facing >>= 1; }
        if (facing >= 0 && !(flags & G3_NOCULL)) continue;
        int mag = g3_isqrt(nx * nx + ny * ny + nz * nz); if (!mag) continue;
        int sgn = facing < 0 ? 1 : -1;
        int nl = sgn * (-nx + 2 * ny - 2 * nz) * 256 / (3 * mag);          /* light comes from upper-left-front */
        int shade = nl > 90 ? 2 : nl > -40 ? 1 : 0;
        int key = zs / fc->n, p = nv++;
        while (p > 0 && vis[p - 1].key < key) { vis[p] = vis[p - 1]; p--; }   /* far faces first */
        vis[p].key = key; vis[p].f = f; vis[p].shade = shade;
    }
    for (int q = 0; q < nv; q++) {
        const G3Face *fc = &m->f[vis[q].f]; int xs[4], ys[4];
        for (int k = 0; k < fc->n; k++) { xs[k] = sx[fc->i[k]]; ys[k] = sy[fc->i[k]]; }
        if (flags & G3_WIRE) { for (int k = 0; k < fc->n; k++) g3_line(xs[k], ys[k], xs[(k + 1) % fc->n], ys[(k + 1) % fc->n], fam_light[fc->fam]); }
        else g3_poly(xs, ys, fc->n, fam_dark[fc->fam], fam_light[fc->fam], vis[q].shade);
    }
    return nv;
}

/* ---- built-in test meshes (windings verified: outward normals) ---- */
static const V3 cube_v[] = { {-50,-50,-50}, {50,-50,-50}, {50,50,-50}, {-50,50,-50}, {-50,-50,50}, {50,-50,50}, {50,50,50}, {-50,50,50} };
static const G3Face cube_f[] = {
    {4,{3,2,1,0},G3_RED},
    {4,{6,7,4,5},G3_GREEN},
    {4,{7,3,0,4},G3_BLUE},
    {4,{2,6,5,1},G3_YELLOW},
    {4,{7,6,2,3},G3_CYAN},
    {4,{0,1,5,4},G3_MAGENTA} };
const G3Mesh g3_cube = { 8, cube_v, 6, cube_f };
static const V3 pyramid_v[] = { {-50,-40,-50}, {50,-40,-50}, {50,-40,50}, {-50,-40,50}, {0,60,0} };
static const G3Face pyramid_f[] = {
    {4,{0,1,2,3},G3_GRAY},
    {3,{4,1,0,0},G3_RED},
    {3,{4,2,1,0},G3_GREEN},
    {3,{4,3,2,0},G3_BLUE},
    {3,{4,0,3,0},G3_YELLOW} };
const G3Mesh g3_pyramid = { 5, pyramid_v, 5, pyramid_f };
static const V3 octa_v[] = { {-60,0,0}, {60,0,0}, {0,-60,0}, {0,60,0}, {0,0,-60}, {0,0,60} };
static const G3Face octa_f[] = {
    {3,{4,0,3,0},G3_RED},
    {3,{1,4,3,0},G3_GREEN},
    {3,{5,1,3,0},G3_BLUE},
    {3,{0,5,3,0},G3_YELLOW},
    {3,{0,4,2,0},G3_CYAN},
    {3,{4,1,2,0},G3_MAGENTA},
    {3,{1,5,2,0},G3_WHITE},
    {3,{5,0,2,0},G3_GRAY} };
const G3Mesh g3_octa = { 6, octa_v, 8, octa_f };
