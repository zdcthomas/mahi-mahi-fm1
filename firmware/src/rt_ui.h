/* SPDX-License-Identifier: GPL-3.0-only */
/* Mahi Mahi: the screen and the lights. Each frame draws the whole picture in RAM (cv_px, 240 x 240: about 2 ms), then
 * only the 16 x 16 tiles that changed go to the panel. While they go out, LCD_IDLE reads the keys. */
#pragma once
#include "rt_tut.h"
#include "rt_sprite.h"

#define C_GREY RGB(136, 136, 136)
#define C_SOFT RGB(187, 187, 187)
#define C_TEXT RGB(221, 221, 221)
#define C_FAINT RGB(102, 102, 102)
#define C_GOLD RGB(255, 212, 121)
#define C_GREEN RGB(125, 220, 138)
#define C_RED RGB(255, 90, 77)
#define C_PLUM RGB(38, 36, 46)
#define C_PLUM2 RGB(29, 27, 36)
#define C_PLUM3 RGB(74, 70, 86)
#define C_NIGHT RGB(23, 22, 28)

/* ---- sending what changed */
#define TILE 16u
#define NTX (240u / TILE)
static uint32_t tile_hash[NTX * NTX];
static uint16_t side[2][240u * TILE] RT_POOL;   /* two, so that one can fill while the other one goes out */
static uint32_t side_i, tiles_all = 1;          /* tiles_all: send every tile (the start, a new mirror viewer) */
static void ui_flush(void)
{
    uint32_t ty, tx, y, x;
    for (ty = 0; ty < NTX; ty++) {
        uint32_t from = NTX, dirty = 0;
        for (tx = 0; tx < NTX; tx++) {
            uint32_t h = 2166136261u;
            for (y = 0; y < TILE; y++) {
                const uint16_t *p = cv_px + (ty * TILE + y) * 240u + tx * TILE;
                for (x = 0; x < TILE; x += 2) h = (h ^ (p[x] | (uint32_t)p[x + 1u] << 16)) * 16777619u, h ^= h >> 15;
            }
            if (h != tile_hash[ty * NTX + tx] || tiles_all) { dirty |= 1u << tx; tile_hash[ty * NTX + tx] = h; }
        }
        for (tx = 0; tx <= NTX; tx++) {         /* runs of changed tiles */
            uint32_t on = tx < NTX && (dirty >> tx & 1u);
            if (on && from == NTX) from = tx;
            if (!on && from < NTX) {
                uint32_t w = (tx - from) * TILE;
                uint16_t *d = side[side_i ^= 1u];
                for (y = 0; y < TILE; y++) {
                    const uint16_t *p = cv_px + (ty * TILE + y) * 240u + from * TILE;
                    for (x = 0; x < w; x++) *d++ = p[x];
                }
                lcd_blit(from * TILE, ty * TILE, w, TILE, side[side_i]);   /* (waits for the one before it) */
                from = NTX;
            }
        }
    }
    tiles_all = 0;
}

/* ---- the pictures of the creatures, kept by uid and frame */
#define NPIC 32u
static uint8_t pic[NPIC][SW * SW] RT_POOL;
static struct { uint32_t key, used; } pic_of[NPIC];
static uint32_t pic_clock;
static const uint8_t *picture(const crit_t *k, uint32_t frame)
{
    uint32_t i, best = 0, key = k->uid << 3 | frame;
    for (i = 0; i < NPIC; i++) {
        if (pic_of[i].key == key) { pic_of[i].used = ++pic_clock; return pic[i]; }
        if (pic_of[i].used < pic_of[best].used) best = i;
    }
    pic_of[best].key = key; pic_of[best].used = ++pic_clock;
    sprite(pic[best], &k->c, (int32_t)frame);
    return pic[best];
}
enum { PIC_FULL, PIC_DIM, PIC_SHADOW };
static uint16_t dim(uint16_t c) { return (uint16_t)(((c >> 11) * 5u >> 4) << 11 | ((c >> 5 & 63u) * 5u >> 4) << 5 | (c & 31u) * 5u >> 4); }
static void draw_pic(const crit_t *k, uint32_t frame, int32_t ox, int32_t oy, int32_t scale, uint32_t how)
{
    const uint8_t *p = picture(k, frame);
    uint16_t pal[NPAL];
    int32_t x, y, i, j;
    for (i = 0; i < NPAL; i++) pal[i] = swap16(how == PIC_SHADOW ? RGB(122, 104, 150) : how == PIC_DIM ? dim(k->c.pal[i]) : k->c.pal[i]);
    for (y = 0; y < SW; y++)
        for (x = 0; x < SW; x++) {
            uint32_t c = *p++;
            if (!c) continue;
            for (j = 0; j < scale; j++)
                for (i = 0; i < scale; i++) {
                    int32_t px = ox + x * scale + i, py = oy + y * scale + j;
                    if ((uint32_t)px < 240u && (uint32_t)py < 240u) cv_px[py * 240 + px] = pal[c];
                }
        }
}

/* ---- small things */
enum { LEFT, MID, RIGHT };
static void tx(const char *s, int32_t x, int32_t y, uint16_t c, uint32_t al) { cv_text(al == LEFT ? x : al == MID ? x - text_w(&FONT_S, s) / 2 : x - text_w(&FONT_S, s), y, &FONT_S, s, c); }
static void tx_fit(const char *s, int32_t x, int32_t y, uint32_t max, uint16_t c)   /* at most `max` letters */
{
    char b[NAMES + 4];
    uint32_t i;
    for (i = 0; s[i] && i < max; i++) b[i] = s[i];
    if (s[i] && i) b[i - 1u] = '.';
    b[i] = 0;
    tx(b, x, y, c, LEFT);
}
static uint32_t len_of(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static void frame_box(int32_t x, int32_t y, int32_t w, int32_t h, int32_t t, uint16_t c) { cv_rect(x, y, w, t, c); cv_rect(x, y + h - t, w, t, c); cv_rect(x, y, t, h, c); cv_rect(x + w - t, y, t, h, c); }
static uint32_t blink(void) { return fm1_ms / 500u & 1u; }
static int32_t tick_now(void) { return song.tick < 0 ? 0 : song.tick; }
static uint32_t dance(void) { return song.on ? (uint32_t)tick_now() / 96u & 1u : blink(); }   /* they move on the beat */
static uint32_t team_frame(uint32_t i)
{
    const crit_t *c = &who[i];
    if (c->c.type == DRUM && fm1_ms - tm.hit_at[i] < 110u && tm.hit_at[i]) return track[i].hit & 1u ? 3u : track[i].hit & 2u ? 4u : 5u;
    if (c->c.type != DRUM && sings(i)) return 2;
    return dance();
}
static uint16_t ink(uint32_t k) { return who[tm.sel].used ? who[tm.sel].c.pal[k] : C_GREY; }
static void note_name(char *p, int32_t m)
{
    static const char N[12][3] = {"C", "C#", "D", "EB", "E", "F", "F#", "G", "AB", "A", "BB", "B"};
    put_i(put(p, N[m % 12]), m / 12 - 1);
}

/* ---- the screens */
static void draw_pop(void)
{
    if (!tm.pop_on) return;
    if (fm1_ms - tm.pop_at > 1100u) { tm.pop_on = 0; return; }
    cv_rect(24, 88, 192, 58, C_BLACK);
    frame_box(24, 88, 192, 58, 2, ink(P_BODY));
    tx(tm.pa, 120, 94, C_SOFT, MID);
    if (len_of(tm.pb) <= 10u) cv_text(120 - text_w(&FONT_L, tm.pb) / 2, 111, &FONT_L, tm.pb, C_WHITE); else tx(tm.pb, 120, 119, C_WHITE, MID);
}
static void draw_top(void)
{
    char s[24], *p;
    uint32_t i, other = TEAM;
    tx(tm.write ? "WRITE" : song.rec ? "REC" : song.armed ? "READY" : song.on ? "PLAY" : "STOP", 4, 0, tm.write || song.rec || song.armed ? C_RED : song.on ? C_GREEN : C_GREY, LEFT);
    for (i = 0; i < TEAM; i++) if (tm.ng[i] && i != tm.sel) { other = i; break; }
    if (other < TEAM && (fm1_ms >> 9 & 1u)) { put_i(put(s, "GUEST AT "), (int32_t)other + 1); tx(s, 120, 0, C_GOLD, MID); }
    else { put(put_i(s, song.bpm), " BPM"); tx(s, 120, 0, C_TEXT, MID); }
    if (song.on) { p = put_i(s, tick_now() / TICKS + 1); *p++ = ':'; put_i(p, tick_now() / 96 % 4 + 1); tx(s, 236, 0, C_TEXT, RIGHT); }
    else tx(SCALE_NAME[song.scale], 236, 0, C_TEXT, RIGHT);
}
static void draw_guests(void)                   /* the bottom of the team screen: the next one that the knob gives stands there */
{
    uint32_t i = tm.sel, k;
    int32_t n = tm.at[i];
    const crit_t *g = n >= 0 ? &guest[i][n] : 0, *mine = own[i].used ? &own[i] : 0, *c = g ? g : mine;
    int comes = g && pend[i];
    const crit_t *next = comes ? g : n + 1 < (int32_t)tm.ng[i] ? &guest[i][n + 1] : mine && n >= 0 ? mine : 0;
    char s[24];
    if (next) draw_pic(next, dance(), 199 + (comes ? rt_max(0, 40 - (int32_t)((fm1_ms - g->at) / 25u)) : 0), 196, 1, comes ? PIC_SHADOW : PIC_FULL);
    if (comes) { tx(g->pa ? "A CHILD" : "A VISITOR", 4, 197, C_WHITE, LEFT); tx("COMES ON THE NEXT BAR", 4, 214, C_GOLD, LEFT); }
    else {
        tx_fit(c ? c->c.name : "EMPTY PLACE", 4, 197, 18, C_WHITE);
        if (c && len_of(c->c.name) < 18u) tx(TYPE_NAME[c->c.type], 194, 197, c->c.pal[P_LIGHT], RIGHT);
        if (g) tx_fit(g->note[0] && (fm1_ms / 1800u & 1u) ? g->note : g->kin, 4, 214, 24, C_GOLD);
        else { put(put_i(s, (int32_t)tm.ng[i]), tm.ng[i] > 1 ? " GUESTS WAIT" : " GUEST WAITS"); tx(s, 4, 214, C_GOLD, LEFT); }
    }
    for (k = 0; k <= tm.ng[i]; k++) { c = k ? &guest[i][k - 1u] : mine; if (c) cv_rect(4 + (int32_t)k * 14, 233, (int32_t)k == n + 1 ? 11 : 6, 5, c->c.pal[P_BODY]); }
}
static void draw_team(void)
{
    uint32_t i;
    int32_t k, tk = tick_now();
    char s[NAMES];
    const crit_t *c = &who[tm.sel];
    for (i = 0; i < TEAM; i++) {
        int32_t ox = (int32_t)(i % 3u) * 80, oy = 18 + (i > 2u ? 90 : 0), L;
        const track_t *t = &track[i];
        const crit_t *cc = &who[i];
        if (i == tm.sel) cv_rect(ox + 1, oy, 78, 88, C_PLUM);
        if (!cc->used) {
            for (k = 0; k < 48; k += 8) { cv_rect(ox + 20, oy + 22 + k, 2, 4, C_FAINT); cv_rect(ox + 58, oy + 22 + k, 2, 4, C_FAINT); }
            for (k = 0; k < 40; k += 8) { cv_rect(ox + 20 + k, oy + 22, 4, 2, C_FAINT); cv_rect(ox + 20 + k, oy + 68, 4, 2, C_FAINT); }
            put_i(s, (int32_t)i + 1); tx(s, ox + 40, oy + 38, C_GREY, MID);
            continue;
        }
        draw_pic(cc, team_frame(i), ox, oy, 2, t->mute ? PIC_DIM : PIC_FULL);
        L = t->bars * TICKS;                    /* the loop: where the notes are, and the playhead */
        cv_rect(ox + 6, oy + 82, 68, 4, RGB(51, 51, 51));
        for (k = 0; k < t->n; k++) if (t->ev[k].t < L) cv_rect(ox + 6 + t->ev[k].t * 68 / L, oy + 82, 2, 4, cc->c.pal[P_BODY]);
        if (song.on) cv_rect(ox + 6 + (tk % L) * 68 / L, oy + 81, 1, 6, C_WHITE);
        if (tm.at[i] >= 0 && !pend[i]) tx("NEW", ox + 77, oy - 2, blink() ? C_GOLD : C_WHITE, RIGHT);
        if (t->mute) tx("MUTE", ox + 40, oy + 34, C_WHITE, MID);
    }
    if (here()) { draw_guests(); return; }
    put(put(put_i(s, (int32_t)tm.sel + 1), " "), c->used ? c->c.name : "EMPTY PLACE");
    tx(s, 4, 200, C_WHITE, LEFT);
    if (!c->used) { tx("HOME: A VISITOR", 4, 220, C_GOLD, LEFT); return; }
    tx(TYPE_NAME[c->c.type], 236, 200, ink(P_LIGHT), RIGHT);
    tx(is_kit() ? BEAT_NAME[T()->shape] : SHAPE_NAME[T()->shape], 4, 220, C_SOFT, LEFT);
    put_i(put(s, "LOOP "), T()->bars); tx(s, 120, 220, C_SOFT, MID);
    put_i(put(s, "LEVEL "), T()->level); tx(s, 236, 220, C_SOFT, RIGHT);
}
static void note_range(const track_t *tr, int32_t *lo, int32_t *hi)   /* the notes that the grid shows: at least 15 semitones */
{
    int32_t k, a = 128, b = -1;
    for (k = 0; k < tr->n; k++) if (tr->ev[k].part < 0 && tr->ev[k].t < tr->bars * TICKS) { a = rt_min(a, tr->ev[k].note); b = rt_max(b, tr->ev[k].note); }
    if (b < 0) a = b = tr->pen;
    *lo = a - 2; *hi = rt_max(a + 13, b + 2);
}
static void step_grid(int32_t ox, int32_t oy, int32_t sw, int32_t hh, const track_t *tr, const crit_t *c, int32_t bar, int small)   /* one bar of one track */
{
    uint16_t col = tr->mute ? dim(c->c.pal[P_BODY]) : c->c.pal[P_BODY];
    int32_t s, p, k, w = sw * 16;
    cv_rect(ox, oy, w, hh, C_NIGHT);
    for (s = 0; s < 16; s++) cv_rect(ox + s * sw, oy, sw - 1, hh, s & 4 ? C_PLUM2 : C_PLUM);
    if (tr->cast.kind == KIT) {
        int32_t rows = small ? 3 : 4, rh = hh / rows;
        for (s = 0; s < 16; s++)
            for (p = 0; p < 4; p++) {
                int32_t vel = hit_vel(tr, bar * 16 + s, p), r = rows - 1 - rt_min(p, rows - 1), h;
                if (!vel) continue;
                h = rt_max(3, (rh - 3) * rt_min(130, vel + 20) / 130);
                cv_rect(ox + s * sw + 1, oy + r * rh + rh - 1 - h, sw - 3, h, col);
            }
        if (!small) for (k = 1; k < rows; k++) cv_rect(ox, oy + k * rh, w, 1, C_BLACK);
    } else {
        int32_t lo, hi, n, L = tr->bars * TICKS, t0 = bar * TICKS, j;
        note_range(tr, &lo, &hi);
        n = hi - lo + 1;
#define ROW_Y(m) (oy + (hi - (m)) * hh / n)
        if (!small) for (k = lo; k <= hi; k++) if (k % 12 == 0) cv_rect(ox, ROW_Y(k) + hh / n / 2, w, 1, C_PLUM3);
        for (k = 0; k < tr->n; k++) {
            const ev_t *e = &tr->ev[k];
            if (e->part >= 0 || e->t >= L) continue;
            for (j = 0; j < 2; j++) {           /* the second time: a note that goes past the end of the loop */
                int32_t t = e->t - j * L, a = rt_max(0, t - t0), b = rt_min(TICKS, t + (e->len ? e->len : STEP) - t0);
                if (b > a) cv_rect(ox + a * sw / STEP, ROW_Y(e->note), rt_max(2, (b - a) * sw / STEP - 2), rt_max(small ? 2 : 4, hh / n - 1), col);
            }
        }
    }
}
static void draw_steps(void)
{
    static const char PARTNAME[4][9] = {"KICK", "SNARE", "HAT", "OPEN HAT"};
    const int32_t ox = 14, oy = 62, sw = 14, hh = 132;
    const track_t *tr = T();
    const crit_t *c = &who[tm.sel];
    int32_t tk = tick_now(), now = song.on ? tk % (tr->bars * TICKS) / TICKS : -1, b, k, at = seq_at(), e, vel;
    char s[NAMES], *q;
    if (!c->used) { pop_place("IS EMPTY"); tx("IT IS EMPTY", 120, 100, C_WHITE, MID); tx(here() ? "PRESS SEQ, THEN TURN PRESETS" : "PRESS SEQ, THEN HOME", 120, 160, C_GREY, MID); return; }
    draw_pic(c, team_frame(tm.sel), 2, 19, 1, tr->mute ? PIC_DIM : PIC_FULL);
    put(put(put_i(s, (int32_t)tm.sel + 1), " "), c->c.name);
    tx(s, 48, 20, C_WHITE, LEFT);
    if (len_of(s) < 18u) tx(tr->mute ? "MUTE" : TYPE_NAME[c->c.type], 236, 20, c->c.pal[P_LIGHT], RIGHT);
    tx("BAR", 48, 40, C_GREY, LEFT);
    for (b = 0; b < 4; b++) {
        int32_t bx = 82 + b * 24;
        if (b == (int32_t)tm.bar) cv_rect(bx - 8, 40, 18, 16, C_PLUM3);
        put_i(s, b + 1); tx(s, bx + 1, 40, b < tr->bars ? C_WHITE : C_FAINT, MID);
        if (b == now) cv_rect(bx - 8, 57, 18, 2, C_GREEN);
    }
    step_grid(ox, oy, sw, hh, tr, c, (int32_t)tm.bar, 0);
    if (is_kit()) for (k = 0; k < 4; k++) { s[0] = "KSHO"[k]; s[1] = 0; tx(s, 6, oy + (3 - k) * 33 + 8, k == (int32_t)tm.part ? C_WHITE : C_GREY, MID); }
    else { int32_t lo, hi; note_range(tr, &lo, &hi); for (k = lo; k <= hi; k++) if (k % 12 == 0) { put_i(s, k / 12 - 1); tx(s, 6, rt_clamp(oy + (hi - k) * hh / (hi - lo + 1) - 4, oy, oy + hh - 16), C_GREY, MID); } }
    if (now == (int32_t)tm.bar) cv_rect(ox + tk % TICKS * sw / STEP, oy, 1, hh, C_WHITE);
    if (is_kit()) frame_box(ox + (int32_t)tm.step * sw - 1, oy + (3 - (int32_t)tm.part) * 33, sw + 1, 33, 2, tm.write ? C_RED : C_WHITE);
    else frame_box(ox + (int32_t)tm.step * sw - 1, oy, sw + 1, hh, 2, tm.write ? C_RED : C_WHITE);
    put_i(put(s, "STEP "), (int32_t)tm.step + 1); tx(s, 4, 200, C_WHITE, LEFT);
    e = step_find(tr, at, is_kit() ? (int32_t)tm.part : -1, 0);
    vel = is_kit() ? hit_vel(tr, at, (int32_t)tm.part) : e >= 0 ? tr->ev[e].vel : 0;
    if (is_kit()) {
        tx(PARTNAME[tm.part], 236, 200, C_TEXT, RIGHT);
        if (vel) put_i(put(s, "LOUD "), vel); else put(s, "EMPTY");
        tx(s, 4, 220, C_SOFT, LEFT);
        tx(tr->shape < 3 ? "OWN BEAT" : "YOUR BEAT", 236, 220, C_SOFT, RIGHT);
    } else if (e >= 0) {
        int32_t n = 0, len = tr->ev[e].len, last = -1, m;
        for (k = e; k >= 0; k = step_find(tr, at, -1, k + 1)) n++;
        if (n > 4) put(put_i(s, n), " NOTES");
        else for (q = s; ; ) {                  /* from the lowest to the highest */
            m = 128;
            for (k = e; k >= 0; k = step_find(tr, at, -1, k + 1)) if (tr->ev[k].note > last) m = rt_min(m, tr->ev[k].note);
            if (m == 128) break;
            if (q != s) *q++ = ' ';
            note_name(q, m); q += len_of(q); last = m;
        }
        tx(s, 236, 200, C_TEXT, RIGHT);
        q = put_i(put(s, "LENGTH "), len / STEP);
        if (len % STEP) { *q++ = '.'; put_i(q, len % STEP * 10 / STEP); }
        tx(s, 4, 220, C_SOFT, LEFT);
        put_i(put(s, "LOUD "), vel); tx(s, 236, 220, C_SOFT, RIGHT);
    } else {
        uint8_t nt[4];
        tx("EMPTY", 236, 200, C_GREY, RIGHT);
        chord(nt, tr->pen, 0, song.scale);
        note_name(put(s, "NEXT NOTE "), nt[0]);
        tx(tm.write ? "PLAY A NOTE" : s, 4, 220, C_SOFT, LEFT);
        tx(SHAPE_NAME[tr->shape], 236, 220, C_SOFT, RIGHT);
    }
}
static void draw_all_steps(void)                /* the six tracks together, one bar of each */
{
    uint32_t i;
    int32_t tk = tick_now();
    char s[4];
    for (i = 0; i < TEAM; i++) {
        const track_t *tr = &track[i];
        const crit_t *c = &who[i];
        int32_t oy = 18 + (int32_t)i * 37, bar = song.on ? tk % (tr->bars * TICKS) / TICKS : rt_min((int32_t)tm.bar, tr->bars - 1);
        if (i == tm.sel) cv_rect(0, oy, 240, 36, C_PLUM3);
        if (!c->used) { cv_rect(45, oy + 2, 192, 32, C_NIGHT); put_i(s, (int32_t)i + 1); tx(s, 21, oy + 10, C_GREY, MID); continue; }
        draw_pic(c, team_frame(i), 1, oy - 3, 1, tr->mute ? PIC_DIM : PIC_FULL);
        step_grid(45, oy + 2, 12, 32, tr, c, bar, 1);
        if (tr->mute) tx("MUTE", 141, oy + 10, C_WHITE, MID);
        if (song.on) cv_rect(45 + tk % TICKS * 12 / STEP, oy + 2, 1, 32, C_WHITE);
        else if (i == tm.sel) frame_box(45 + (int32_t)tm.step * 12 - 1, oy + 2, 13, 32, 1, C_WHITE);
    }
}
static void draw_breed(void)
{
    static const uint8_t HEART[6] = {0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08};
    uint32_t w, x, y;
    char s[16];
    tx("BREED", 120, 24, C_WHITE, MID);
    for (w = 0; w < 2u; w++) {
        const parent_t *p = &br[w];
        int32_t ox = w ? 148 : 12;
        tx(w ? "PARENT 2" : "PARENT 1", ox + 40, 44, C_GREY, MID);
        draw_pic(&p->p, dance(), ox, 62, 2, PIC_FULL);
        tx_fit(p->p.c.name, ox + 40 - 4 * rt_min((int32_t)len_of(p->p.c.name), 14), 146, 14, C_WHITE);
        tx(TYPE_NAME[p->p.c.type], ox + 40, 162, p->p.c.pal[P_LIGHT], MID);
        put_i(put(s, p->guest ? "GUEST AT " : "PLACE "), p->place + 1); tx(s, ox + 40, 178, C_GREY, MID);
    }
    for (y = 0; y < 6u; y++) for (x = 0; x < 7u; x++) if (HEART[y] >> x & 1u) cv_rect(109 + (int32_t)x * 3, 92 + (int32_t)y * 3, 3, 3, blink() ? RGB(255, 111, 145) : RGB(201, 79, 109));
    tx("1 TO 6: PARENT 2", 120, 202, C_GOLD, MID);
    tx("ARP AGAIN: THE CHILD", 120, 220, C_GOLD, MID);
}
static void draw_menu(uint32_t load, uint32_t load_most)   /* permille of the audio interrupt's time */
{
    char s[40];
    cv_text(120 - text_w(&FONT_L, APP_NAME) / 2, 20, &FONT_L, APP_NAME, C_GOLD);
    tx("VERSION " APP_VER, 120, 54, C_GREY, MID);
    if (tut.on) {
        tx("SEQ   SKIP THIS STEP", 40, 84, tut.i < TU_END ? C_WHITE : C_FAINT, LEFT);
        tx("PLAY  LEAVE TUTORIAL", 40, 104, C_WHITE, LEFT);
        tx("HOME  BACK", 40, 124, C_WHITE, LEFT);
    } else {
        tx("SAVE  A NEW TEAM", 40, 80, C_WHITE, LEFT);
        tx("SEQ   SIX CREATURES", 40, 100, C_WHITE, LEFT);
        tx("ARP   THE LAST TEAM", 40, 120, C_WHITE, LEFT);
        tx("PLAY  THE TUTORIAL", 40, 140, C_GOLD, LEFT);
        tx("HOME  BACK", 40, 160, C_WHITE, LEFT);
    }
    put(put_i(put(put_i(put(s, "SOUND "), (int32_t)load / 10), "%  MOST "), (int32_t)load_most / 10), "%");
    tx(s, 120, 200, C_GREY, MID);
    put_i(put(put_i(put(s, "VOICES "), (int32_t)tm.voices_most), " OF "), (int32_t)nv_use);
    tx(s, 120, 218, C_GREY, MID);
}
static void draw_tut(void)                      /* over the bottom of the page: what to do, how far you are */
{
    int32_t k;
    cv_rect(0, 195, 240, 45, C_BLACK);
    for (k = 0; k < NTUT; k++) cv_rect(k * 12, 195, 11, 3, k < (int32_t)(tut.i + tut.done) ? C_GREEN : k == (int32_t)tut.i ? C_GOLD : C_PLUM3);
    tx_fit(tut.a, 120 - 4 * rt_min((int32_t)len_of(tut.a), TU_WIDE), 202, TU_WIDE, tut.done ? C_GREEN : C_WHITE);
    tx_fit(tut.b, 120 - 4 * rt_min((int32_t)len_of(tut.b), TU_WIDE), 220, TU_WIDE, tut.done ? C_GREEN : C_GOLD);
}
static void ui_draw(uint32_t load, uint32_t load_most)
{
    cv_begin(240, 240, C_BLACK);
    if (tm.menu) { draw_menu(load, load_most); draw_pop(); ui_flush(); return; }
    draw_top();
    if (tm.breed) draw_breed();
    else if (tm.seq && tm.all) draw_all_steps();
    else if (tm.seq) draw_steps();
    else draw_team();
    if (tut.on) draw_tut();
    draw_pop();
    ui_flush();
}

/* ---- the lights. A dim light says: there is something here */
static void led(uint32_t id, uint32_t on, uint32_t glow) { fm1_led_key(id, on != 0); fm1_led_key_glow(id, !on && glow); }
static void ui_lights(void)
{
    static const uint8_t PLACE[TEAM] = {BTN_FX, BTN_SEL, BTN_ENV, BTN_LFO, BTN_EDIT, BTN_GLO};
    const track_t *tr = T();
    uint32_t i, k, b = blink(), menu = tm.menu;
    for (i = 0; i < TEAM; i++) led(PLACE[i], menu ? 0 : tm.breed ? br[0].place == i || br[1].place == i : tm.sel == i, menu ? 0 : tm.ng[i] ? b : sings(i) && !track[i].mute);
    led(BTN_OCT_DOWN, tr->oct < 0, 0); led(BTN_OCT_UP, tr->oct > 0, 0);
    led(BTN_HOME, menu || (here() ? b : tm.seq && tm.all), !tm.seq && !who[tm.sel].used && b);
    led(BTN_SAVE, menu || (judging() ? b : tr->npast > 0), 0);
    led(BTN_ARP, menu || tm.breed, candidates() > 1u);
    led(BTN_SEQ, menu || tm.seq, 0);
    led(BTN_PLAY, song.on, menu);
    led(BTN_REC, tm.write || song.rec || (song.armed && b), 0);
    if (tm.seq && !tm.write && !menu) {
        int32_t tk = tick_now() % (tr->bars * TICKS), now = song.on && tk / TICKS == (int32_t)tm.bar ? tk % TICKS / STEP : -1;
        for (k = 0; k < 27u; k++) {
            int32_t w = WHITE_OF[k], bl = BLACK_OF[k];
            uint32_t on = 0, glow = 0;
            if (w >= 0) {
                int32_t at = (int32_t)tm.bar * 16 + w;
                uint32_t f = tr->cast.kind == KIT ? hit_vel(tr, at, (int32_t)tm.part) != 0 : step_find(tr, at, -1, 0) >= 0;
                on = f != (w == now); glow = w == (int32_t)tm.step;
            } else if (bl < 4) { on = bl == (int32_t)tm.bar; glow = bl < tr->bars; }
            else if (is_kit() && bl > 4 && bl < 9) { on = bl - 5 == (int32_t)tm.part; glow = 1; }
            led(KEY_LED(k), on, glow);
        }
    } else {
        uint32_t lit = 0;
        for (i = 0; i < NHELD; i++) if (held[i].on && held[i].id < 27u) lit |= 1u << held[i].id;
        for (k = 0; k < 27u; k++) led(KEY_LED(k), lit >> k & 1u, 0);
    }
    if (tut.on && !menu) for (k = 0; k < 14u; k++) if (tut.hint >> k & 1u) led(k, fm1_ms / 160u & 1u, 0);   /* the tutorial: press this one */
}
