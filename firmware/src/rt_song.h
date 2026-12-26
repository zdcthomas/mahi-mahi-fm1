/* SPDX-License-Identifier: GPL-3.0-only */
/* Mahi Mahi: the sound. The FM voices, and six tracks of loops with one creature each.
 * song_run() is the audio interrupt's work, 32 frames at a time. The main loop changes notes and loops between
 * SONG_LOCK() and SONG_UNLOCK() (the app makes these hold the interrupt off for some microseconds).
 * A port of the prototype's engine and song: tests/mahi plays the same actions through both, and the samples
 * must be equal. */
#pragma once
#include "rt_model.h"
#ifndef SONG_LOCK
#define SONG_LOCK() ((void)0)
#define SONG_UNLOCK() ((void)0)
#endif
#ifndef RT_POOL
#define RT_POOL
#endif

/* ---- the FM voices */
#ifndef NV
#define NV 24                                   /* voices */
#endif
enum { ST_ATTACK, ST_DECAY, ST_RELEASE = 3, ST_OFF = 4 };
typedef struct {
    voice_t v;                                  /* a copy: a track may change its creature while this note rings */
    uint32_t pA, pB, pC, lfo;
    int32_t f1, f2, amp, bright, nenv, drop, vel;
    uint8_t stage, owner, key, midi;
} synth_t;
static synth_t synth[NV];
static volatile uint32_t nv_use = NV;           /* the voices in use (the app gives up some when the interrupt runs long) */
static int32_t nz = 0x12345678;
static uint32_t steals;
static int16_t sin_ram[4096];                   /* the table in RAM: no wait for the flash in the inner loop */

static void engine_init(void)
{
    uint32_t i;
    for (i = 0; i < 4096u; i++) sin_ram[i] = RT_SIN[i];
    for (i = 0; i < NV; i++) synth[i].stage = ST_OFF;
}
static int32_t voice_cost(const synth_t *s) { return (s->stage == ST_RELEASE ? 0 : 40000) + (s->stage == ST_ATTACK ? 40000 : 0) + s->amp; }
static void note_on(uint32_t owner, const voice_t *v, int32_t key, int32_t vel)
{
    /* the same key again: its own voice starts again. Else a free voice. Else the quietest one, let-go notes first */
    synth_t *best = 0, *s, *end = synth + nv_use;
    for (s = synth; s < end; s++)
        if (s->stage < ST_OFF && s->owner == owner && s->key == key && s->v.id == v->id) {
            s->stage = ST_ATTACK; s->vel = vel; s->bright = s->nenv = s->drop = 32767;
            return;
        }
    for (s = synth; s < end; s++) if (s->stage == ST_OFF) { best = s; break; }
    if (!best) {
        for (s = synth; s < end; s++) if (!best || voice_cost(s) < voice_cost(best)) best = s;
        if (best->amp > 1600) steals++;         /* only the cuts that you can hear */
    }
    best->v = *v;
    best->owner = (uint8_t)owner; best->key = (uint8_t)key; best->vel = vel;
    best->midi = (uint8_t)rt_clamp(key + 12 * v->octave, 0, 127);
    best->pA = best->pB = best->pC = best->lfo = 0;
    best->f1 = best->f2 = best->amp = 0;
    best->bright = best->nenv = best->drop = 32767;
    best->stage = ST_ATTACK;
}
static void note_off(uint32_t owner, int32_t key)
{
    synth_t *s;
    for (s = synth; s < synth + NV; s++) if (s->owner == owner && s->key == key && s->stage < ST_RELEASE) s->stage = ST_RELEASE;
}
static void all_off(uint32_t owner)
{
    synth_t *s;
    for (s = synth; s < synth + NV; s++) if (s->stage < ST_RELEASE && s->owner == owner) s->stage = ST_RELEASE;
}
static int sounding(uint32_t owner)
{
    synth_t *s;
    for (s = synth; s < synth + NV; s++) if (s->stage < ST_OFF && s->owner == owner && s->amp > 600) return 1;
    return 0;
}

static uint32_t voice_inc(uint32_t base, int32_t ratio, uint32_t f)
{
    uint32_t x = (uint32_t)(((uint64_t)base * (uint32_t)ratio) >> 8);
    uint64_t y = ((uint64_t)x * f) >> 16;
    return y > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)y;
}
/* the inner loop, once per algorithm: OSC makes `a` from the three phases */
#define VOICE_LOOP(OSC)                                                                             \
    for (i = 0; i < RT_BLOCK; i++) {                                                                \
        int32_t c = sin_ram[(pC + (uint32_t)(f1 + f2) * fb) >> 20], a, smp;                         \
        f2 = f1; f1 = c;                                                                            \
        OSC;                                                                                        \
        pA += iA; pB += iB; pC += iC;                                                               \
        smp = (a * amp) >> 15;                                                                      \
        if (nAmp) { r ^= (int32_t)((uint32_t)r << 13); r ^= (int32_t)((uint32_t)r >> 17); r ^= (int32_t)((uint32_t)r << 5); smp += ((r >> 16) * nAmp) >> 15; } \
        out[i] += (smp * gain) >> 9;                                                                \
    }
#define SINE(p) sin_ram[(uint32_t)(p) >> 20]
static void render_voice(synth_t *s, int32_t *out)   /* adds RT_BLOCK frames, mono */
{
    static const uint32_t FB[5] = {0, 1u << 12, 1u << 13, 1u << 14, 1u << 15};
    const voice_t *v = &s->v;
    uint32_t t, f, base, iA, iB, iC, pA, pB, pC, fb = FB[v->feedback], i;
    int32_t tri, off, amp, dB, dC, nAmp, gain, f1, f2, r;
    if (s->stage == ST_ATTACK) { s->amp += v->kAtk; if (s->amp >= 32767) { s->amp = 32767; s->stage = ST_DECAY; } }
    else if (s->stage == ST_DECAY) { s->amp += ((v->sustain - s->amp) * v->kDec) >> 15; if (!v->sustain && s->amp < 33) s->stage = ST_OFF; }
    else if (s->stage == ST_RELEASE) { s->amp -= ((s->amp * v->kRel) >> 15) + 1; if (s->amp < 33) s->stage = ST_OFF; }
    if (s->stage == ST_OFF) return;
    s->bright += ((v->brightSus - s->bright) * v->kBright) >> 15;
    s->nenv += (((v->sustain >> 1) - s->nenv) * v->kNoise) >> 15;
    s->drop -= (s->drop * v->kDrop) >> 15;
    s->lfo += v->lfoInc;
    t = s->lfo >> 16; tri = t < 32768u ? (int32_t)t * 2 - 32768 : (int32_t)(65535u - t) * 2 - 32768;
    off = ((v->drop * 64 * s->drop) >> 15) + ((v->vib64 * tri) >> 15);
    f = (uint32_t)RT_SEMI[rt_clamp(off - RT_SEMI_LO, 0, RT_SEMI_N - 1)];
    base = RT_NOTE_INC[s->midi];
    iA = voice_inc(base, v->ratioA, f); iB = voice_inc(base, v->ratioB, f); iC = voice_inc(base, v->ratioC, f);
    dB = (v->depthB * s->bright) >> 15; dC = v->algo == 2 ? v->depthC : (v->depthC * s->bright) >> 15;
    amp = s->amp; nAmp = (((v->noise * s->nenv) >> 15) * amp) >> 15; gain = s->vel + 28;
    pA = s->pA; pB = s->pB; pC = s->pC; f1 = s->f1; f2 = s->f2; r = nz;
    if (v->algo == 0) {
        dB *= 32; dC *= 32;
        VOICE_LOOP(a = SINE(pB + (uint32_t)(c * dC)); a = SINE(pA + (uint32_t)a * (uint32_t)dB))
    } else if (v->algo == 1) {
        VOICE_LOOP(a = SINE(pA + (uint32_t)(SINE(pB) * dB + c * dC) * 32u))
    } else {
        dB *= 32;
        VOICE_LOOP(a = (SINE(pA + (uint32_t)SINE(pB) * (uint32_t)dB) + ((c * dC) >> 12)) >> 1)
    }
    s->pA = pA; s->pB = pB; s->pC = pC; s->f1 = f1; s->f2 = f2; nz = r;
}
static void render(int32_t out[RT_BLOCK])
{
    synth_t *s;
    for (s = synth; s < synth + NV; s++) if (s->stage != ST_OFF) render_voice(s, out);
}

/* ---- the tracks. A tick is 1/384 bar */
#define TICKS 384
#define STEP 24
#define TEAM 6
#define MAXEV 256                               /* notes in one loop: 4 bars of 16 steps with 4 notes each */
#define NUNDO 4                                 /* copies of a loop, for Undo */
#define LIVE(i) ((uint32_t)(i) + TEAM)          /* the owner of the notes that the player holds; 0..5: the loop's notes */
#define OWN_CLICK 12u
typedef struct { uint16_t t, len; int32_t born; uint8_t note, vel; int8_t part; uint8_t pad; } ev_t;   /* part -1: a note. len 0: the key is still down */
typedef struct { ev_t ev[MAXEV]; int16_t n; uint8_t bars, shape, kit; } loop_copy_t;
typedef struct { voice_t v[4]; uint8_t note[4]; beat_t beat; uint8_t kind; } cast_t;   /* what a creature gives a track. kind: 0 nobody, 1 notes, 2 a drum kit */
enum { NOBODY, NOTES, KIT };
typedef struct {
    cast_t cast, next;
    volatile uint8_t next_on, casts;            /* next waits for the bar; counts the changes */
    uint8_t mute, bars, shape, other;           /* shape: the chord of one key, or how much of its own beat a drum plays */
    int8_t oct;
    uint8_t npast, pen;                         /* copies for Undo; the note that a new step gets */
    int16_t level, n;
    uint32_t mark;
    volatile uint32_t hit, hits;                /* the drum parts that sounded last (bits), and how many times */
    ev_t ev[MAXEV];
} track_t;
static struct {
    volatile uint32_t on, rec, armed;
    volatile int32_t tick;
    int32_t left, bpm;
    uint32_t scale, pass;
} song;
static track_t track[TEAM] RT_POOL;
static loop_copy_t past[TEAM][NUNDO] RT_POOL;
#define NOFFS 64
static struct { int32_t at; uint8_t owner, note; } offs[NOFFS];
static uint32_t noffs;

static const uint8_t BARS[3] = {1, 2, 4};
#define NSHAPE 5
#define NBEAT 4
#define NSCALE 11
static const char *const SHAPE_NAME[NSHAPE] = {"NOTE", "OCTAVE", "FIFTH", "TRIAD", "SEVENTH"};
static const char *const BEAT_NAME[NBEAT] = {"FULL", "NO HATS", "KICK ONLY", "OFF"};
static const char *const SCALE_NAME[NSCALE] = {"FREE", "C MAJ", "A MIN", "G MAJ", "E MIN", "F MAJ", "D MIN", "D MAJ", "B MIN", "BB MAJ", "G MIN"};
static const uint8_t SCALE_ROOT[NSCALE] = {0, 0, 0, 7, 7, 5, 5, 2, 2, 10, 10};   /* of the major scale with the same notes */
static int in_scale(int32_t m, uint32_t scale) { return !scale || (0xAB5u >> ((uint32_t)(m + 24 - SCALE_ROOT[scale]) % 12u) & 1u); }
/* one key -> the notes of a chord, stacked in the scale */
static uint32_t chord(uint8_t out[4], int32_t key, uint32_t shape, uint32_t scale)
{
    static const int8_t FREE[NSHAPE][4] = {{0}, {0, 12}, {0, 7}, {0, 4, 7}, {0, 4, 7, 11}}, IN[NSHAPE][4] = {{0}, {0, 7}, {0, 4}, {0, 2, 4}, {0, 2, 4, 6}};
    static const uint8_t N[NSHAPE] = {1, 2, 2, 3, 4};
    uint32_t i;
    if (scale) while (!in_scale(key, scale)) key--;   /* a key outside the scale plays the note below it */
    for (i = 0; i < N[shape]; i++) {
        int32_t m = key, n = IN[shape][i];
        if (!scale) m += FREE[shape][i]; else while (n) if (in_scale(++m, scale)) n--;
        out[i] = (uint8_t)rt_clamp(m, 0, 127);
    }
    return N[shape];
}
static int32_t scale_move(int32_t note, int32_t d, uint32_t scale)   /* d steps up or down in the scale */
{
    int32_t up = d < 0 ? -1 : 1, n = d < 0 ? -d : d;
    while (n) { note += up; if (in_scale(note, scale)) n--; }
    return note;
}
static int32_t levelled(int32_t vel, const track_t *tr) { return (vel + 28) * tr->level / 100 - 28; }   /* the engine's gain is vel + 28 */

static void song_init(void)
{
    uint32_t i;
    engine_init();
    song.bpm = 100; song.scale = 2; song.pass = 0; song.on = song.rec = song.armed = 0; song.tick = 0; song.left = 0;
    noffs = 0;
    for (i = 0; i < TEAM; i++) {
        track_t *t = &track[i];
        t->cast.kind = NOBODY; t->next_on = 0; t->mute = 0; t->bars = 2; t->shape = t->other = 0; t->oct = 0; t->npast = 0; t->pen = 60;
        t->level = 80; t->n = 0; t->mark = 0; t->hit = t->hits = 0;
    }
}
/* a creature -> what a track needs of it. Each cast has its own ids, so an old note is never taken for a new one */
static void cast_make(cast_t *k, const creature_t *c, uint32_t uid)
{
    uint32_t i;
    k->kind = NOBODY;
    if (!c) return;
    if (c->type == DRUM) { make_kit(k->v, k->note, &c->v); k->beat = c->beat; k->kind = KIT; }
    else { k->v[0] = c->v; k->kind = NOTES; }
    for (i = 0; i < 4u; i++) k->v[i].id = (uint8_t)(uid << 2 | i);
}
static void track_swap(track_t *tr) { uint8_t x = tr->shape; tr->shape = tr->other; tr->other = x; }
static void song_cast(uint32_t i, const cast_t *k)   /* another creature takes the track; the loop stays. (locked, or in the ISR) */
{
    track_t *tr = &track[i];
    all_off(i);
    tr->next_on = 0;
    if (k->kind == NOBODY ? tr->cast.kind == KIT : (k->kind == KIT) != (tr->cast.kind == KIT)) track_swap(tr);   /* one setting for notes, one for beats */
    tr->cast = *k;
    tr->casts++;
}
static void song_start(void)
{
    uint32_t i;
    int32_t k;
    song.tick = -1; song.left = 0; noffs = 0;
    for (i = 0; i < TEAM; i++) for (k = 0; k < track[i].n; k++) track[i].ev[k].born = -1;
    song.on = 1;
}
static void song_stop(void)
{
    uint32_t i;
    song.on = song.rec = song.armed = 0; noffs = 0;
    for (i = 0; i < TEAM; i++) { all_off(i); if (track[i].next_on) song_cast(i, &track[i].next); }
}
static void hit_part(uint32_t owner, const cast_t *k, uint32_t part, int32_t vel) { note_on(owner, &k->v[part], k->note[part], vel); }   /* 0 kick, 1 snare, 2 hat, 3 open hat */
static void track_hit(track_t *tr, uint32_t bits) { tr->hit = bits; tr->hits++; }
/* the creature's own beat: the velocity of a part on a step of the bar */
static int32_t beat_vel(const track_t *tr, int32_t p, int32_t st)
{
    int32_t src = p > 2 ? 2 : p;
    if (tr->cast.kind != KIT || src > 2 - tr->shape || (src == 2 && (p == 3) != (st == tr->cast.beat.open))) return 0;
    return tr->cast.beat.parts[src][st];
}
static void song_tick(void)
{
    int32_t i, k, tick = song.tick;
    for (i = (int32_t)noffs - 1; i >= 0; i--)
        if (offs[i].at <= tick) {
            note_off(offs[i].owner, offs[i].note);
            for (k = i; k < (int32_t)noffs - 1; k++) offs[k] = offs[k + 1];
            noffs--;
        }
    for (i = 0; i < TEAM; i++) {
        track_t *tr = &track[i];
        int32_t lt, st, late;
        if (tr->next_on && tick % TICKS == 0) song_cast((uint32_t)i, &tr->next);   /* a guest changes places on the bar */
        if (tr->mute || tr->cast.kind == NOBODY) continue;
        lt = tick % (tr->bars * TICKS);
        for (k = 0; k < tr->n; k++) {
            const ev_t *e = &tr->ev[k];
            if (e->t != lt || !e->len || tick <= e->born) continue;   /* born: the player just played this one by hand */
            if (e->part >= 0) {
                if (tr->cast.kind == KIT) { hit_part((uint32_t)i, &tr->cast, (uint32_t)e->part, levelled(e->vel, tr)); track_hit(tr, 1u << rt_min(e->part, 2)); }
            } else if (tr->cast.kind == NOTES) {
                note_on((uint32_t)i, &tr->cast.v[0], e->note, levelled(e->vel, tr));
                if (noffs == NOFFS) { note_off(offs[0].owner, offs[0].note); for (st = 0; st < NOFFS - 1; st++) offs[st] = offs[st + 1]; noffs--; }
                offs[noffs].at = tick + e->len; offs[noffs].owner = (uint8_t)i; offs[noffs++].note = e->note;
            }
        }
        if (tr->cast.kind == KIT && tr->shape < 3) {   /* a drum creature plays its own bar */
            st = (lt / STEP) & 15; late = st & 1 ? (tr->cast.beat.swing * STEP) >> 8 : 0;
            if (lt % STEP == late) {
                uint32_t hit = 0;
                for (k = 0; k < 4; k++) {
                    int32_t vel = beat_vel(tr, k, st);
                    if (vel) { hit_part((uint32_t)i, &tr->cast, (uint32_t)k, levelled(vel, tr)); hit |= 1u << rt_min(k, 2); }
                }
                if (hit) track_hit(tr, hit);
            }
        }
    }
}
static void song_run(int32_t out[RT_BLOCK])     /* the audio interrupt: 32 more frames */
{
    if (song.on) {
        song.left -= (int32_t)(RT_BLOCK << 8);
        while (song.left <= 0) { song.left += (int32_t)(RT_FS * 60u * 256u / ((uint32_t)song.bpm * 96u)); song.tick++; song_tick(); }
    }
    render(out);
}

/* ---- the loops (main loop; each function that changes a loop locks by itself) */
#define MARK_NONE 0u
static void ev_add(track_t *tr, int32_t t, int32_t len, int32_t note, int32_t part, int32_t vel, int32_t born)
{
    ev_t *e = &tr->ev[tr->n];
    if (tr->n >= MAXEV) return;
    e->t = (uint16_t)t; e->len = (uint16_t)len; e->note = (uint8_t)note; e->part = (int8_t)part; e->vel = (uint8_t)vel; e->born = born;
    tr->n++;
}
static void ev_del(track_t *tr, int32_t k) { for (; k < tr->n - 1; k++) tr->ev[k] = tr->ev[k + 1]; tr->n--; }
/* a copy of the loop before each take or edit. The same mark again (one take, turns on one step): no new copy */
static void song_mark(uint32_t i, uint32_t mark)
{
    track_t *tr = &track[i];
    loop_copy_t *c;
    uint32_t j;
    int32_t k;
    if (mark && tr->mark == mark) return;
    tr->mark = mark;
    if (tr->npast == NUNDO) { for (j = 0; j + 1u < NUNDO; j++) past[i][j] = past[i][j + 1u]; tr->npast--; }
    c = &past[i][tr->npast++];
    for (k = 0; k < tr->n; k++) c->ev[k] = tr->ev[k];
    c->n = tr->n; c->bars = tr->bars; c->shape = tr->shape; c->kit = tr->cast.kind == KIT;
}
static int song_undo(uint32_t i)
{
    track_t *tr = &track[i];
    const loop_copy_t *c;
    int32_t k;
    tr->mark = MARK_NONE;
    if (!tr->npast) return 0;
    c = &past[i][--tr->npast];
    SONG_LOCK();
    for (k = 0; k < c->n; k++) { tr->ev[k] = c->ev[k]; if (!tr->ev[k].len) tr->ev[k].len = STEP; }
    tr->n = c->n; tr->bars = c->bars;
    if (c->kit == (tr->cast.kind == KIT)) tr->shape = c->shape;
    SONG_UNLOCK();
    return 1;
}
/* the player presses (notes or a drum part) and lets go. While REC is on it goes into the loop. A take is known by the
 * place of its first event: `born` and `t` find the same events again when the key comes up */
typedef struct { int32_t now, born; uint16_t t, L; uint8_t n, on, track; uint8_t note[4]; } take_t;
static void song_down(take_t *h, uint32_t i, const uint8_t *notes, uint32_t n, int32_t part, int32_t vel)
{
    track_t *tr = &track[i];
    uint32_t k;
    int32_t at;
    h->on = 0;
    if (song.armed) { song.armed = 0; song.rec = 1; song.pass++; if (!song.on) { SONG_LOCK(); song_start(); SONG_UNLOCK(); } }
    if (!song.rec) return;
    song_mark(i, 0x8000u + song.pass);
    SONG_LOCK();
    h->now = rt_max(0, song.tick);
    at = (h->now + STEP / 2) / STEP * STEP;     /* the nearest 16th */
    h->L = (uint16_t)(tr->bars * TICKS); h->t = (uint16_t)(at % h->L); h->born = at; h->track = (uint8_t)i; h->on = 1;
    h->n = (uint8_t)(part >= 0 ? 0 : n);
    if (part >= 0) ev_add(tr, h->t, STEP, 0, part, vel, at);
    else for (k = 0; k < n; k++) { h->note[k] = notes[k]; ev_add(tr, h->t, 0, notes[k], -1, vel, at); }
    SONG_UNLOCK();
}
static void song_up(take_t *h)
{
    track_t *tr = &track[h->track];
    uint32_t k;
    int32_t j, len;
    if (!h->on) return;
    h->on = 0;
    SONG_LOCK();
    len = rt_max(STEP >> 1, rt_min(h->L - 1, rt_max(0, song.tick) - h->now));
    for (k = 0; k < h->n; k++)
        for (j = 0; j < tr->n; j++) {
            ev_t *e = &tr->ev[j];
            if (!e->len && e->part < 0 && e->t == h->t && e->born == h->born && e->note == h->note[k]) { e->len = (uint16_t)len; break; }
        }
    SONG_UNLOCK();
}
static void song_bars(uint32_t i, uint32_t bars)   /* a longer loop repeats what is there */
{
    track_t *tr = &track[i];
    int32_t L = tr->bars * TICKS, k, r, n = 0;
    SONG_LOCK();
    if (bars > tr->bars) {
        for (k = 0; k < tr->n; k++) if (tr->ev[k].t < L) { tr->ev[n] = tr->ev[k]; tr->ev[n++].born = -1; }
        tr->n = (int16_t)n;
        for (r = 1; r < (int32_t)bars / tr->bars; r++)
            for (k = 0; k < n && tr->n < MAXEV; k++) { tr->ev[tr->n] = tr->ev[k]; tr->ev[tr->n++].t = (uint16_t)(tr->ev[k].t + r * L); }
    }
    tr->bars = (uint8_t)bars;
    SONG_UNLOCK();
}

/* ---- the step sequencer: the same loops as 16 steps to the bar. `at` counts steps from the start of the loop */
static int32_t step_of(const track_t *tr, const ev_t *e) { return ((e->t + STEP / 2) / STEP) % (tr->bars * 16); }
static int step_is(const track_t *tr, const ev_t *e, int32_t at, int32_t part)   /* part -1: every part */
{
    if (e->t >= tr->bars * TICKS || step_of(tr, e) != at) return 0;
    return tr->cast.kind == KIT ? e->part >= 0 && (part < 0 || e->part == part) : e->part < 0;
}
static int32_t step_find(const track_t *tr, int32_t at, int32_t part, int32_t from)   /* the next event of a step, or -1 */
{
    for (; from < tr->n; from++) if (step_is(tr, &tr->ev[from], at, part)) return from;
    return -1;
}
static int32_t step_time(const track_t *tr, int32_t at) { return at * STEP + ((at & 1) && tr->cast.kind == KIT ? (tr->cast.beat.swing * STEP) >> 8 : 0); }
static int32_t step_clear_(track_t *tr, int32_t at, int32_t part)
{
    int32_t k, n = 0;
    for (k = tr->n - 1; k >= 0; k--) if (step_is(tr, &tr->ev[k], at, part)) { ev_del(tr, k); n++; }
    return n;
}
static int32_t step_clear(uint32_t i, int32_t at, int32_t part) { int32_t n; SONG_LOCK(); n = step_clear_(&track[i], at, part); SONG_UNLOCK(); return n; }
/* the first edit of a drum creature's own beat writes that beat into the loop. After that, every hit is the player's */
static void step_own(uint32_t i)
{
    track_t *tr = &track[i];
    int32_t at, p, v;
    if (tr->cast.kind != KIT || tr->shape > 2) return;
    SONG_LOCK();
    for (at = 0; at < tr->bars * 16; at++)
        for (p = 0; p < 4; p++) { v = beat_vel(tr, p, at & 15); if (v && step_find(tr, at, p, 0) < 0) ev_add(tr, step_time(tr, at), STEP, 0, p, v, -1); }
    tr->shape = 3;
    SONG_UNLOCK();
}
static int step_hit(uint32_t i, int32_t at, int32_t part, int32_t vel)   /* drums: on or off */
{
    track_t *tr = &track[i];
    song_mark(i, MARK_NONE); step_own(i);
    if (step_clear(i, at, part)) return 0;
    SONG_LOCK(); ev_add(tr, step_time(tr, at), STEP, 0, part, vel, -1); SONG_UNLOCK();
    return 1;
}
static void step_notes(uint32_t i, int32_t at, const uint8_t *notes, uint32_t n, int32_t vel, int32_t len)
{
    track_t *tr = &track[i];
    uint32_t k;
    SONG_LOCK();
    step_clear_(tr, at, -1);
    for (k = 0; k < n; k++) ev_add(tr, step_time(tr, at), len, notes[k], -1, vel, -1);
    SONG_UNLOCK();
}

/* ---- visitors: a new creature for a place in the team */
typedef struct { int32_t n, pitch, len; } habit_t;
static void habit(habit_t *h, const track_t *tr)   /* how the player uses a track: the mean pitch and length of its notes */
{
    int32_t k;
    h->n = h->pitch = h->len = 0;
    for (k = 0; k < tr->n; k++) {
        const ev_t *e = &tr->ev[k];
        if (e->part < 0 && e->t < tr->bars * TICKS) { h->n++; h->pitch += e->note; h->len += e->len ? e->len : STEP; }
    }
    if (h->n) { h->pitch /= h->n; h->len /= h->n; }
}
/* how badly a sound fits that use. Low notes want weight, long notes want hold, short notes want a sharp start */
static int32_t misfit(const habit_t *h, const traits_t *t)
{
    int32_t bad = rt_max(0, t->noise - 60) + (rt_max(0, t->metal - 60) >> 1);
    if (!h || !h->n) return bad;
    if (h->pitch < 55) bad += rt_max(0, 140 - t->weight); else if (h->pitch > 69) bad += rt_max(0, t->weight - 80);
    if (h->len >= 144) bad += rt_max(0, 150 - t->hold) + (t->sharp >> 2);
    else if (h->len <= 60) bad += rt_max(0, 170 - t->sharp) + (rt_max(0, t->length - 190) >> 1);
    return bad;
}
static int same_name(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
typedef struct { uint8_t how, mate; } visit_t;  /* 0 a stranger, 1 a child of place and mate, 2 a changed copy */
/* team: 6 creatures or null. Fills `out` (dna, voice, traits, type, name); 0 = found none */
static int visitor(creature_t *out, visit_t *vis, const creature_t *const team[TEAM], uint32_t place, uint32_t seed)
{
    static creature_t c;
    rt_rnd_t r = {xorshift(seed | 1u)};
    const creature_t *own = team[place];
    habit_t h;
    uint32_t i, k, found = 0, nmiss = 0, nmate = 0, how = 0, want = NTYPE;
    uint8_t miss[NTYPE], mates[TEAM], shown[4];
    int32_t bad = 0;
    habit(&h, &track[place]);
    if (!own) {                                 /* an empty place gets a type that the team does not have */
        for (i = 0; i < NTYPE; i++) {
            uint32_t have = 0;
            for (k = 0; k < TEAM; k++) if (team[k] && team[k]->type == i) have = 1;
            if (!have && (i != DRUM || !h.n)) miss[nmiss++] = (uint8_t)i;
        }
        if (!nmiss) miss[nmiss++] = LEAD;
        i = miss[rnd(&r, nmiss)];
        if (!h.n) want = i;
    } else how = rnd(&r, 3) ? 1 : 0;            /* 2 of 3 are relatives */
    for (i = 0; own && i < TEAM; i++) if (i != place && team[i] && (team[i]->type == DRUM) == (own->type == DRUM)) mates[nmate++] = (uint8_t)i;
    for (k = 0; k < 600u && found < 6u; k++) {
        uint32_t is = 0, mate = 0, drum;
        int32_t m;
        r.s = xorshift(r.s);
        if (!how) wild(c.dna, r.s);
        else if (nmate && rnd(&r, 4)) { mate = mates[rnd(&r, nmate)]; inherit(c.dna, own->dna, team[mate]->dna, 4, r.s, shown); is = 1; }
        else {
            for (i = 0; i < DNA; i++) c.dna[i] = own->dna[i];
            mutate(c.dna, 5, 80, r.s, own->type == DRUM ? NG : 16); is = 2;
        }
        creature_sound(&c);
        drum = c.type == DRUM;
        if (want < NTYPE ? c.type != want : drum != (own && own->type == DRUM)) continue;
        if (own && !(own->type == DRUM ? is == 0 || k > 300u || apart(&c.t, &own->t) >= 60 : apart(&c.t, &own->t) >= 130)) continue;   /* too much like the one that is there */
        for (i = 0; i < TEAM; i++) if (team[i] && same_name(team[i]->name, c.name)) break;
        if (i < TEAM) continue;                 /* two of the same name are hard to compare */
        if (want < NTYPE && c.t.noise >= 60 && want != DRUM) continue;
        m = misfit(own && own->type == DRUM ? 0 : &h, &c.t);
        if (!found++ || m < bad) { *out = c; bad = m; vis->how = (uint8_t)is; vis->mate = (uint8_t)mate; }
    }
    return found > 0;
}
