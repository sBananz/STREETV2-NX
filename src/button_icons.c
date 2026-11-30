/*
 * button_icons.c -- Nintendo Switch button prompts (NBASV2NX_BUTTON_ICONS,
 * default 1 on the Switch; 0 = the Xbox icons).
 *
 * NBA Street Vol. 2 draws every button prompt from one 256x128 8-bit
 * palettised atlas (SHPX type 0x7B, swizzled, 256-entry BGRA palette): shape
 * "0000" of the SHPX at 0x24800 in fe\xacommon.bin (PAL disc). It holds the
 * Xbox A / B / X / Y, Black / White, Back / Start, the triggers (small square
 * "L" / "R" tiles), the thumbsticks (large grey "L" / "R" caps, also in the
 * "PRESS L / R" click prompts), and the D-pad and arrow icons, which stay.
 * No other file carries it. Shape "0001" beside it, the controller picture,
 * becomes a Pro Controller (below).
 *
 * Each button icon is redrawn as the Switch button that presses it -- the
 * same drawing as SSX3NX (C:\SSX3-recomp src/button_icons.c): strokes, no
 * image data, dark round face buttons, rounded shoulder buttons, white
 * letters. The labels follow this port's controls:
 *   face buttons   NBASV2NX_PS2_CONTROLS=1: by label (A B X Y).
 *                  Otherwise the pad is by position (Xbox A = Switch B, B = A,
 *                  X = Y, Y = X), but the menus exchange A and B
 *                  (NBASV2NX_MENU_AB, main.c), so the A / B icons -- which
 *                  the menus use for confirm / back -- read A / B; X / Y read
 *                  Y / X. One atlas serves every screen, so the Offense /
 *                  Controls screen (Offense / Defense) would then show A / B
 *                  the menus' way (A = pass); it swaps its own A / B icons
 *                  instead (nbasv2_overrides.c sub_000C8860, the screen's
 *                  code only; NBASV2NX_CONTROLS_AB=0 off), so there A =
 *                  shoot / block as in a match. Not doable in fe\xlay_fe.bin:
 *                  the icons' buttons are chosen at run time (PORTING_PLAN.md).
 *                  NBASV2NX_ICONS_MENU_AB=0 = by position everywhere (B A Y
 *                  X, menu prompts B / A; no Controls swap). With
 *                  NBASV2NX_MENU_AB=0: B A Y X.
 *   triggers       L, R with NBASV2NX_SHOULDER_TURBO (the default: L / R / ZL /
 *                  ZR all press them, and L / R are the shoulders the prompts
 *                  name -- the Gamebreaker reads L + R + shoot); ZL, ZR
 *                  without it (2026-11-30)
 *   thumbsticks    a stick cap with L / R (the Switch's own stick prompt)
 *   Black, White   L+R (shoulder turbo: any two of L/R/ZL/ZR), else L, R
 *   Back, Start    -, +
 *
 * The atlas stays 8-bit: palette entries no longer used outside the repainted
 * icons (the green A, red B, ... colours) are reassigned to the grey levels
 * the new icons need (k-means over grey x alpha); every other pixel and entry
 * is unchanged. The disc is never written: a patched copy of xacommon.bin is
 * written to <system dir>/override/ at start and the game's open of
 * fe\xacommon.bin is redirected to it (main.c). A file whose atlas does not
 * match the PAL disc's (checksum) is left alone.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

#define AW 256
#define AH 128
#define SHPX_AT    0x24800u
#define ATLAS_AT   0x24870u              /* the shape: 16-byte header, pixels */
#define PAL_AT     (ATLAS_AT + 0x8040u)  /* the 0x2A palette attachment */
#define ATLAS_FNV  0xA62C7673u           /* pixels + palette, PAL disc */

/* ── Drawing (after SSX3NX button_icons.c) ─────────────────────────────── */

typedef struct { float x0, y0, x1, y1; } Seg;
#define MAXSEG 40
typedef struct { Seg s[MAXSEG]; int n; float aspect; } Glyph;

static void g_line(Glyph *g, float x0, float y0, float x1, float y1)
{
    if (g->n < MAXSEG) {
        Seg *s = &g->s[g->n++];
        s->x0 = x0; s->y0 = y0; s->x1 = x1; s->y1 = y1;
    }
}

static void g_bowl(Glyph *g, float x, float cy, float r, float xr)
{
    int i, n = 10;
    float px, py = cy - r;
    g_line(g, x, cy - r, xr, cy - r);
    px = xr;
    for (i = 1; i <= n; i++) {
        float a = -1.5707963f + 3.1415927f * i / n;
        float qx = xr + r * cosf(a), qy = cy + r * sinf(a);
        g_line(g, px, py, qx, qy);
        px = qx; py = qy;
    }
    g_line(g, px, py, x, cy + r);
}

static void glyph_make(Glyph *g, char c)
{
    memset(g, 0, sizeof *g);
    g->aspect = 0.78f;
    switch (c) {
    case 'A':
        g_line(g, 0.0f, 1.0f, 0.5f, 0.0f);
        g_line(g, 0.5f, 0.0f, 1.0f, 1.0f);
        g_line(g, 0.2f, 0.66f, 0.8f, 0.66f);
        g->aspect = 0.86f;
        break;
    case 'B':
        g_line(g, 0.0f, 0.0f, 0.0f, 1.0f);
        g_bowl(g, 0.0f, 0.235f, 0.235f, 0.58f);
        g_bowl(g, 0.0f, 0.74f, 0.26f, 0.64f);
        break;
    case 'X':
        g_line(g, 0.0f, 0.0f, 1.0f, 1.0f);
        g_line(g, 1.0f, 0.0f, 0.0f, 1.0f);
        g->aspect = 0.84f;
        break;
    case 'Y':
        g_line(g, 0.0f, 0.0f, 0.5f, 0.52f);
        g_line(g, 1.0f, 0.0f, 0.5f, 0.52f);
        g_line(g, 0.5f, 0.52f, 0.5f, 1.0f);
        g->aspect = 0.86f;
        break;
    case 'L':
        g_line(g, 0.0f, 0.0f, 0.0f, 1.0f);
        g_line(g, 0.0f, 1.0f, 0.95f, 1.0f);
        g->aspect = 0.66f;
        break;
    case 'R':
        g_line(g, 0.0f, 0.0f, 0.0f, 1.0f);
        g_bowl(g, 0.0f, 0.26f, 0.26f, 0.6f);
        g_line(g, 0.45f, 0.52f, 1.0f, 1.0f);
        break;
    case 'Z':
        g_line(g, 0.0f, 0.0f, 1.0f, 0.0f);
        g_line(g, 1.0f, 0.0f, 0.0f, 1.0f);
        g_line(g, 0.0f, 1.0f, 1.0f, 1.0f);
        break;
    case '+':
        g_line(g, 0.5f, 0.0f, 0.5f, 1.0f);
        g_line(g, 0.0f, 0.5f, 1.0f, 0.5f);
        g->aspect = 1.0f;
        break;
    case '-':
        g_line(g, 0.0f, 0.5f, 1.0f, 0.5f);
        g->aspect = 1.0f;
        break;
    }
}

static float seg_dist(float px, float py, const Seg *s)
{
    float dx = s->x1 - s->x0, dy = s->y1 - s->y0;
    float l2 = dx * dx + dy * dy, t = 0.0f;
    if (l2 > 0.0f) {
        t = ((px - s->x0) * dx + (py - s->y0) * dy) / l2;
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    }
    dx = s->x0 + t * dx - px;
    dy = s->y0 + t * dy - py;
    return sqrtf(dx * dx + dy * dy);
}

#define MAXGLYPH 3
typedef struct {
    Glyph g[MAXGLYPH];
    float gx[MAXGLYPH], gy[MAXGLYPH], gw[MAXGLYPH], gh[MAXGLYPH];
    int n;
    float stroke;
} Text;

/* A '+' between letters ("L+R") is drawn smaller, centred on the line. */
static void text_make(Text *t, const char *s, float cx, float cy, float h, float stroke)
{
    float w = 0.0f, gap = h * 0.16f, x;
    int i;
    memset(t, 0, sizeof *t);
    t->n = (int)strlen(s) > MAXGLYPH ? MAXGLYPH : (int)strlen(s);
    t->stroke = stroke;
    for (i = 0; i < t->n; i++) {
        int small = s[i] == '+' && t->n > 1;
        glyph_make(&t->g[i], s[i]);
        t->gh[i] = small ? h * 0.62f : h;
        t->gy[i] = cy - t->gh[i] * 0.5f;
        t->gw[i] = t->gh[i] * t->g[i].aspect;
        w += t->gw[i] + (i ? gap : 0.0f);
    }
    x = cx - w * 0.5f;
    for (i = 0; i < t->n; i++) {
        t->gx[i] = x;
        x += t->gw[i] + gap;
    }
}

static int text_hit(const Text *t, float px, float py)
{
    int i, k;
    float half = t->stroke * 0.5f;
    for (i = 0; i < t->n; i++) {
        float ix = t->gx[i] + half, iy = t->gy[i] + half;
        float iw = t->gw[i] - t->stroke, ih = t->gh[i] - t->stroke;
        if (iw < 0.01f) iw = 0.01f;
        if (ih < 0.01f) ih = 0.01f;
        for (k = 0; k < t->g[i].n; k++) {
            const Seg *s = &t->g[i].s[k];
            Seg p = { ix + s->x0 * iw, iy + s->y0 * ih, ix + s->x1 * iw, iy + s->y1 * ih };
            if (seg_dist(px, py, &p) <= half)
                return 1;
        }
    }
    return 0;
}

enum { SHAPE_CIRCLE, SHAPE_PILL, SHAPE_STICK };

typedef struct {
    int x0, y0, x1, y1;                 /* the original icon's box, inclusive */
    int shape;
    const char *label;                  /* set at run time */
} Icon;

static float shape_sd(const Icon *ic, float px, float py)
{
    float cx = (ic->x0 + ic->x1 + 1) * 0.5f, cy = (ic->y0 + ic->y1 + 1) * 0.5f;
    float hw = (ic->x1 - ic->x0 + 1) * 0.5f, hh = (ic->y1 - ic->y0 + 1) * 0.5f;
    if (ic->shape == SHAPE_CIRCLE || ic->shape == SHAPE_STICK) {
        float r = hw < hh ? hw : hh;
        return sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy)) - r;
    } else {
        float rr = (hw < hh ? hw : hh) * 0.55f;
        float qx = fabsf(px - cx) - (hw - rr), qy = fabsf(py - cy) - (hh * 0.86f - rr);
        float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
        float in = qx > qy ? qx : qy;
        return sqrtf(ox * ox + oy * oy) + (in < 0 ? in : 0) - rr;
    }
}

/* Draw one icon into rgba (AW x AH, R,G,B,A) over the box bx0..bx1, by0..by1. */
static void icon_draw(uint8_t *rgba, const Icon *ic, int bx0, int by0, int bx1, int by1)
{
    const int SS = 4;
    float w = (float)(ic->x1 - ic->x0 + 1), h = (float)(ic->y1 - ic->y0 + 1);
    float m = w < h ? w : h;
    int len = (int)strlen(ic->label);
    float th = ic->shape == SHAPE_PILL ? h * 0.86f * (len > 2 ? 0.46f : len > 1 ? 0.56f : 0.66f)
              : ic->shape == SHAPE_STICK ? m * 0.40f   /* inside the cap */
                                       : m * (len > 2 ? 0.34f : len > 1 ? 0.40f : 0.52f);
    float stroke = th * (m < 20.0f ? 0.25f : 0.21f);
    float rim = m < 20.0f ? 1.1f : 1.6f;
    Text t;
    int x, y;
    if (stroke < 1.6f) stroke = 1.6f;
    if (len > 2 && stroke > th * 0.24f) stroke = th * 0.24f > 1.4f ? th * 0.24f : 1.4f;
    text_make(&t, ic->label, (ic->x0 + ic->x1 + 1) * 0.5f, (ic->y0 + ic->y1 + 1) * 0.5f, th, stroke);
    for (y = by0; y <= by1; y++)
        for (x = bx0; x <= bx1; x++) {
            float g = 0, a = 0;
            int sx, sy;
            for (sy = 0; sy < SS; sy++)
                for (sx = 0; sx < SS; sx++) {
                    float px = x + (sx + 0.5f) / SS, py = y + (sy + 0.5f) / SS;
                    float d = shape_sd(ic, px, py), c;
                    if (d > 0.0f)
                        continue;
                    if (text_hit(&t, px, py))
                        c = 250.0f;
                    else if (d > -rim)
                        c = 118.0f;                         /* light rim */
                    else if (ic->shape == SHAPE_STICK && fabsf(d + m * 0.17f) < 0.75f)
                        c = 150.0f;                         /* the cap's edge: a stick */
                    else if (ic->shape == SHAPE_STICK && d < -m * 0.17f)
                        c = 58.0f - 30.0f * ((py - ic->y0) / h);   /* the cap, a shade lighter */
                    else
                        c = 74.0f - 34.0f * ((py - ic->y0) / h);   /* dark body */
                    if (ic->shape == SHAPE_STICK && c < 100.0f && d > -m * 0.17f && d <= -rim)
                        c = 22.0f;                          /* the well around the cap */
                    g += c; a += 1.0f;
                }
            {
                uint8_t *o = rgba + ((size_t)y * AW + x) * 4;
                uint8_t v = a > 0 ? (uint8_t)(g / a + 0.5f) : 0;
                o[0] = o[1] = o[2] = v;
                o[3] = (uint8_t)(255.0f * a / (SS * SS) + 0.5f);
            }
        }
}

/* ── The atlas ─────────────────────────────────────────────────────────── */

/* The icons' boxes (measured from the PAL disc's atlas: opaque components;
 * the atlas's own sprite table, the 0x7C attachment, has the same 19 rects).
 * The large grey "L" / "R" circles are the thumbsticks' caps, not the
 * triggers -- "Move" on the controls screen is the left one, and "PRESS L /
 * R" is a stick click; drawn as ZL / ZR they read wrong (thirty-first boot).
 * Only the small square L / R tiles are the triggers. */
enum { I_A, I_Y, I_LS, I_RS, I_B, I_X, I_LB, I_RB, I_BACK, I_START,
       I_LP, I_RP, I_WHITE, I_BLACK, I_COUNT };
static Icon s_icons[I_COUNT] = {
    [I_A]     = {   3,   3,  28,  28, SHAPE_CIRCLE, 0 },
    [I_Y]     = {  35,   3,  60,  28, SHAPE_CIRCLE, 0 },
    [I_LS]    = {  68,   4,  90,  27, SHAPE_PILL,   0 },  /* left trigger */
    [I_RS]    = { 100,   4, 122,  27, SHAPE_PILL,   0 },  /* right trigger */
    [I_B]     = {   3,  35,  28,  59, SHAPE_CIRCLE, 0 },
    [I_X]     = {  35,  35,  60,  59, SHAPE_CIRCLE, 0 },
    [I_LB]    = { 132,  37, 162,  66, SHAPE_STICK,  0 },  /* left stick */
    [I_RB]    = { 171,  37, 201,  66, SHAPE_STICK,  0 },  /* right stick */
    [I_BACK]  = {   6,  63,  25,  81, SHAPE_CIRCLE, 0 },
    [I_START] = {  37,  62,  59,  82, SHAPE_CIRCLE, 0 },
    [I_LP]    = { 132,  82, 162, 111, SHAPE_STICK,  0 },  /* "PRESS" left stick */
    [I_RP]    = { 213,  82, 243, 111, SHAPE_STICK,  0 },  /* "PRESS" right stick */
    [I_WHITE] = {   3,  99,  28, 124, SHAPE_PILL,   0 },
    [I_BLACK] = {  35,  99,  60, 124, SHAPE_PILL,   0 },
};

/* 1 when the sheet was written with the menus' A / B reading (A icon = A):
 * the Controls screen then swaps its A / B icons (nbasv2_overrides.c,
 * sub_000C8860) so they follow the pad by position like a match. Set once at
 * start, before the game runs. */
int nbasv2_icons_controls_ab_swap;
static int s_menu_ab;

static int env_is(const char *name, char v, int dflt)
{
    const char *e = getenv(name);
    return e && *e ? e[0] == v : dflt;
}

static void labels_set(void)
{
    int ps2 = env_is("NBASV2NX_PS2_CONTROLS", '1', 0);
    /* The menus' reading unless asked for by position (see the top). */
    int menu_ab = !ps2 && !env_is("NBASV2NX_MENU_AB", '0', 0)
                  && !env_is("NBASV2NX_ICONS_MENU_AB", '0', 0);
    int turbo = !env_is("NBASV2NX_SHOULDER_TURBO", '0', 0);
    s_menu_ab = menu_ab;
    s_icons[I_A].label = ps2 || menu_ab ? "A" : "B";
    s_icons[I_B].label = ps2 || menu_ab ? "B" : "A";
    s_icons[I_X].label = ps2 ? "X" : "Y";
    s_icons[I_Y].label = ps2 ? "Y" : "X";
    s_icons[I_LS].label = turbo ? "L" : "ZL";   /* triggers (see the top) */
    s_icons[I_RS].label = turbo ? "R" : "ZR";
    s_icons[I_LB].label = s_icons[I_LP].label = "L";      /* sticks: L / R on the cap */
    s_icons[I_RB].label = s_icons[I_RP].label = "R";
    s_icons[I_BLACK].label = turbo ? "L+R" : "L";
    s_icons[I_WHITE].label = turbo ? "L+R" : "R";
    s_icons[I_BACK].label = "-";
    s_icons[I_START].label = "+";
}

static uint32_t swz(uint32_t x, uint32_t y)
{
    uint32_t o = 0, bit = 0, mw = AW, mh = AH, sx = 0, sy = 0;
    while (mw > 1 || mh > 1) {
        if (mw > 1) { o |= ((x >> sx) & 1u) << bit; bit++; sx++; mw >>= 1; }
        if (mh > 1) { o |= ((y >> sy) & 1u) << bit; bit++; sy++; mh >>= 1; }
    }
    return o;
}

/* Repaint the atlas inside the file image b (len bytes). 1 if patched. */
int nbasv2_icons_patch(uint8_t *b, size_t len)
{
    static uint8_t idx[AH][AW], mask[AH][AW], rgba[AW * AH * 4];
    uint8_t *pix, *pal;
    int keep[256] = {0}, freelist[256], nfree = 0, i, x, y, k;
    uint32_t h = 0x811C9DC5u;
    float cg[256], ca[256];

    if (len < PAL_AT + 16 + 1024 || memcmp(b + SHPX_AT, "SHPX", 4) || b[ATLAS_AT] != 0x7B
        || b[PAL_AT] != 0x2A)
        return 0;
    pix = b + ATLAS_AT + 16;
    pal = b + PAL_AT + 16;                          /* B, G, R, A */
    for (i = 0; i < AW * AH; i++) h = (h ^ pix[i]) * 0x01000193u;
    for (i = 0; i < 1024; i++) h = (h ^ pal[i]) * 0x01000193u;
    if (h != ATLAS_FNV)
        return 0;

    labels_set();
    for (y = 0; y < AH; y++)
        for (x = 0; x < AW; x++)
            idx[y][x] = pix[swz(x, y)];
    memset(mask, 0, sizeof mask);
    memset(rgba, 0, sizeof rgba);
    for (k = 0; k < I_COUNT; k++) {
        const Icon *ic = &s_icons[k];
        int bx0 = ic->x0 - 2, by0 = ic->y0 - 2, bx1 = ic->x1 + 2, by1 = ic->y1 + 2;
        bx0 = bx0 < 0 ? 0 : bx0; by0 = by0 < 0 ? 0 : by0;
        bx1 = bx1 > AW - 1 ? AW - 1 : bx1; by1 = by1 > AH - 1 ? AH - 1 : by1;
        icon_draw(rgba, ic, bx0, by0, bx1, by1);
        for (y = by0; y <= by1; y++)
            for (x = bx0; x <= bx1; x++)
                mask[y][x] = 1;
    }

    /* Entries still used by the rest of the atlas keep their colour. */
    keep[0] = 1;                                    /* transparent */
    for (y = 0; y < AH; y++)
        for (x = 0; x < AW; x++)
            if (!mask[y][x])
                keep[idx[y][x]] = 1;
    for (i = 0; i < 256; i++)
        if (!keep[i])
            freelist[nfree++] = i;
    if (pal[3] != 0 || nfree < 8)
        return 0;

    /* k-means over the new pixels' (grey, alpha), one cluster per free entry. */
    {
        static float sg[256], sa[256], sn[256];
        int it, kk = nfree;
        for (k = 0; k < kk; k++) {                  /* seeds over the range */
            cg[k] = 30.0f + 225.0f * (float)(k % 8) / 7.0f;
            ca[k] = 255.0f * (float)(k / 8 + 1) / (float)((kk + 7) / 8);
        }
        for (it = 0; it < 12; it++) {
            memset(sg, 0, sizeof sg); memset(sa, 0, sizeof sa); memset(sn, 0, sizeof sn);
            for (i = 0; i < AW * AH; i++) {
                const uint8_t *p = rgba + (size_t)i * 4;
                float best = 1e30f; int bk = 0;
                if (!mask[i / AW][i % AW] || p[3] == 0) continue;
                for (k = 0; k < kk; k++) {
                    float dg = (p[0] - cg[k]) * (p[3] / 255.0f), da = p[3] - ca[k];
                    float d = dg * dg + da * da;
                    if (d < best) { best = d; bk = k; }
                }
                sg[bk] += p[0]; sa[bk] += p[3]; sn[bk] += 1.0f;
            }
            for (k = 0; k < kk; k++)
                if (sn[k] > 0) { cg[k] = sg[k] / sn[k]; ca[k] = sa[k] / sn[k]; }
        }
        for (k = 0; k < kk; k++) {
            uint8_t *e = pal + freelist[k] * 4;
            e[0] = e[1] = e[2] = (uint8_t)(cg[k] + 0.5f);
            e[3] = (uint8_t)(ca[k] + 0.5f);
        }
    }

    /* Map the repainted pixels to the nearest entry (all of them). */
    for (y = 0; y < AH; y++)
        for (x = 0; x < AW; x++) {
            const uint8_t *p = rgba + ((size_t)y * AW + x) * 4;
            float best = 1e30f; int bk = 0;
            if (!mask[y][x]) continue;
            if (p[3] == 0) { idx[y][x] = 0; continue; }
            for (i = 0; i < 256; i++) {
                const uint8_t *e = pal + i * 4;
                float fa = p[3] / 255.0f, fe = e[3] / 255.0f;
                float dr = p[0] * fa - e[2] * fe, dg = p[1] * fa - e[1] * fe,
                      db = p[2] * fa - e[0] * fe, da = (float)p[3] - e[3];
                float d = dr * dr + dg * dg + db * db + da * da;
                if (d < best) { best = d; bk = i; }
            }
            idx[y][x] = (uint8_t)bk;
        }
    for (y = 0; y < AH; y++)
        for (x = 0; x < AW; x++)
            pix[swz(x, y)] = idx[y][x];
    return 1;
}

/* ── The controller picture (the controls screen) ─────────────────────────
 *
 * Shape "0001" of the same SHPX: the Xbox controller "S", a 3/4 view, 256x256
 * 8-bit (its own palette; sprite rect 26..215 x 34..215). It becomes a Pro
 * Controller from a picture (assets/pro_controller.png, built in; or
 * icons/pro_controller.png beside the .nro, any size with that framing).
 *
 * The screen's callout lines live in the frontend layout (fe\xlay_fe.bin, no
 * names, not decoded) and point at fixed places in this picture. So the
 * picture is warped to them instead (a thin-plate spline): each part the
 * callouts can name lands where the Xbox one was --
 *   left stick, D-pad, right stick      on the Xbox ones
 *   X Y A B                             on the Xbox Y X B A: the face buttons
 *                                       by position, as the pad reads them
 *                                       (an upright diamond within ~5 texels
 *                                       of each Xbox button: the Xbox diamond
 *                                       is rotated, and following it bent the
 *                                       letters)
 *   ZL / ZR                             the top edge (the Xbox triggers are
 *                                       out of sight behind it)
 * plus the grips and sides, so it fills the sprite rect like the old one.
 * Black / White and Back / Start have no Pro Controller counterpart where the
 * Xbox has them; their callouts (if any) point at the body. */

/* Source points: pro_controller.png at 880 x 656. Destination: atlas texels. */
static const float k_pro_cp[][4] = {
    {  79,  67, 235, 222 },     /* left stick */
    {  91, 102, 323, 316 },     /* D-pad */
    { 142, 111, 515, 316 },     /* right stick */
    { 180,  69, 617, 177 },     /* X (on the Xbox Y) */
    { 165,  84, 566, 222 },     /* Y (on the Xbox X) */
    { 195,  84, 670, 222 },     /* A (on the Xbox B) */
    { 180,  99, 617, 267 },     /* B (on the Xbox A) */
    {  80,  42, 255,  45 },     /* ZL */
    { 182,  42, 625,  45 },     /* ZR */
    {  48, 168, 195, 505 },     /* left grip */
    { 184, 207, 690, 505 },     /* right grip */
    {  33, 120, 100, 300 },     /* left side */
    { 212, 125, 783, 300 },     /* right side */
};
#define PRO_N ((int)(sizeof k_pro_cp / sizeof k_pro_cp[0]))
#define PRO_AT     0x2CFF0u             /* shape 0001 */
#define PRO_PAL_AT (PRO_AT + 0x10040u)
#define PRO_FNV    0xEBCBFB43u
#define PRO_X0 26
#define PRO_Y0 34
#define PRO_X1 215
#define PRO_Y1 215

static float tps_u(float r2) { return r2 > 0.0f ? 0.5f * r2 * logf(r2) : 0.0f; }

/* Solve n x n (row-major, augmented with one column) by Gauss-Jordan. */
static int solve(double *m, int n)
{
    int c, r, k;
    for (c = 0; c < n; c++) {
        int p = c;
        for (r = c + 1; r < n; r++)
            if (fabs(m[r * (n + 1) + c]) > fabs(m[p * (n + 1) + c])) p = r;
        if (fabs(m[p * (n + 1) + c]) < 1e-12) return 0;
        if (p != c)
            for (k = 0; k <= n; k++) {
                double t = m[c * (n + 1) + k]; m[c * (n + 1) + k] = m[p * (n + 1) + k]; m[p * (n + 1) + k] = t;
            }
        for (r = 0; r < n; r++)
            if (r != c) {
                double f = m[r * (n + 1) + c] / m[c * (n + 1) + c];
                for (k = c; k <= n; k++) m[r * (n + 1) + k] -= f * m[c * (n + 1) + k];
            }
    }
    for (r = 0; r < n; r++) m[r * (n + 1) + n] /= m[r * (n + 1) + r];
    return 1;
}

static int median_split(float (*px)[4], int *idx, int lo, int hi, int depth_left, float (*pal)[4], int *np);
static int quantize_into(uint8_t *pix, uint8_t *dpal, const uint8_t *out, int W);

/* Repaint the controller picture from rgba (w x h, R,G,B,A, straight alpha).
 * 1 if patched. */
int nbasv2_pro_patch(uint8_t *b, size_t len, const uint8_t *src, int w, int h)
{
    enum { N = PRO_N + 3 };
    static double mx[N * (N + 1)], my[N * (N + 1)];
    static uint8_t out[256 * 256 * 4];
    float sx = (float)w / 880.0f, sy = (float)h / 656.0f;
    uint8_t *pix, *dpal;
    uint32_t hsh = 0x811C9DC5u;
    int i, j, x, y;

    if (len < PRO_PAL_AT + 16 + 1024 || b[PRO_AT] != 0x7B || b[PRO_PAL_AT] != 0x2A || !src || w < 64 || h < 64)
        return 0;
    pix = b + PRO_AT + 16;
    dpal = b + PRO_PAL_AT + 16;
    for (i = 0; i < 65536; i++) hsh = (hsh ^ pix[i]) * 0x01000193u;
    for (i = 0; i < 1024; i++) hsh = (hsh ^ dpal[i]) * 0x01000193u;
    if (hsh != PRO_FNV)
        return 0;

    /* The spline from atlas texels to picture pixels. */
    memset(mx, 0, sizeof mx); memset(my, 0, sizeof my);
    for (i = 0; i < PRO_N; i++) {
        for (j = 0; j < PRO_N; j++) {
            float dx = k_pro_cp[i][0] - k_pro_cp[j][0], dy = k_pro_cp[i][1] - k_pro_cp[j][1];
            mx[i * (N + 1) + j] = my[i * (N + 1) + j] = tps_u(dx * dx + dy * dy);
        }
        mx[i * (N + 1) + PRO_N] = my[i * (N + 1) + PRO_N] = 1;
        mx[i * (N + 1) + PRO_N + 1] = my[i * (N + 1) + PRO_N + 1] = k_pro_cp[i][0];
        mx[i * (N + 1) + PRO_N + 2] = my[i * (N + 1) + PRO_N + 2] = k_pro_cp[i][1];
        mx[(PRO_N) * (N + 1) + i] = my[(PRO_N) * (N + 1) + i] = 1;
        mx[(PRO_N + 1) * (N + 1) + i] = my[(PRO_N + 1) * (N + 1) + i] = k_pro_cp[i][0];
        mx[(PRO_N + 2) * (N + 1) + i] = my[(PRO_N + 2) * (N + 1) + i] = k_pro_cp[i][1];
        mx[i * (N + 1) + N] = k_pro_cp[i][2] * sx;
        my[i * (N + 1) + N] = k_pro_cp[i][3] * sy;
    }
    if (!solve(mx, N) || !solve(my, N))
        return 0;

    /* Warp: 4 x 4 bilinear samples a texel, colour weighted by alpha. */
    memset(out, 0, sizeof out);
    for (y = PRO_Y0; y <= PRO_Y1; y++)
        for (x = PRO_X0; x <= PRO_X1; x++) {
            float acc[4] = { 0, 0, 0, 0 };
            int ssx, ssy, k;
            for (ssy = 0; ssy < 4; ssy++)
                for (ssx = 0; ssx < 4; ssx++) {
                    float fx = x + (ssx + 0.5f) / 4, fy = y + (ssy + 0.5f) / 4, u, v, fu, fv;
                    double su = mx[PRO_N * (N + 1) + N] + mx[(PRO_N + 1) * (N + 1) + N] * fx
                              + mx[(PRO_N + 2) * (N + 1) + N] * fy;
                    double sv = my[PRO_N * (N + 1) + N] + my[(PRO_N + 1) * (N + 1) + N] * fx
                              + my[(PRO_N + 2) * (N + 1) + N] * fy;
                    int iu, iv, c;
                    for (k = 0; k < PRO_N; k++) {
                        float dx = fx - k_pro_cp[k][0], dy = fy - k_pro_cp[k][1];
                        float uu = tps_u(dx * dx + dy * dy);
                        su += mx[k * (N + 1) + N] * uu;
                        sv += my[k * (N + 1) + N] * uu;
                    }
                    u = (float)su - 0.5f; v = (float)sv - 0.5f;
                    iu = (int)floorf(u); iv = (int)floorf(v); fu = u - iu; fv = v - iv;
                    for (c = 0; c < 4; c++) {
                        int qx = iu + (c & 1), qy = iv + (c >> 1);
                        float wgt = ((c & 1) ? fu : 1 - fu) * ((c >> 1) ? fv : 1 - fv);
                        const uint8_t *s;
                        float a;
                        if (qx < 0 || qy < 0 || qx >= w || qy >= h) continue;
                        s = src + ((size_t)qy * w + qx) * 4;
                        a = s[3] * wgt;
                        acc[0] += s[0] * a; acc[1] += s[1] * a; acc[2] += s[2] * a; acc[3] += a;
                    }
                }
            {
                uint8_t *o = out + ((size_t)y * 256 + x) * 4;
                if (acc[3] > 0) {
                    o[0] = (uint8_t)(acc[0] / acc[3] + 0.5f);
                    o[1] = (uint8_t)(acc[1] / acc[3] + 0.5f);
                    o[2] = (uint8_t)(acc[2] / acc[3] + 0.5f);
                }
                o[3] = (uint8_t)(acc[3] / 16.0f + 0.5f);
            }
        }

    return quantize_into(pix, dpal, out, 256);
}

/* A new palette for one shape (W x W, swizzled 8-bit) from rgba (straight
 * alpha; alpha 0 = transparent): entry 0 transparent, as on the disc. */
static int quantize_into(uint8_t *pix, uint8_t *dpal, const uint8_t *out, int W)
{
    static float px[256 * 256][4];
    static int pidx[256 * 256], map[256 * 256];
    float pal[256][4];
    int i, j, x, y, npx = 0, np = 1, it;
    /* A new palette for this shape: entry 0 transparent, 255 by median cut
     * over the visible texels (alpha-premultiplied colour + alpha), then
     * refined (k-means). */
    for (i = 0; i < W * W; i++)
        if (out[i * 4 + 3]) {
            float a = out[i * 4 + 3] / 255.0f;
            px[npx][0] = out[i * 4] * a; px[npx][1] = out[i * 4 + 1] * a;
            px[npx][2] = out[i * 4 + 2] * a; px[npx][3] = out[i * 4 + 3];
            map[npx] = i;
            pidx[npx] = npx;
            npx++;
        }
    if (npx < 16)
        return 0;
    pal[0][0] = pal[0][1] = pal[0][2] = pal[0][3] = 0;
    median_split(px, pidx, 0, npx, 8, pal, &np);     /* 2^8 = 256 boxes at most, 255 kept */
    for (it = 0; it < 4; it++) {
        static float acc[256][5];
        memset(acc, 0, sizeof acc);
        for (i = 0; i < npx; i++) {
            float best = 1e30f; int bk = 1, k;
            for (k = 1; k < np; k++) {
                float d0 = px[i][0] - pal[k][0], d1 = px[i][1] - pal[k][1],
                      d2 = px[i][2] - pal[k][2], d3 = px[i][3] - pal[k][3];
                float d = d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3;
                if (d < best) { best = d; bk = k; }
            }
            pidx[i] = bk;
            if (it < 3) {
                acc[bk][0] += px[i][0]; acc[bk][1] += px[i][1]; acc[bk][2] += px[i][2];
                acc[bk][3] += px[i][3]; acc[bk][4] += 1;
            }
        }
        if (it < 3)
            for (i = 1; i < np; i++)
                if (acc[i][4] > 0)
                    for (j = 0; j < 4; j++) pal[i][j] = acc[i][j] / acc[i][4];
    }
    /* Write: palette as B, G, R, A with straight alpha; pixels swizzled. */
    for (i = 0; i < 256; i++) {
        uint8_t *e = dpal + i * 4;
        if (i == 0 || i >= np) { e[0] = e[1] = e[2] = 255; e[3] = 0; continue; }   /* as the disc's entry 0 */
        {
            float a = pal[i][3] < 1.0f ? 1.0f : pal[i][3], k = 255.0f / a;
            float r = pal[i][0] * k, g = pal[i][1] * k, bb = pal[i][2] * k;
            e[2] = (uint8_t)(r > 255 ? 255 : r + 0.5f);
            e[1] = (uint8_t)(g > 255 ? 255 : g + 0.5f);
            e[0] = (uint8_t)(bb > 255 ? 255 : bb + 0.5f);
            e[3] = (uint8_t)(pal[i][3] + 0.5f);
        }
    }
    {
        static uint8_t idx[65536];
        uint32_t o, bit, mw, mh, s0, s1;
        memset(idx, 0, sizeof idx);
        for (i = 0; i < npx; i++) idx[map[i]] = (uint8_t)pidx[i];
        for (y = 0; y < W; y++)
            for (x = 0; x < W; x++) {
                o = 0; bit = 0; mw = (uint32_t)W; mh = (uint32_t)W; s0 = s1 = 0;
                while (mw > 1 || mh > 1) {
                    if (mw > 1) { o |= (((uint32_t)x >> s0) & 1u) << bit; bit++; s0++; mw >>= 1; }
                    if (mh > 1) { o |= (((uint32_t)y >> s1) & 1u) << bit; bit++; s1++; mh >>= 1; }
                }
                pix[o] = idx[y * W + x];
            }
    }
    return 1;
}

/* ── The small controller icon (Side Select) ──────────────────────────────
 *
 * Shape "0002" of the same SHPX: the Xbox controller "S" at 64x64 with a
 * yellow outline (sprite rect 9..50 x 12..52, own palette) -- the marker each
 * player moves to a side on Side Select, and the only controller icon in the
 * frontend data (the other packs' small shapes are team logos and a frame).
 * The same picture, scaled whole into the rect (no warp: nothing points at
 * its parts) with the original's outline colour drawn 2 px around it. */
#define MINI_AT     0x3D4F0u
#define MINI_PAL_AT 0x3E530u
#define MINI_FNV    0x8FCF2671u

int nbasv2_minipad_patch(uint8_t *b, size_t len, const uint8_t *src, int w, int h)
{
    static uint8_t out[64 * 64 * 4];
    static float body[64][64][4];               /* premultiplied r, g, b, a (0..1) */
    uint8_t *pix, *dpal;
    uint32_t hsh = 0x811C9DC5u;
    int i, x, y, bx0 = w, by0 = h, bx1 = -1, by1 = -1;
    float scale, ox, oy;
    static const float yellow[3] = { 255.0f, 189.0f, 0.0f };   /* the disc's outline, palette entry 168 */

    if (len < MINI_PAL_AT + 16 + 1024 || b[MINI_AT] != 0x7B || b[MINI_PAL_AT] != 0x2A || !src)
        return 0;
    pix = b + MINI_AT + 16;
    dpal = b + MINI_PAL_AT + 16;
    for (i = 0; i < 4096; i++) hsh = (hsh ^ pix[i]) * 0x01000193u;
    for (i = 0; i < 1024; i++) hsh = (hsh ^ dpal[i]) * 0x01000193u;
    if (hsh != MINI_FNV)
        return 0;

    /* The controller's extent in the picture. */
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            if (src[((size_t)y * w + x) * 4 + 3] > 16) {
                if (x < bx0) bx0 = x;
                if (x > bx1) bx1 = x;
                if (y < by0) by0 = y;
                if (y > by1) by1 = y;
            }
    if (bx1 - bx0 < 16 || by1 - by0 < 16)
        return 0;
    /* Into 12..47 x 15..49 (the rect less the outline), centred, aspect kept. */
    scale = fminf(36.0f / (bx1 - bx0 + 1), 35.0f / (by1 - by0 + 1));
    ox = 12.0f + (36.0f - (bx1 - bx0 + 1) * scale) * 0.5f;
    oy = 15.0f + (35.0f - (by1 - by0 + 1) * scale) * 0.5f;

    /* Area average: each texel is the mean of the picture pixels under it. */
    memset(body, 0, sizeof body);
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            float u0 = bx0 + (x - ox) / scale, u1 = bx0 + (x + 1 - ox) / scale;
            float v0 = by0 + (y - oy) / scale, v1 = by0 + (y + 1 - oy) / scale;
            float acc[4] = { 0, 0, 0, 0 }, area = (u1 - u0) * (v1 - v0);
            int su, sv;
            if (u1 <= bx0 || u0 >= bx1 + 1 || v1 <= by0 || v0 >= by1 + 1)
                continue;
            for (sv = (int)floorf(v0); sv < (int)ceilf(v1); sv++)
                for (su = (int)floorf(u0); su < (int)ceilf(u1); su++) {
                    float wx = fminf(su + 1.0f, u1) - fmaxf((float)su, u0);
                    float wy = fminf(sv + 1.0f, v1) - fmaxf((float)sv, v0);
                    const uint8_t *s;
                    float a;
                    if (su < 0 || sv < 0 || su >= w || sv >= h || wx <= 0 || wy <= 0) continue;
                    s = src + ((size_t)sv * w + su) * 4;
                    a = s[3] / 255.0f * wx * wy;
                    acc[0] += s[0] * a; acc[1] += s[1] * a; acc[2] += s[2] * a; acc[3] += a;
                }
            body[y][x][0] = acc[0] / area; body[y][x][1] = acc[1] / area;
            body[y][x][2] = acc[2] / area; body[y][x][3] = acc[3] / area;
        }

    /* The outline: the silhouette grown by ~2 px, under the controller. */
    memset(out, 0, sizeof out);
    for (y = 0; y < 64; y++)
        for (x = 0; x < 64; x++) {
            float o = 0, a = body[y][x][3], ta;
            int dx, dy, k;
            for (dy = -3; dy <= 3; dy++)
                for (dx = -3; dx <= 3; dx++) {
                    int nx = x + dx, ny = y + dy;
                    float cov;
                    if (nx < 0 || ny < 0 || nx > 63 || ny > 63) continue;
                    cov = 2.6f - sqrtf((float)(dx * dx + dy * dy));
                    cov = cov < 0 ? 0 : cov > 1 ? 1 : cov;
                    if (body[ny][nx][3] * cov > o) o = body[ny][nx][3] * cov;
                }
            o = o * 1.6f > 1.0f ? 1.0f : o * 1.6f;     /* a crisp edge, like the disc's */
            ta = a + o * (1.0f - a);
            if (ta <= 0.002f) continue;
            for (k = 0; k < 3; k++) {
                float c = (body[y][x][k] + yellow[k] * o * (1.0f - a)) / ta;
                out[(y * 64 + x) * 4 + k] = (uint8_t)(c > 255 ? 255 : c + 0.5f);
            }
            out[(y * 64 + x) * 4 + 3] = (uint8_t)(ta * 255.0f + 0.5f);
        }
    return quantize_into(pix, dpal, out, 64);
}

/* Split px[idx[lo..hi)] along its widest channel at the median, depth times;
 * each leaf's mean becomes a palette entry (pal[1..], *np counts). */
static int cmp_ch;
static float (*cmp_px)[4];
static int cmp_f(const void *a, const void *b)
{
    float d = cmp_px[*(const int *)a][cmp_ch] - cmp_px[*(const int *)b][cmp_ch];
    return d < 0 ? -1 : d > 0;
}
static int median_split(float (*px)[4], int *idx, int lo, int hi, int depth_left, float (*pal)[4], int *np)
{
    float mn[4] = { 1e9f, 1e9f, 1e9f, 1e9f }, mxv[4] = { -1e9f, -1e9f, -1e9f, -1e9f };
    int i, c, best = 0;
    if (hi <= lo)
        return 0;
    for (i = lo; i < hi; i++)
        for (c = 0; c < 4; c++) {
            float v = px[idx[i]][c];
            if (v < mn[c]) mn[c] = v;
            if (v > mxv[c]) mxv[c] = v;
        }
    for (c = 1; c < 4; c++)
        if (mxv[c] - mn[c] > mxv[best] - mn[best]) best = c;
    if (depth_left == 0 || hi - lo < 2 || mxv[best] - mn[best] < 1.0f || *np >= 256) {
        float s[4] = { 0, 0, 0, 0 };
        if (*np >= 256) return 0;
        for (i = lo; i < hi; i++)
            for (c = 0; c < 4; c++) s[c] += px[idx[i]][c];
        for (c = 0; c < 4; c++) pal[*np][c] = s[c] / (hi - lo);
        (*np)++;
        return 1;
    }
    cmp_ch = best; cmp_px = px;
    qsort(idx + lo, (size_t)(hi - lo), sizeof *idx, cmp_f);
    median_split(px, idx, lo, (lo + hi) / 2, depth_left - 1, pal, np);
    median_split(px, idx, (lo + hi) / 2, hi, depth_left - 1, pal, np);
    return 1;
}

#ifndef BUTTON_ICONS_TEST
#if defined(_WIN32)
#include <direct.h>
#define mkdir_one(p) _mkdir(p)
#else
#include <sys/stat.h>
#define mkdir_one(p) mkdir(p, 0755)
#endif

/* Put buf at path only if what is there differs, through path.tmp and a
 * rename: a boot cut short (HOME, power) part way through the write leaves
 * the old file or the new one, never a truncated one for the game to parse.
 * 1 when path now holds buf. Also used by main.c (the menu A/B userfe.cfg). */
int nbasv2_write_if_changed(const char *path, const void *buf, size_t len)
{
    char tmp[700];
    FILE *f = fopen(path, "rb");
    if (f) {
        int same = 0;
        uint8_t *old = (uint8_t *)malloc(len + 1);
        if (old) {
            size_t got = fread(old, 1, len + 1, f);
            same = got == len && !memcmp(old, buf, len);
            free(old);
        }
        fclose(f);
        if (same)
            return 1;
    }
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f)
        return 0;
    if (fwrite(buf, 1, len, f) != len) {
        fclose(f);
        remove(tmp);
        return 0;
    }
    if (fclose(f) != 0) {
        remove(tmp);
        return 0;
    }
    remove(path);                       /* rename does not replace on every host */
    if (rename(tmp, path) != 0) {
        remove(tmp);
        return 0;
    }
    return 1;
}

/* The controller picture: icons/pro_controller.png beside the .nro, else the
 * one built in (assets/pro_controller.png). Straight RGBA, malloc'd. */
#if defined(NBASV2_HAVE_PNG)
#include <png.h>
extern const unsigned char nbasv2_pro_png[];
extern const unsigned int nbasv2_pro_png_len;
static uint8_t *pro_load(const char *dir, int *w, int *h, const char **from)
{
    static char path[700];
    png_image im;
    uint8_t *px;
    int i;
    for (i = 0; i < 2; i++) {
        memset(&im, 0, sizeof im);
        im.version = PNG_IMAGE_VERSION;
        if (i == 0) {
            snprintf(path, sizeof path, "%s/icons/pro_controller.png", dir);
            if (!png_image_begin_read_from_file(&im, path)) continue;
            *from = path;
        } else {
            if (!nbasv2_pro_png_len ||
                !png_image_begin_read_from_memory(&im, nbasv2_pro_png, nbasv2_pro_png_len)) break;
            *from = "built in";
        }
        im.format = PNG_FORMAT_RGBA;
        if (im.width < 64 || im.height < 64 || im.width > 4096 || im.height > 4096
            || !(px = (uint8_t *)malloc(PNG_IMAGE_SIZE(im)))) {
            png_image_free(&im);
            continue;
        }
        if (!png_image_finish_read(&im, NULL, px, 0, NULL)) {
            free(px);
            continue;
        }
        *w = (int)im.width; *h = (int)im.height;
        return px;
    }
    return NULL;
}
#endif

/* Write <dir>/override/xacommon.bin, patched; its path in out (empty when
 * the icons stay the Xbox ones). */
void nbasv2_ButtonIconsInit(const char *game_dir, const char *dir, char *out, size_t n)
{
    char src[640], odir[640];
    FILE *f;
    uint8_t *b;
    long len;
    const char *pro = "Xbox";
    out[0] = 0;
#if defined(__SWITCH__)
    if (env_is("NBASV2NX_BUTTON_ICONS", '0', 0)) {
#else
    if (!env_is("NBASV2NX_BUTTON_ICONS", '1', 0)) {
#endif
        fprintf(stderr, "[ICONS] off: Xbox button prompts\n");
        return;
    }
    snprintf(src, sizeof src, "%s/fe/xacommon.bin", game_dir);
    f = fopen(src, "rb");
    if (!f) { fprintf(stderr, "[ICONS] %s not found: Xbox button prompts\n", src); return; }
    fseek(f, 0, SEEK_END); len = ftell(f); fseek(f, 0, SEEK_SET);
    b = len > 0 && len < (16 << 20) ? (uint8_t *)malloc((size_t)len) : NULL;
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) {
        fclose(f); free(b);
        fprintf(stderr, "[ICONS] cannot read %s: Xbox button prompts\n", src);
        return;
    }
    fclose(f);
    if (!nbasv2_icons_patch(b, (size_t)len)) {
        free(b);
        fprintf(stderr, "[ICONS] %s: not the PAL disc's button atlas: Xbox button prompts\n", src);
        return;
    }
#if defined(NBASV2_HAVE_PNG)
    if (!env_is("NBASV2NX_PRO_CONTROLLER", '0', 0)) {
        int pw = 0, ph = 0;
        const char *from = NULL;
        uint8_t *px = pro_load(dir, &pw, &ph, &from);
        if (!px)
            fprintf(stderr, "[ICONS] no controller picture could be read: the Xbox one stays\n");
        else {
            if (!nbasv2_pro_patch(b, (size_t)len, px, pw, ph))
                fprintf(stderr, "[ICONS] controller picture not replaced (not the PAL disc's)\n");
            else
                pro = from;
            if (!nbasv2_minipad_patch(b, (size_t)len, px, pw, ph))
                fprintf(stderr, "[ICONS] Side Select controller icon not replaced (not the PAL disc's)\n");
        }
        free(px);
    }
#endif
    snprintf(odir, sizeof odir, "%s/override", dir);
    mkdir_one(odir);
    snprintf(out, n, "%s/xacommon.bin", odir);
    if (!nbasv2_write_if_changed(out, b, (size_t)len)) {
        free(b);
        fprintf(stderr, "[ICONS] cannot write %s: Xbox button prompts\n", out);
        out[0] = 0;
        return;
    }
    free(b);
    nbasv2_icons_controls_ab_swap = s_menu_ab && !env_is("NBASV2NX_CONTROLS_AB", '0', 0);
    fprintf(stderr, "[ICONS] Switch button prompts: A=%s B=%s X=%s Y=%s triggers %s/%s Black/White %s/%s, "
            "sticks L/R; controller picture: %s (%s); Controls screen A/B %s\n",
            s_icons[I_A].label, s_icons[I_B].label, s_icons[I_X].label, s_icons[I_Y].label,
            s_icons[I_LS].label, s_icons[I_RS].label, s_icons[I_BLACK].label, s_icons[I_WHITE].label,
            strcmp(pro, "Xbox") ? "Pro Controller" : "Xbox", strcmp(pro, "Xbox") ? pro : "unchanged",
            nbasv2_icons_controls_ab_swap ? "by position (A = shoot)" : "as the sheet");
    (void)pro;
}
#endif
