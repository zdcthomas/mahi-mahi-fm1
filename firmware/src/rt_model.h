/* SPDX-License-Identifier: GPL-3.0-only */
/* Mahi Mahi: the creature. A genome of 4 x 24 bytes -> an FM voice -> 11 traits -> a type, a name, a body, colours, a beat.
 * A port of the prototype's model (prototype/): tests/mahi/run.sh compares the two bit for bit, so a change
 * here needs the same change there. Integers only. No hardware in it: the tests compile it on a computer. */
#pragma once
#include <stdint.h>
#include "rt_tables.h"

#define RT_FS 44100u
#define RT_BLOCK 32u                            /* envelopes, LFO and pitch run once per 32 frames */
#define NG 24                                   /* genes a slot: 16 make the voice, 8 the rhythm */
#define SLOTS 4                                 /* slot 0 shows, slots 1..3 are hidden (recessive) */
#define DNA (NG * SLOTS)

static uint32_t xorshift(uint32_t s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static int32_t rt_min(int32_t a, int32_t b) { return a < b ? a : b; }
static int32_t rt_max(int32_t a, int32_t b) { return a > b ? a : b; }
static int32_t rt_clamp(int32_t x, int32_t a, int32_t b) { return x < a ? a : x > b ? b : x; }
static int32_t rt_abs(int32_t x) { return x < 0 ? -x : x; }
static int32_t rt_clip(int32_t x) { return x < 0 ? 0 : x > 255 ? 255 : x; }
static int32_t fdiv(int32_t a, int32_t b) { int32_t q = a / b; return a % b && (a < 0) != (b < 0) ? q - 1 : q; }   /* rounds down */
static uint32_t isqrt(uint32_t n)
{
    uint32_t x = 0, b = 1u << 30;
    while (b > n) b >>= 2;
    while (b) { if (n >= x + b) { n -= x + b; x = (x >> 1) + b; } else x >>= 1; b >>= 2; }
    return x;
}

/* ---- the genome */
static void from_seed(uint8_t g[NG], uint32_t seed)
{
    uint32_t s = seed ^ 0x9E3779B9u, i;
    for (i = 0; i < 4u; i++) s = xorshift(s);
    for (i = 0; i < NG; i++) { s = xorshift(s); g[i] = (uint8_t)(s >> 24); }
}
static void wild(uint8_t d[DNA], uint32_t seed)
{
    uint32_t k;
    for (k = 0; k < SLOTS; k++) from_seed(d + k * NG, seed + k * 0x9E3779B1u);
}
static void mutate(uint8_t g[NG], uint32_t count, int32_t spread, uint32_t seed, uint32_t span)
{
    uint32_t s = xorshift(seed | 1u), k;
    for (k = 0; k < count; k++) {
        uint32_t i;
        int32_t d;
        s = xorshift(s); i = s % span;
        s = xorshift(s); d = (int32_t)(s % (uint32_t)(2 * spread + 1)) - spread;
        g[i] = (uint8_t)rt_clip(g[i] + (d == 0 ? 1 : d));
    }
}
static const uint8_t GROUP_OF[NG] = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 0, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3};   /* timbre, envelope, extras, rhythm */

/* A child. Each parent shuffles each group: from the deepest slot up, a gene group changes places with the one above it,
 * 1 time in `odds`. Then one parent wins the group: the child shows the winner's top slot and hides the other parent's
 * top slot, then the second slot of each. shown[k] = the parent (bit 7) and which of its slots (bits 0..1). */
typedef struct { uint32_t s; } rt_rnd_t;
static uint32_t rnd(rt_rnd_t *r, uint32_t n) { r->s = xorshift(r->s); return (r->s >> 8) % n; }
static void inherit(uint8_t out[DNA], const uint8_t *a, const uint8_t *b, uint32_t odds, uint32_t seed, uint8_t shown[4])
{
    rt_rnd_t r = {xorshift(seed | 1u)};
    uint32_t wins = 1u + rnd(&r, 6), k, p, i, j;
    wins += rnd(&r, 2) << 3;                    /* bit k: B wins group k. The voice never comes from one parent only */
    for (k = 0; k < 4u; k++) {
        uint8_t ord[2][4];
        uint32_t w = (wins >> k) & 1u;
        for (p = 0; p < 2u; p++) {
            for (i = 0; i < 4u; i++) ord[p][i] = (uint8_t)i;
            for (i = SLOTS - 1u; i > 0; i--)
                if (rnd(&r, odds) == 0) { uint8_t x = ord[p][i]; ord[p][i] = ord[p][i - 1u]; ord[p][i - 1u] = x; }
        }
        for (i = 0; i < 4u; i++) {              /* winner's top, loser's top, winner's second, loser's second */
            uint32_t from = i & 1u ? 1u - w : w, src = ord[from][i >> 1];
            const uint8_t *par = from ? b : a;
            for (j = 0; j < NG; j++) if (GROUP_OF[j] == k) out[i * NG + j] = par[src * NG + j];
            if (i == 0) shown[k] = (uint8_t)(from << 7 | src);
        }
    }
}

/* ---- genome -> voice */
typedef struct {
    int32_t depthB, depthC, sustain, noise, kAtk, kDec, kRel, kBright, kNoise, kDrop, brightSus;
    uint32_t lfoInc;
    int16_t ratioA, ratioB, ratioC, attackMs, decayMs, releaseMs, brightMs, drop, vibrato, vib64;
    uint8_t algo, feedback;
    int8_t octave;
    uint8_t id;                                 /* which sound of whose: the engine tells a repeated key by it */
} voice_t;

static int32_t coef(int32_t ms) { return rt_min(32767, (int32_t)(3145728000u / ((uint32_t)ms * RT_FS))); }
static void make_voice(voice_t *v, const uint8_t *g)
{
    static const int16_t CAR[8] = {256, 256, 256, 256, 512, 512, 128, 768};
    static const int16_t MOD[16] = {256, 256, 512, 512, 768, 1024, 1280, 1536, 1792, 2048, 128, 361, 707, 896, 1329, 1828};
    static const int8_t OCT[8] = {-2, -1, -1, 0, 0, 0, 0, 1};
    int32_t x;
    v->algo = g[0] % 3u;                        /* 0 stack C>B>A, 1 B+C>A, 2 B>A plus C */
    v->ratioA = CAR[g[1] >> 5];
    v->ratioB = MOD[g[2] >> 4];
    v->ratioC = MOD[g[3] >> 4];
    v->depthB = (g[4] * g[4]) >> 4;             /* Q12: 4096 = 2 pi radians */
    v->depthC = (g[5] * g[5]) >> 5;
    v->feedback = g[6] < 150 ? 0 : (uint8_t)(1 + (g[6] - 150) * 4 / 106);
    x = g[7] - 176;
    v->attackMs = (int16_t)(g[7] < 176 ? 1 + (g[7] >> 4) : 11 + ((x * x) >> 3));
    v->decayMs = (int16_t)(30 + g[8] * g[8] / 22);
    v->sustain = g[9] < 100 ? 0 : (g[9] - 100) * 211;
    v->releaseMs = (int16_t)(20 + g[10] * g[10] / 26);
    v->brightMs = (int16_t)(20 + g[11] * g[11] / 30);
    v->noise = g[12] < 170 ? 0 : (g[12] - 170) * 380;
    v->drop = (int16_t)(g[13] < 190 ? 0 : (g[13] - 190) >> 1);
    v->vibrato = (int16_t)(g[14] < 150 ? 0 : (g[14] - 150) >> 1);
    v->octave = OCT[g[15] >> 5];
    v->kAtk = rt_min(32767, (int32_t)(32767u * RT_BLOCK * 1000u / ((uint32_t)v->attackMs * RT_FS)));
    v->kDec = coef(v->decayMs);
    v->kRel = coef(v->releaseMs);
    v->kBright = coef(v->brightMs);
    v->brightSus = v->sustain ? 8192 + (v->sustain >> 2) : 2048;
    v->kNoise = coef(rt_min(v->decayMs, 140));
    v->kDrop = coef(70);
    v->vib64 = (int16_t)(v->vibrato * 64 / 100);
    v->lfoInc = RT_LFO_INC[g[14] & 3u];
    v->id = 0;
}

/* ---- the beat of a drum creature: 8 genes -> one bar of 16 steps, a velocity or 0 */
typedef struct { uint8_t parts[3][16]; uint8_t swing; int8_t open; } beat_t;

static uint32_t rt_hash(int32_t a, int32_t b, uint32_t c)
{
    uint32_t h = (uint32_t)a * 374761393u + (uint32_t)b * 668265263u + c * (uint32_t)-2048144777;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (h ^ (h >> 16)) & 255u;
}
static void make_beat(beat_t *b, const uint8_t *g)
{
    static const uint16_t SNARES[8] = {0x1010, 0x1010, 0x9010, 0x0100, 0x1410, 0x1048, 0x1090, 0x4810};   /* bit i: step i */
    static const uint8_t HATS[8] = {4, 8, 8, 16, 6, 7, 10, 12};
    static const int8_t OPEN[4] = {14, 6, 10, 2};
    uint8_t *kick = b->parts[0], *snare = b->parts[1], *hat = b->parts[2];
    uint32_t i, n;
    for (i = 0; i < 16u; i++) kick[i] = snare[i] = hat[i] = 0;
    n = 2u + ((g[16] * 5u) >> 8);
    for (i = 0; i < 16u; i++) if ((i * n) % 16u < n) kick[(i + (g[17] >> 6)) & 15u] = 100;
    for (i = 0; i < 16u; i++) if (SNARES[g[18] >> 5] >> i & 1u) { snare[i] = 104; kick[i] = 0; }
    kick[0] = 118;                              /* the bar always starts with the kick */
    n = HATS[g[19] >> 5];
    for (i = 0; i < 16u; i++) if ((i * n) % 16u < n) hat[(i + (g[20] >> 6)) & 15u] = 1;
    for (i = 0; i < 16u; i++) if (hat[i]) hat[i] = i % 4u == 0 ? 62 : i % 4u == 2u ? 74 : 46;
    if (g[22] >= 128)
        for (i = 1; i < 16u; i += 2) if (!snare[i] && !kick[i] && (rt_hash((int32_t)i, g[22], 5) & 3u) == 0) snare[i] = 34;
    b->open = g[23] >= 128 ? OPEN[(g[23] >> 5) & 3u] : -1;
    if (b->open >= 0) hat[b->open] = 84;
    b->swing = g[21] < 128 ? 0 : (uint8_t)((g[21] - 128) >> 1);   /* 0..63 of 256 of a step */
}

/* one drum voice gives the voices of a kit: kick, snare, hat, open hat. note[] = the key each one plays */
static void kit_part(voice_t *k, const voice_t *v, int32_t decay, int32_t drop, int32_t drop_ms, int32_t noise)
{
    *k = *v;
    k->sustain = 0; k->octave = 0; k->vib64 = 0; k->brightSus = 2048; k->kAtk = 32767;
    k->decayMs = (int16_t)decay; k->drop = (int16_t)drop; k->noise = noise;
    k->kDec = coef(decay); k->kRel = coef(60); k->kBright = coef(rt_min(k->brightMs, decay));
    k->kNoise = coef(decay * 2); k->kDrop = coef(drop_ms);
}
static void make_kit(voice_t k[4], uint8_t note[4], const voice_t *v)
{
    int32_t low = v->octave < 0 ? -v->octave * 2 : 0, hit = rt_clip(v->decayMs), i;
    kit_part(&k[0], v, 160 + hit, rt_max(18, v->drop), 80, v->noise >> 3);
    k[0].ratioA = 256; k[0].depthB = v->depthB >> 1; k[0].depthC = v->algo == 2 ? v->depthC >> 1 : v->depthC >> 2;
    kit_part(&k[1], v, 90 + (hit >> 1), 7, 40, rt_max(20000, v->noise));
    kit_part(&k[2], v, 36 + (hit >> 4), 0, 60, 26000);
    kit_part(&k[3], v, 190 + (hit >> 1), 0, 60, 26000);
    for (i = 2; i < 4; i++) { k[i].ratioB = 1829; k[i].depthB = 2600; k[i].algo = 1; }
    note[0] = (uint8_t)(34 - low); note[1] = (uint8_t)(54 - low); note[2] = note[3] = 88;
}

/* ---- voice -> traits (0..255 each): what the ear notices. The type, the name and the body read only these */
typedef struct { uint8_t bright, metal, sharp, length, noise, motion, weight, grit, hold, hollow, sweep; } traits_t;
#define NTRAIT 11
static int harmonic(int32_t r) { return r % 128 == 0; }
static void make_traits(traits_t *t, const voice_t *v)
{
    int32_t raw = (v->depthB * v->ratioB) >> 8, metal;
    if (v->algo != 2) raw += (v->depthC * v->ratioC) >> 8;
    metal = harmonic(v->ratioB) ? 0 : v->depthB >> 3;
    if (!harmonic(v->ratioC)) metal += v->algo == 2 ? 70 + (v->depthC >> 3) : v->depthC >> 3;
    t->bright = (uint8_t)rt_clip((int32_t)isqrt((uint32_t)raw * 2u) + v->feedback * 18 + (v->octave + 2) * 14 + (v->ratioA >= 512 ? 24 : 0) - (v->brightMs < 80 ? 25 : 0));
    t->metal = (uint8_t)rt_clip(metal);
    t->sharp = (uint8_t)rt_clip(255 - (int32_t)isqrt((uint32_t)v->attackMs * 400u) + (v->drop ? 30 : 0));
    t->length = (uint8_t)rt_clip((v->sustain ? 110 + (v->sustain >> 9) : 0) + (int32_t)isqrt((uint32_t)v->decayMs) * 2 + (int32_t)isqrt((uint32_t)v->releaseMs));
    t->noise = (uint8_t)rt_clip(v->noise >> 7);
    t->motion = (uint8_t)rt_clip(v->vibrato * 5);
    t->weight = (uint8_t)rt_clip((1 - v->octave) * 70 + (v->ratioA == 128 ? 50 : 0) + (v->drop > 12 ? 40 : 0));
    t->grit = (uint8_t)rt_clip(v->feedback * 55 + (v->noise >> 9));
    t->hold = v->sustain ? (uint8_t)(40 + ((v->sustain * 215) >> 15)) : 0;
    t->hollow = v->ratioB % (2 * v->ratioA) ? 0 : (uint8_t)rt_clip((v->depthB >> 4) - (v->algo != 2 && v->ratioC % (2 * v->ratioA) ? v->depthC >> 5 : 0));
    t->sweep = (uint8_t)((rt_clip(255 - (int32_t)isqrt((uint32_t)v->brightMs * 30u)) * rt_min(256, raw >> 3)) >> 8);
}
static int32_t apart(const traits_t *a, const traits_t *b)
{
    const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b;
    int32_t n = 0, i;
    for (i = 0; i < NTRAIT; i++) n += rt_abs(x[i] - y[i]);
    return n;
}

enum { DRUM, BELL, PAD, BASS, PLUCK, BUZZ, LEAD, KEYS, NTYPE };
static const char *const TYPE_NAME[NTYPE] = {"DRUM", "BELL", "PAD", "BASS", "PLUCK", "BUZZ", "LEAD", "KEYS"};
static uint32_t make_type(const voice_t *v, const traits_t *t)
{
    if (v->drop >= 8 && t->length < 120 && t->sharp >= 120) return DRUM;
    if (t->metal >= 100 && t->length >= 90) return BELL;
    if (t->sharp < 110) return PAD;
    if (t->weight >= 170) return BASS;
    if (t->length < 80) return PLUCK;
    if (t->grit >= 150 || t->noise >= 150) return BUZZ;
    if (t->motion >= 100) return LEAD;
    return KEYS;
}

/* ---- the name, in capitals: hard sounds for a sharp attack, thin vowels for a bright sound */
#define NAME_MAX 20
static void make_name(char *out, const uint8_t *g, const traits_t *t)
{
    static const char HARD[7][4] = {"K", "T", "Z", "P", "TCH", "V", "X"}, SOFT[7][4] = {"M", "B", "L", "N", "W", "G", "D"};
    static const char THIN[5][4] = {"I", "E", "EE", "AI", "I"}, FULL[5][4] = {"O", "U", "OO", "A", "AU"};
    static const char METAL[3][4] = {"NG", "NK", "LL"}, NOISE[3][4] = {"SH", "SS", "F"}, GRIT[3][4] = {"RR", "GG", "X"};
    uint32_t s = xorshift(g[0] | (uint32_t)g[3] << 8 | (uint32_t)g[8] << 16 | (uint32_t)g[15] << 24 | 1u), n = t->length >= TH_LONG_NAME ? 3 : 2, i;
    const char *p;
#define RT_PUT(a, m) do { s = xorshift(s); for (p = (a)[s % (m)]; *p; ) *out++ = *p++; } while (0)
    for (i = 0; i < n; i++) {
        s = xorshift(s);
        if ((s & 255u) < t->sharp) RT_PUT(HARD, 7u); else RT_PUT(SOFT, 7u);
        s = xorshift(s);
        if ((s & 255u) < t->bright) RT_PUT(THIN, 5u); else RT_PUT(FULL, 5u);
    }
    if (t->metal >= TH_END_METAL) RT_PUT(METAL, 3u);
    else if (t->noise >= TH_END_NOISE) RT_PUT(NOISE, 3u);
    else if (t->grit >= TH_END_GRIT) RT_PUT(GRIT, 3u);
#undef RT_PUT
    *out = 0;
}

/* ---- the colours: 12, RGB565 */
enum { P_NONE, P_LINE, P_DARK, P_BODY, P_LIGHT, P_ACCENT, P_WHITE, P_PUPIL, P_AURA, P_SPOT, P_MOUTH, P_WING, NPAL };
static uint16_t rt_rgb(int32_t r, int32_t g, int32_t b) { return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3); }
static uint16_t rt_hsv(int32_t h, int32_t s, int32_t v)
{
    int32_t i, f, p, q, u;
    h = ((h % 360) + 360) % 360;
    i = h / 60; f = (h % 60) * 255 / 60;
    p = (v * (255 - s)) >> 8; q = (v * (255 - ((s * f) >> 8))) >> 8; u = (v * (255 - ((s * (255 - f)) >> 8))) >> 8;
    switch (i) {
    case 0: return rt_rgb(v, u, p);
    case 1: return rt_rgb(q, v, p);
    case 2: return rt_rgb(p, v, u);
    case 3: return rt_rgb(p, q, v);
    case 4: return rt_rgb(u, p, v);
    default: return rt_rgb(v, p, q);
    }
}
static void make_palette(uint16_t pal[NPAL], const uint8_t *g, const traits_t *t)
{
    static const int16_t HUES[9] = {275, 245, 218, 196, 160, 95, 50, 26, 0};
    int32_t jit = (int32_t)(rt_hash(g[1], g[6], g[12]) & 15u) - 8, i = t->bright >> 5;
    int32_t hue = HUES[i] + (((HUES[i + 1] - HUES[i]) * (t->bright & 31)) >> 5) + jit;
    int32_t sat = rt_clip(215 - ((t->metal * 160) >> 8)), val = 150 + (t->bright >> 2);
    pal[P_NONE] = 0;
    pal[P_LINE] = rt_hsv(hue + 12, sat, (val * 70) >> 8);
    pal[P_DARK] = rt_hsv(hue + 8, sat, (val * 160) >> 8);
    pal[P_BODY] = rt_hsv(hue, sat, val);
    pal[P_LIGHT] = rt_hsv(hue - 6, (sat * 170) >> 8, rt_min(255, val + 45));
    pal[P_ACCENT] = t->metal >= TH_FACETS ? rt_hsv(46, 130, 240) : rt_hsv(hue + 160, 220, 245);
    pal[P_WHITE] = rt_rgb(240, 244, 232);
    pal[P_PUPIL] = rt_rgb(24, 20, 40);
    pal[P_AURA] = rt_hsv(hue, sat >> 1, (val * 120) >> 8);
    pal[P_SPOT] = rt_hsv(hue + 24, sat, (val * 110) >> 8);
    pal[P_MOUTH] = rt_rgb(128, 20, 40);
    pal[P_WING] = rt_hsv(hue - 12, (sat * 120) >> 8, (val * 190) >> 8);
}

/* ---- the creature without its picture (rt_sprite.h draws that) */
typedef struct {
    uint8_t dna[DNA];
    voice_t v;
    traits_t t;
    beat_t beat;                                /* only a drum creature plays it */
    uint16_t pal[NPAL];
    char name[NAME_MAX];
    uint8_t type;
} creature_t;
static void creature_sound(creature_t *c)       /* dna -> the parts that a choice between candidates needs */
{
    make_voice(&c->v, c->dna);
    make_traits(&c->t, &c->v);
    c->type = (uint8_t)make_type(&c->v, &c->t);
    make_name(c->name, c->dna, &c->t);
}
static void creature_make(creature_t *c)
{
    creature_sound(c);
    make_beat(&c->beat, c->dna);
    make_palette(c->pal, c->dna, &c->t);
}
