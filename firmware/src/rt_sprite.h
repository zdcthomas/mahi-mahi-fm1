/* SPDX-License-Identifier: GPL-3.0-only */
/* Mahi Mahi: a creature's picture, 40 x 40, palette indexes. Drawn from its traits, from the ground up.
 * Frames: 0 rest, 1 rest (second pose), 2 singing; a drum creature also 3 kick, 4 snare, 5 hat.
 * A port of the prototype's sprite(): keep the two the same (tests/mahi). */
#pragma once
#include "rt_model.h"
#define SW 40
#define SHALF 20
#define SFEET 38                                /* the row the feet stand on */

enum { B_NONE, B_DRUM, B_HEAD, B_BIRD, B_FROG, B_NECK, B_APE };
typedef struct { int32_t floats, snake, headW, headH, torsoW8, torsoH, neck, hunch, leg, legs8, build, taper; } body_t;

static int32_t grow(int32_t t, int32_t a, int32_t b) { return a + ((t * (b - a + 1)) >> 8); }
static void make_body(body_t *b, const traits_t *t, int drum)
{
    int32_t light = 255 - t->weight, big = (255 - t->length + light) >> 1;
    int32_t slow = t->sharp < TH_FLOAT ? TH_FLOAT - t->sharp : 0, over, d;
    int32_t snake = !slow && !drum && t->motion >= TH_SNAKE;
    b->floats = slow > 0; b->snake = snake;
    b->headW = grow(big, 10, 21); b->headH = grow(big, 9, 16);
    b->torsoW8 = grow(t->weight, 46, 212);
    b->torsoH = grow(t->length, 5, 13) + grow(t->weight, 0, 5);
    b->neck = t->length > 90 ? ((t->length - 90) * light) >> 12 : 0;
    b->hunch = t->weight > TH_BEAST ? (t->weight - TH_BEAST) >> 3 : 0;
    b->leg = slow ? 4 + ((slow * 7) >> 7) : snake ? 5 : grow(light, 2, 6) + grow(t->length, 0, 3);
    b->legs8 = slow || snake ? 0 : rt_min(32, 8 + ((t->metal * 26) >> 8)
        + (t->weight > TH_BEAST ? (t->weight - TH_BEAST) >> 3 : 0) + (t->grit > TH_SPIDER ? (t->grit - TH_SPIDER) >> 3 : 0));
    b->build = drum ? B_DRUM : slow || snake || b->legs8 >= 16 ? B_NONE : t->hold < TH_DIES
        ? (t->weight >= TH_HEAVY ? B_FROG : t->length < TH_SHORT ? B_HEAD : B_BIRD) : t->weight >= TH_HEAVY ? B_APE : B_NECK;
    b->taper = b->build ? (t->sweep - 100) * 2 : 0;
    switch (b->build) {
    case B_HEAD: b->headW = grow(255 - t->length, 12, 30); b->headH = grow(255 - t->length, 10, 23); b->torsoW8 = 52; b->torsoH = 4; b->neck = 0; b->leg = 4 + (light >> 6); break;
    case B_BIRD: b->headW = grow(light, 10, 14); b->headH = 10; b->neck = 1 + ((t->length - TH_SHORT) >> 5); b->torsoW8 = grow(t->weight, 100, 170); b->torsoH = 10 + (t->length >> 6); b->leg = 7 + (light >> 6); break;
    case B_FROG: b->headW = grow(t->weight, 19, 27); b->headH = 10; b->torsoW8 = grow(t->weight, 110, 170); b->torsoH = 8 + (t->length >> 5); b->neck = 0; b->hunch = 3; b->leg = 3; break;
    case B_NECK: b->headW = grow(255 - t->length, 10, 15); b->headH = 10; b->neck = 1 + ((t->hold * 7) >> 8); b->torsoW8 = grow(t->weight, 90, 136); b->torsoH = 7 + (t->length >> 5); b->leg = 4 + (light >> 7); break;
    case B_APE: b->headW = 13; b->headH = 10; b->neck = 0; b->hunch = 2 + (t->weight >> 6); b->torsoW8 = grow(t->weight, 130, 190); b->torsoH = 10 + (t->length >> 5); b->leg = 3; b->taper = -130 + (t->sweep >> 1); break;
    case B_DRUM: b->headW = grow(light, 14, 20); b->headH = 11; b->neck = 0; b->hunch = 0; b->torsoW8 = grow(t->weight, 112, 176); b->torsoH = 12 + (t->length >> 6); b->leg = 3 + (light >> 6); b->taper = 0; break;
    default: break;
    }
    if (snake) { b->torsoH = grow(t->length, 9, 15); b->neck = 0; b->hunch = 0; }
    over = b->headH + b->neck + b->torsoH + b->leg - b->hunch - 2 - 32;   /* fit in 32 rows: the neck gives first, then legs, torso */
    d = rt_max(0, rt_min(over, b->neck)); b->neck -= d; over -= d;
    d = rt_max(0, rt_min(over, b->leg - 2)); b->leg -= d; over -= d;
    d = rt_max(0, rt_min(over, b->torsoH - 5)); b->torsoH -= d;
}

/* what the drawing helpers share while one frame is drawn (main loop only) */
static struct {
    uint8_t *px;
    const traits_t *t;
    uint32_t seed;
    int32_t bob, rough, hcy2, hrx, hry2, hm;
} sp;
static int32_t s_at(int32_t x, int32_t y) { return (uint32_t)x < SW && (uint32_t)y < SW ? sp.px[y * SW + x] : -1; }
static void s_one(int32_t x, int32_t y, int32_t c) { if ((uint32_t)x < SW && (uint32_t)y < SW) sp.px[y * SW + x] = (uint8_t)c; }
static void s_set(int32_t x, int32_t y, int32_t c) { s_one(x, y, c); s_one(SW - 1 - x, y, c); }
static int32_t s_mx(int32_t x) { return x < SHALF ? x : SW - 1 - x; }
static int s_solid(int32_t x, int32_t y) { int32_t c = s_at(x, y); return c > 0 && c != P_AURA; }
static int s_touch(int32_t x, int32_t y) { return s_solid(x - 1, y) || s_solid(x + 1, y) || s_solid(x, y - 1) || s_solid(x, y + 1); }
static int32_t s_edge(int32_t y) { int32_t x; for (x = 0; x < SHALF; x++) if (s_at(x, y) > 0) return x; return SHALF - 1; }
static int32_t s_sin(int32_t a) { return RT_SIN[a & 4095]; }
/* an ellipse (harmonic) blended into a diamond (metal), with a rough edge (grit, noise) */
static int s_inside(int32_t x, int32_t y, int32_t cy2, int32_t rx, int32_t ry2, int32_t metal)
{
    int32_t dx = rt_abs(2 * x + 1 - SW), dy = rt_abs(2 * y + 1 - cy2), e, d;
    e = ((dx * dx) << 14) / (rx * rx) + ((dy * dy) << 8) / (ry2 * ry2);
    d = (dx << 11) / rx + (dy << 8) / ry2;
    if (e > 1200 && d > 1200) return 0;         /* far outside: the edge moves by 180 at most */
    return ((e * (255 - metal) + d * metal) >> 8) <= 256 + ((((int32_t)rt_hash(x, y - sp.bob, sp.seed) - 128) * sp.rough) >> 7);
}
static int32_t s_skin(int32_t x, int32_t y, int32_t c)
{
    return sp.t->noise >= TH_SPECKLES && (int32_t)rt_hash(x, y - sp.bob, sp.seed ^ 77u) < (sp.t->noise * 3) >> 3 ? P_SPOT : c;
}
static int s_head(int32_t x, int32_t y) { return s_inside(x, y, sp.hcy2, sp.hrx, sp.hry2, sp.hm); }
static int32_t s_head_edge(int32_t y) { int32_t x; for (x = 0; x < SHALF; x++) if (s_head(x, y)) return x; return SHALF - 2; }
static int32_t s_head_top(int32_t x) { int32_t y; for (y = 0; y < SW; y++) if (s_head(x, y)) return y; return sp.hcy2 >> 1; }
/* a limb on both sides: from (x, y), angle 0 = down, 1024 = outward, 2048 = up. First its shadow on the body */
static void s_limb(int32_t x, int32_t y, int32_t ang, int32_t len, int32_t th, int32_t c, int32_t tip)
{
    int32_t sx = s_sin(ang), cx = s_sin(ang + 1024), pass, k, i, j;
    for (pass = 0; pass < 2; pass++)
        for (k = 0; k <= 2 * len; k++) {
            int32_t lx = x - ((sx * k) >> 16), ly = y + ((cx * k) >> 16);
            for (j = 0; j < th; j++)
                for (i = 0; i < th; i++)
                    if (pass == 0) { if (s_at(lx - i + 1, ly + j) > 0) s_set(lx - i + 1, ly + j, P_DARK); }
                    else s_set(lx - i, ly + j, k >= 2 * len - 1 ? tip : c);
        }
}
static void s_bone(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t th, int32_t c)
{
    int32_t n = rt_max(1, rt_max(rt_abs(x1 - x0), rt_abs(y1 - y0))), k, i;
    for (k = 0; k <= n; k++)
        for (i = 0; i < th; i++)
            s_set(x0 + fdiv((x1 - x0) * k * 2 + n, 2 * n) + i, y0 + fdiv((y1 - y0) * k * 2 + n, 2 * n), c);
}

static void sprite(uint8_t px[SW * SW], const creature_t *cr, int32_t fr)
{
    static uint16_t list[SW * SW];
    const traits_t *t = &cr->t;
    const uint8_t *g = cr->dna;
    int drum = cr->type == DRUM, is_bird, is_frog, is_head, is_ape;
    body_t B;
    int32_t frame = fr > 2 ? 0 : fr, kick = fr == 3, snare = fr == 4, hat = fr == 5;
    int32_t x, y, i, j, k, n, waist, try2, trx, trx2, tcy2, hrx2, hry2, hcy2, chin, lt, sh, se;
    uint32_t seed = 2166136261u;
    for (i = 0; i < SW * SW; i++) px[i] = 0;
    for (i = 0; i < 16; i++) seed = (seed ^ (g[i] >> 6)) * 16777619u;   /* only the top 2 bits: a small mutation keeps the details */
    make_body(&B, t, drum);
    is_bird = B.build == B_BIRD; is_frog = B.build == B_FROG; is_head = B.build == B_HEAD; is_ape = B.build == B_APE;
    sp.px = px; sp.t = t; sp.seed = seed;

    /* places; a name that ends in 2 is in half pixels */
    sp.bob = kick ? 2 : frame == 1 ? (B.floats ? -1 : 1) : 0;
    waist = SFEET - B.leg + sp.bob;
    try2 = B.torsoH; trx = B.torsoW8; trx2 = trx >> 3; tcy2 = 2 * waist - try2 + 2;
    hrx2 = B.headW; hry2 = B.headH;
    hcy2 = rt_min(2 * SFEET - hry2, tcy2 - try2 - hry2 + 4 - 2 * B.neck + 2 * B.hunch);
    chin = (hcy2 + hry2) >> 1;
    sp.rough = 10 + ((t->grit * 50) >> 8) + ((t->noise * 30) >> 8);
    sp.hcy2 = hcy2; sp.hrx = hrx2 * 8 + 4; sp.hry2 = hry2; sp.hm = (t->metal * 170) >> 8;

    /* 1. the tail, behind the body and on one side only */
    if (!B.floats) {
        int32_t tx = (SHALF + (trx2 >> 2)) << 8, ty = (B.snake ? SFEET - 2 : waist - 1) << 8;
        n = grow(t->length, 2, 17) + (trx2 >> 2);
        for (k = 0; k < n; k++) {
            int32_t ang = 1000 + k * 75 + (frame == 1 ? k * 14 : 0), tip = k >= n - 2;
            tx += s_sin(ang) >> 7; ty += s_sin(ang + 1024) >> 7;
            s_one(tx >> 8, ty >> 8, tip ? P_ACCENT : P_DARK);
            if (!tip && (k < n >> 1 || t->weight > 128)) s_one(tx >> 8, (ty >> 8) + 1, P_DARK);
        }
    }
    /* 2. what holds the body up: tendrils (slow attack), a coil (vibrato), or one to four pairs of legs */
    lt = is_bird || is_head ? 1 : grow(t->weight, 1, 5);
    if (B.floats) {
        int32_t gap = 2 + (t->weight >> 7), amp = 90 + t->motion;
        n = 1 + (trx2 >> 1) / gap;
        for (j = 0; j < n; j++) {
            int32_t len = B.leg + 1 - (int32_t)(rt_hash(j, 9, seed) & 3u) - (j == n - 1 ? 1 : 0);
            for (k = -2; k < len; k++) {
                x = SHALF - 1 - j * gap - ((s_sin(k * 420 + j * 700 + frame * 1300) * amp) >> 22);
                s_set(x, waist + k, k >= len - 1 ? P_ACCENT : P_DARK);
                if (t->weight >= 128) s_set(x - 1, waist + k, P_DARK);
            }
        }
    } else if (!B.snake) {
        int32_t th = t->weight >= 160 ? 2 : 1, gap = th + 3, lift = grow(255 - t->weight, 1, 6);
        int32_t ax = SHALF - (trx2 >> 1) + 1, ay = (tcy2 >> 1) + 1, lx, foot;
        for (j = 3; j >= 1; j--) {              /* the outer pairs grow out of the sides */
            int32_t f = rt_min(8, B.legs8 - 8 * j), full = ax - 1 - j * gap, fx, kx, step, ky;
            if (f <= 0 || full < 1) continue;
            fx = ax - (((ax - full) * f) >> 3); kx = rt_min(ax, fx + 1 + (j >> 1));
            step = (frame + j) % 2 && frame < 2 ? 1 : 0; ky = rt_max(4, ay - (((lift + 2 * j - 2) * f) >> 3));
            s_bone(ax, ay, kx, ky, th, j == 2 ? P_BODY : P_DARK);
            s_bone(kx, ky, fx, SFEET - step, th, j == 2 ? P_BODY : P_DARK);
            for (i = 0; i < th; i++) s_set(fx + i, SFEET - step, P_ACCENT);
        }
        lx = SHALF - (is_head ? 4 : 2) - (trx2 >> 3); foot = is_bird ? P_ACCENT : P_BODY;
        if (is_frog)                            /* big folded legs at the sides */
            for (k = 0; k < 6; k++)
                for (i = 0; i < 4 + (k > 3 ? 2 : 0) - (k == 0 ? 1 : 0); i++) s_set(SHALF - (trx2 >> 1) + 1 - i, SFEET - 5 + k, k == 5 ? P_LIGHT : P_DARK);
        for (y = waist - 2; y <= SFEET; y++) for (i = 0; i < lt; i++) s_set(lx - i, y, is_bird ? P_ACCENT : P_DARK);
        for (i = -1; i <= lt + (is_bird ? 1 : 0); i++) s_set(lx - i, SFEET, i < 0 && !is_bird ? P_DARK : foot);
    }
    /* 3. the torso, with a belly that grows with the weight */
    if (B.snake) {
        int32_t hw = 2 + (trx2 >> 2), amp = grow(t->motion, 0, 5), y0 = chin - 1, top = SFEET - 4;
        for (k = 0; k < 2; k++)
            for (y = 0; y < 3; y++) {           /* the coil on the ground */
                int32_t w = rt_min(SHALF - 3, hw + 5 - k * 2 - (y == 0 ? 1 : 0));
                for (x = SHALF - w; x < SHALF; x++) s_set(x, SFEET - 2 - 3 * k + y, s_skin(x, y + k * 3, y == 2 ? P_DARK : P_BODY));
            }
        for (y = y0; y <= top; y++) {           /* the neck draws the vibrato as a wave */
            int32_t mid = rt_min(rt_min(y - y0, top - y), 4);
            int32_t off = (s_sin((y - y0) * (330 + t->motion) + (frame == 1 ? 1100 : frame == 2 ? 2100 : 0)) * amp * mid) >> 17;
            for (x = SHALF - hw + off; x < SHALF + hw + off; x++) {
                int32_t s = x - SHALF - off;
                s_one(x, y, s_skin(x, y, s < 2 - hw ? P_DARK : s >= -1 && s <= 1 ? ((y - y0) % 3 ? P_LIGHT : P_BODY) : P_BODY));
            }
        }
    } else
        for (y = 0; y < SW; y++) {
            int32_t off = rt_clamp(2 * y + 1 - tcy2, -try2, try2);
            int32_t rx = rt_clamp(trx + trx * B.taper * off / (try2 * 300), 16, 192);   /* the taper moves the bulk up or down */
            for (x = 0; x < SHALF; x++) {
                int32_t dx = rt_abs(2 * x + 1 - SW), dy = 2 * y + 1 - tcy2, c;
                if (drum ? rt_abs(dy) > try2 || dx * 8 > trx : !s_inside(x, y, tcy2, rx, try2, t->metal)) continue;
                c = dy * 3 > try2 * 2 ? P_DARK : P_BODY;
                if (t->weight >= TH_BELLY && dx * 400 < trx2 * t->weight && dy * 4 > -try2 && dy * 5 < try2 * 4) c = P_LIGHT;
                if (t->metal >= TH_FACETS && ((dx + dy + 64) >> 2) % 3 == 0) c = P_LIGHT;
                s_set(x, y, s_skin(x, y, c));
            }
        }
    if (drum) {                                 /* two rims, the ropes, and the bar on its belly: 4 x 4 steps */
        int32_t y0 = (tcy2 - try2) >> 1, y1 = (tcy2 + try2 - 1) >> 1, x0 = SHALF - (trx >> 4) - 1, py;
        for (x = x0; x < SHALF; x++) {
            s_set(x, y0, P_LIGHT); s_set(x, y1, P_LIGHT);
            s_set(x, y0 + 1 + rt_abs(((x * 2) % 8) - 4) * (y1 - y0 - 2) / 4, P_DARK);
        }
        py = ((y0 + y1) >> 1) - 1;
        for (y = -1; y < 5; y++) for (x = SHALF - 3; x < SHALF; x++) s_set(x, py + y, P_LINE);
        for (i = 0; i < 16; i++)
            s_one(SHALF - 2 + (i & 3), py + (i >> 2), cr->beat.parts[0][i] ? P_ACCENT : cr->beat.parts[1][i] > 60 ? P_WHITE : cr->beat.parts[2][i] ? P_BODY : P_DARK);
    }
    /* 4. the skirt (long sounds) */
    if (t->length >= TH_HEM && !B.snake && !drum && !is_ape && !is_bird) {
        int32_t y0 = waist - 3;
        n = 3 + ((t->length - TH_HEM) >> 4);
        for (k = 0; k < n && y0 + k < SFEET - (B.floats ? 2 : 0); k++) {
            int32_t hw = rt_min(SHALF - 3, (trx2 >> 1) - 1 + ((k + 1) >> 1)), last = k == n - 1 || y0 + k == SFEET - 1;
            for (x = SHALF - hw; x < SHALF; x++) {
                if (last && ((x + frame) & 1)) continue;
                s_set(x, y0 + k, last ? P_LIGHT : s_skin(x, y0 + k, k ? P_BODY : P_DARK));
            }
        }
    }
    /* 5. wings (strong vibrato), behind the arms */
    sh = rt_min(waist - 2, rt_max(B.hunch ? 0 : chin + 1, (tcy2 - (try2 >> 1)) >> 1)); se = s_edge(sh);
    if (t->motion >= TH_WINGS) {
        int32_t up = frame == 1 ? 2 : 0;
        n = 4 + ((t->motion - TH_WINGS) >> 4);
        for (k = 1; k <= n; k++)
            for (j = -k; j <= n - k; j++)
                if (s_at(se - k, sh + j - up) == 0) s_set(se - k, sh + j - up, j == -k || k == n ? P_LIGHT : P_WING);
    }
    /* 6. arms: they rise with the vibrato, and swing */
    if (is_bird) {
        int32_t up = (t->motion >> 4) + (frame == 2 ? 5 : frame == 1 ? 1 : 0);
        n = try2 - 1;
        for (k = 0; k < n; k++) {
            x = s_edge(sh + k) + 1 - (k < n >> 1 ? 1 : 0) - ((up * (n - k)) >> 4);
            for (i = 0; i < 3; i++) s_set(x - i + (k == n - 1 ? 1 : 0), sh + k - (up >> 2), i == 2 ? P_LIGHT : P_WING);
        }
    } else if (!B.snake && (B.legs8 < 16 || t->motion >= TH_ANTENNAE || drum)) {
        int32_t ang = 230 + ((t->motion * 1350) >> 8) + (snare ? 1150 : hat ? 450 : frame == 1 ? 70 + t->motion : frame == 2 ? 350 : 0);
        int32_t th = is_ape ? 4 : drum ? 2 : is_head ? 1 : grow(t->weight, 1, 4);
        int32_t reach = fdiv((rt_min(se, SHALF - 4) + 1 - th) * 32767, rt_max(3000, rt_abs(s_sin(ang))));
        int32_t len = is_ape ? rt_min(reach, SFEET - sh - 3 + (t->hold >> 7)) : is_head ? 3
            : rt_min(rt_min(reach, se + 1 - th < 4 ? 9 : 99), 6 + (t->weight >> 6) + (t->length >> 6));
        s_limb(rt_min(SHALF - 3, se + 1), sh, ang, len, th, P_BODY, t->sharp >= TH_CLAWS ? P_ACCENT : P_LIGHT);
    }
    /* 7. the neck, the head's shadow, the head */
    if (!B.snake) {
        int32_t nw = 2 + (B.neck >> 2) + (t->weight >> 7);
        for (y = hcy2 >> 1; y <= tcy2 >> 1; y++)
            for (x = SHALF - nw; x < SHALF; x++)
                if (y > chin - 2 && y < ((tcy2 - try2) >> 1) + 2) s_set(x, y, s_skin(x, y, B.neck < 2 || (y & 3) == 0 ? P_DARK : P_BODY));
    }
    for (y = 0; y < SW; y++)
        for (x = 0; x < SHALF; x++)
            if (s_at(x, y) > 0 && (s_head(x, y - 1) || s_head(x + 1, y))) s_set(x, y, B.hunch ? P_LINE : P_DARK);
    for (y = 0; y < SW; y++)
        for (x = 0; x < SHALF; x++) {
            int32_t dx = rt_abs(2 * x + 1 - SW), dy = 2 * y + 1 - hcy2, c;
            if (!s_head(x, y)) continue;
            c = dy * 2 < -hry2 ? P_LIGHT : P_BODY;
            if (t->metal >= TH_FACETS && ((dx + dy + 64) >> 2) % 3 == 0) c = P_LIGHT;
            s_set(x, y, s_skin(x, y, c));
        }
    /* 8. ears: floppy (slow attack) to upright and pointed (sharp attack) */
    y = (hcy2 >> 1) - 2;
    if (!is_bird && !is_frog)
        s_limb(rt_min(SHALF - 4, s_head_edge(y)), y, 200 + ((t->sharp * 1600) >> 8) + (hat ? 350 : 0), 4 + (t->sharp >> 7), t->sharp < 128 ? 2 : 1,
               P_BODY, t->sharp >= TH_CLAWS ? P_ACCENT : P_DARK);
    /* 9. spikes on the crown; a bird has a crest in place of ears */
    i = is_bird ? TH_FLOAT : TH_SPIKES;
    if (t->sharp >= i) {
        int32_t s = t->sharp - i, len = 1 + (s >> 5) + (frame == 2 ? 1 : 0);
        n = 1 + (s >> 5);
        for (k = 0; k < n; k++) {
            x = SHALF - 1 - k * 2; y = s_head_top(x);
            for (j = 1; j <= rt_max(1, len - k + ((s & 31) > 15 ? 1 : 0)); j++) s_set(x, y - j, P_ACCENT);
        }
    }
    /* 10. antennae (vibrato) */
    if (t->motion >= TH_ANTENNAE) {
        int32_t h = grow(t->motion, 1, 6);
        x = SHALF - 4; y = s_head_top(x) - 1;
        for (k = 0; k < h && y > 1; k++, y--) { s_set(x, y, P_DARK); if (k & 1) x--; }
        if (frame == 1) x--;
        s_set(x, y, P_ACCENT);
        if (t->motion >= TH_BIG_TIP) { s_set(x - 1, y, P_ACCENT); s_set(x, y - 1, P_ACCENT); s_set(x - 1, y - 1, P_ACCENT); }
    }
    /* 11. fur (noisy sounds): tufts that change every frame */
    if (t->noise >= TH_FUR) {
        n = 0;
        for (y = 0; y < SFEET; y++)
            for (x = 0; x < SW; x++)
                if (s_at(x, y) == 0 && s_touch(x, y) && (int32_t)rt_hash(s_mx(x), y, seed + (uint32_t)frame) < ((t->noise - TH_FUR) * 3 >> 1) + 8) list[n++] = (uint16_t)(y * SW + x);
        for (i = 0; i < n; i++) px[list[i]] = P_DARK;
    }
    /* 12. eyes, 13. mouth */
    {
        int32_t ey = is_frog ? ((hcy2 - hry2) >> 1) - 1 : (hcy2 >> 1) - (hry2 > 11 ? 2 : 1), wide = t->bright >= TH_WIDE_EYES ? 1 : 0;
        int32_t crystal = t->metal >= TH_ONE_EYE, es = crystal ? 3 : is_frog ? 3 : hrx2 >= 25 ? 5 : hrx2 >= 18 ? 4 : hrx2 >= 14 ? 3 : 2;
        int32_t ex = crystal ? SHALF - 2 : SHALF - (hrx2 >> 2) - (es >> 1) - 1, ew = crystal ? 2 : es, my, mw, ml, teeth, open;
        if (is_frog) for (y = -1; y <= es; y++) for (x = -1; x <= ew; x++) s_set(ex + x, ey + y, P_LIGHT);
        for (y = ey - wide; y < ey + es; y++) for (x = ex; x < ex + ew; x++) s_set(x, y, P_WHITE);
        s_set(ex + ew - 1, ey + es - 2, P_PUPIL);
        if (!crystal) s_set(ex + ew - 1, ey + es - 1, P_PUPIL);
        if (es >= 3 && !crystal) { s_set(ex + ew - 2, ey + es - 2, P_PUPIL); s_set(ex + ew - 2, ey + es - 1, P_PUPIL); }
        if (t->bright <= TH_SLEEPY)
            for (y = ey; y < ey + (t->bright <= TH_SLEEPY >> 1 ? es - 1 : 1); y++) for (x = ex; x < ex + ew; x++) s_set(x, y, P_LINE);
        if (t->grit >= TH_BROWS) for (i = 0; i <= ew; i++) s_set(ex + i, ey - 1 - wide - (i < ew - 1 ? 1 : 0), P_LINE);
        if (B.legs8 >= 24 && !crystal) { s_set(SHALF - 1, ey - 2 - wide, P_WHITE); s_set(ex - 1, ey - 2 - wide, P_WHITE); }
        for (k = 0; k < rt_min(16, t->noise >> 3); k++) {   /* freckles */
            x = SHALF - 1 - (int32_t)(rt_hash(k, 3, seed) % 5u);
            y = k & 1 ? (hcy2 >> 1) - 5 + ((k >> 1) & 1) : (tcy2 >> 1) - 1 + ((k >> 1) % 4);
            if (s_at(x, y) > 0) s_set(x, y, P_SPOT);
        }
        my = rt_min(ey + es + 1, chin - 1); mw = rt_min((hrx2 >> 1) - 1, grow(t->grit, 1, 5) + (is_frog ? 4 : 0)); ml = SHALF - mw;
        teeth = t->grit >= TH_TEETH; open = frame == 2 || kick;
        if (is_bird) {                          /* a beak, longer and hooked with grit */
            n = 2 + (t->grit >> 5);
            for (k = 0; k <= n; k++)
                for (i = 0; i < rt_max(1, 3 - k * 3 / (n + 1)); i++) s_set(SHALF - 1 - i, my - 1 + k + (open && k > n >> 1 ? 1 : 0), k == 0 ? P_LIGHT : P_ACCENT);
            if (open) s_set(SHALF - 1, my + (n >> 1), P_MOUTH);
        } else
            for (x = ml; x < SHALF; x++) {
                s_set(x, my, teeth && (x & 1) ? P_WHITE : teeth || open ? P_MOUTH : P_LINE);
                if (open) s_set(x, my + 1, P_MOUTH);
            }
        if (!is_bird && t->grit < TH_BROWS) { s_set(ml - 1, my - 1, P_LINE); if (t->grit < 25 && hrx2 > 12) s_set(ml - 2, my - 1, P_LINE); }
        if (!is_bird && !teeth && t->grit >= TH_FROWN) s_set(ml - 1, my + 1, P_LINE);
        if (t->hollow >= TH_TRUNK && !is_bird) {   /* a trunk: it swings, and lifts when it sings */
            n = 3 + ((t->hollow - TH_TRUNK) >> 5);
            for (k = 0; k <= n; k++) {
                x = SHALF - 1 + (k > 1 ? ((k - 1) * (open ? 3 : frame == 1 ? -1 : 1)) >> 1 : 0); y = my - 1 + (open ? rt_min(k, 2) : k);
                for (i = -1; i < 3; i++) s_one(x + i, y, i < 0 || i > 1 ? P_LINE : k == n ? P_MOUTH : (k & 1) ? P_DARK : P_LIGHT);
            }
        }
        if (!is_bird && t->grit >= TH_TUSKS) for (k = 0; k <= 1 + ((t->grit - TH_TUSKS) >> 4); k++) s_set(ml, my + k, P_WHITE);
    }
    /* 14. the outline, then the aura of slow sounds around it */
    n = 0;
    for (y = 0; y < SW; y++) for (x = 0; x < SW; x++) if (s_at(x, y) == 0 && s_touch(x, y)) list[n++] = (uint16_t)(y * SW + x);
    for (i = 0; i < n; i++) px[list[i]] = P_LINE;
    if (t->sharp <= TH_AURA) {
        int32_t a = TH_AURA + 1 - t->sharp;
        for (y = 0; y < SW - 1; y++)
            for (x = 0; x < SW; x++) {
                int32_t r = 9;
                if (s_at(x, y) != 0 || ((s_mx(x) + y + frame) & 1)) continue;
                for (j = -3; j <= 3; j++) for (i = -3; i <= 3; i++) if (s_solid(x + i, y + j)) r = rt_min(r, rt_max(rt_abs(i), rt_abs(j)));
                if (r <= 3 && (int32_t)rt_hash(s_mx(x), y, seed ^ 55u) < a * 8 - (r - 1) * 230) s_one(x, y, P_AURA);
            }
    }
    if (B.floats) for (x = SHALF - 2 - (trx2 >> 2) + (sp.bob ? 1 : 0); x < SHALF; x++) if (s_at(x, SW - 1) == 0) s_set(x, SW - 1, P_AURA);
}
