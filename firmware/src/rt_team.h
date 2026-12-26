/* SPDX-License-Identifier: GPL-3.0-only */
/* Mahi Mahi: the team, its guests, breeding, the step sequencer's cursor, and what each control does with them.
 * Main loop only. No screen and no hardware here: the app gives fm1_ms, RT_ENTROPY() and the lock of rt_song.h. */
#pragma once
#include "rt_song.h"

#define MAXGUESTS 5
#define NBOX 24                                 /* creatures that you kept, or that played for you: PRESETS swaps them in */
#define F3 53
#define NAMES 40
typedef struct {
    creature_t c;
    uint32_t uid, at;                           /* its own number (the picture cache's key); when it came */
    uint32_t pa, pb;                            /* a child: the uids of its parents */
    uint8_t used;
    char kin[NAMES], note[NAMES];
} crit_t;
static crit_t own[TEAM], guest[TEAM][MAXGUESTS];
static crit_t who[TEAM], whon[TEAM];            /* who sounds on the track now; who comes on the next bar */
static uint8_t pend[TEAM];                      /* whon waits for the bar */
static uint8_t box[NBOX][DNA];
static uint32_t nbox, uids, castn, chance = 0x52494E47u;

typedef struct { crit_t p; uint8_t place, guest; } parent_t;
static struct {
    uint32_t sel, seq, all, write, bar, step, part, touched, breed, menu;
    int32_t at[TEAM];                           /* who plays: -1 your own, else the guest's index */
    uint32_t ng[TEAM];                          /* guests at each place */
    uint32_t hit_at[TEAM], seen[TEAM];
    char pa[NAMES], pb[NAMES];                  /* the message in the middle of the screen */
    uint32_t pop_at, pop_on, aud_at, aud_on, aud_owner, voices_most, touch_at;
    uint32_t keys, taps, turns;                 /* counted for the tutorial: keys, step keys, clicks of knob 1 */
} tm;
static parent_t br[2];

/* ---- text */
static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static char *put_i(char *p, int32_t v)
{
    char b[12];
    uint32_t n = 0, u = v < 0 ? (uint32_t)-v : (uint32_t)v;
    if (v < 0) *p++ = '-';
    do { b[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}
static void pop(const char *a, const char *b) { put(tm.pa, a); put(tm.pb, b); tm.pop_at = fm1_ms; tm.pop_on = 1; }
static void pop_i(const char *a, int32_t v) { char s[12]; put_i(s, v); pop(a, s); }
static void pop_place(const char *b) { char s[12]; put_i(put(s, "PLACE "), (int32_t)tm.sel + 1); pop(s, b); }

static uint32_t rand32(void) { chance = xorshift((chance ^ RT_ENTROPY()) | 1u); return chance; }
static int same_dna(const uint8_t *a, const uint8_t *b) { uint32_t i; for (i = 0; i < DNA; i++) if (a[i] != b[i]) return 0; return 1; }
static void copy_dna(uint8_t *a, const uint8_t *b) { uint32_t i; for (i = 0; i < DNA; i++) a[i] = b[i]; }
static void crit_make(crit_t *k, const uint8_t *dna)
{
    if (dna != k->c.dna) copy_dna(k->c.dna, dna);
    creature_make(&k->c);
    k->uid = ++uids; k->used = 1; k->at = fm1_ms; k->pa = k->pb = 0; k->kin[0] = k->note[0] = 0;
}
static track_t *T(void) { return &track[tm.sel]; }
static int is_kit(void) { return T()->cast.kind == KIT; }
static crit_t *playing(uint32_t i) { return tm.at[i] >= 0 ? &guest[i][tm.at[i]] : own[i].used ? &own[i] : 0; }
static int here(void) { return tm.ng[tm.sel] > 0; }
static int judging(void) { return tm.at[tm.sel] >= 0; }
static int sings(uint32_t i) { return sounding(i) || sounding(LIVE(i)); }

/* ---- the player's hands: each held key knows its notes */
#define NHELD 24
static struct { take_t h; uint8_t on, id, n, owner, track; uint8_t note[4]; } held[NHELD];
static uint32_t held_n(void) { uint32_t i, n = 0; for (i = 0; i < NHELD; i++) n += held[i].on; return n; }
static int32_t seq_at(void) { return (int32_t)(tm.bar * 16u + tm.step); }
static void move_step(int32_t d)
{
    int32_t n = T()->bars * 16, at = (seq_at() + d + n * 9) % n;
    tm.bar = (uint32_t)at >> 4; tm.step = (uint32_t)at & 15u; tm.touched = 0;
}
static void key_up(uint32_t id)
{
    uint32_t i, j, k, m;
    for (i = 0; i < NHELD; i++) if (held[i].on && held[i].id == id) break;
    if (i == NHELD) return;
    held[i].on = 0;
    song_up(&held[i].h);
    if (tm.write && !held_n()) move_step(1);
    SONG_LOCK();
    for (k = 0; k < held[i].n; k++) {           /* a note that another held key plays too goes on */
        int still = 0;
        for (j = 0; j < NHELD; j++) if (held[j].on && held[j].owner == held[i].owner) for (m = 0; m < held[j].n; m++) still |= held[j].note[m] == held[i].note[k];
        if (!still) note_off(held[i].owner, held[i].note[k]);
    }
    SONG_UNLOCK();
}
static void all_up(void) { uint32_t i; for (i = 0; i < NHELD; i++) if (held[i].on) key_up(held[i].id); }
static void drum_hit(uint32_t i, uint32_t part, int32_t vel)
{
    track_t *tr = &track[i];
    SONG_LOCK(); hit_part(i, &tr->cast, part, levelled(vel, tr)); SONG_UNLOCK();
    tr->hit = 1u << rt_min((int32_t)part, 2); tm.hit_at[i] = fm1_ms;
}
/* id: the panel's key 0..26, or 100 + a MIDI note. part: the drum part that the key means */
static void key_down(uint32_t id, int32_t note, uint32_t part, int32_t vel)
{
    track_t *tr = T();
    uint32_t i = tm.sel, j, k, n, first = !held_n();
    uint8_t nt[4], all[8];
    for (j = 0; j < NHELD; j++) if (held[j].on && held[j].id == id) return;
    for (j = 0; j < NHELD; j++) if (!held[j].on) break;
    if (j == NHELD) return;
    if (song.armed) tm.pop_on = 0;              /* the first note starts the recording */
    if (tr->cast.kind == NOBODY) { char s[24]; put(put_i(put(s, "PLACE "), (int32_t)i + 1), " IS EMPTY"); pop(s, here() ? "TURN PRESETS" : "PRESS HOME"); return; }   /* (HOME would send a waiting guest away) */
    tm.keys++;
    held[j].id = (uint8_t)id; held[j].track = (uint8_t)i; held[j].n = 0;
    if (tr->cast.kind == KIT) {
        song_down(&held[j].h, i, 0, 0, (int32_t)part, vel);
        drum_hit(i, part, vel);
        if (tm.write) {
            if (first) song_mark(i, MARK_NONE);
            step_own(i); step_clear(i, seq_at(), (int32_t)part);
            SONG_LOCK(); ev_add(tr, seq_at() * STEP, STEP, 0, (int32_t)part, vel, song.tick); SONG_UNLOCK();
            tm.part = part;
        }
        held[j].owner = (uint8_t)i; held[j].on = 1;
        return;
    }
    n = chord(nt, note, tr->shape, song.scale);
    song_down(&held[j].h, i, nt, n, -1, vel);
    tr->pen = (uint8_t)rt_clamp(note, 24, 96);
    if (tm.write) {                             /* keys held together share one step */
        uint32_t m = 0;
        int32_t e;
        if (first) song_mark(i, MARK_NONE);
        else for (e = step_find(tr, seq_at(), -1, 0); e >= 0 && m < 4u; e = step_find(tr, seq_at(), -1, e + 1)) all[m++] = tr->ev[e].note;
        for (k = 0; k < n; k++) { uint32_t q; for (q = 0; q < m; q++) if (all[q] == nt[k]) break; if (q == m) all[m++] = nt[k]; }
        step_notes(i, seq_at(), all, m, vel, STEP);
    }
    held[j].owner = (uint8_t)LIVE(i); held[j].n = (uint8_t)n; held[j].on = 1;
    SONG_LOCK();
    for (k = 0; k < n; k++) { held[j].note[k] = nt[k]; note_on(LIVE(i), &tr->cast.v[0], nt[k], levelled(vel, tr)); }
    SONG_UNLOCK();
}

/* ---- who plays where */
static void crit_copy(crit_t *d, const crit_t *s) { if (s) *d = *s; else d->used = 0; }
static void set_place(uint32_t i, const crit_t *k, int now)   /* on the next bar when the loop plays, else now */
{
    static cast_t q;
    track_t *tr = &track[i];
    if (!now && !own[i].used && !(k && k->c.type == DRUM)) tr->shape = k && k->c.type == PAD ? 3 : 0;
    cast_make(&q, k ? &k->c : 0, ++castn);
    SONG_LOCK();
    if (song.on && !now) { tr->next = q; tr->next_on = 1; } else song_cast(i, &q);
    SONG_UNLOCK();
    pend[i] = song.on && !now;
    crit_copy(pend[i] ? &whon[i] : &who[i], k);
}
static void box_add(const uint8_t *dna)
{
    uint32_t i;
    for (i = 0; i < nbox; i++) if (same_dna(box[i], dna)) return;
    if (nbox < NBOX) nbox++;
    for (i = nbox - 1u; i; i--) copy_dna(box[i], box[i - 1u]);
    copy_dna(box[0], dna);
}
static void cast_track(uint32_t i)              /* own[i] takes its place now */
{
    tm.at[i] = -1;
    set_place(i, own[i].used ? &own[i] : 0, 1);
    if (own[i].used) box_add(own[i].c.dna);
}
static void pick_track(uint32_t i) { all_up(); tm.sel = i; tm.bar = (uint32_t)rt_min((int32_t)tm.bar, T()->bars - 1); tm.touched = 0; }
static void toggle_mute(void)
{
    track_t *tr = T();
    char s[12];
    tr->mute ^= 1u;
    if (tr->mute) { SONG_LOCK(); all_off(tm.sel); SONG_UNLOCK(); }
    put_i(put(s, "PLACE "), (int32_t)tm.sel + 1);
    pop(who[tm.sel].used ? who[tm.sel].c.name : s, tr->mute ? "MUTED" : "PLAYS AGAIN");
}

/* ---- guests: visitors and children that want a place in the team. A guest takes the place on the next bar */
static void play_guest(uint32_t i, int32_t n)
{
    const crit_t *k = n >= 0 && n < (int32_t)tm.ng[i] ? &guest[i][n] : own[i].used ? &own[i] : 0;
    all_up();
    tm.at[i] = n >= 0 && n < (int32_t)tm.ng[i] ? n : -1;
    set_place(i, k, 0);
    pop(song.on ? "NEXT BAR" : "NOW", k ? k->c.name : "EMPTY PLACE");
}
static void turn_guest(int32_t d)               /* the Compare knob: yours, then each guest */
{
    uint32_t i = tm.sel;
    int32_t to = rt_clamp(tm.at[i] + d, own[i].used ? -1 : 0, (int32_t)tm.ng[i] - 1);
    if (to != tm.at[i]) play_guest(i, to);
}
static void add_guest(uint32_t i, const crit_t *k)
{
    guest[i][tm.ng[i]++] = *k;
    if (tm.sel != i) pick_track(i);
    play_guest(i, (int32_t)tm.ng[i] - 1);
    tm.pop_on = 0;
}
static crit_t made;                             /* a new creature, before it has a place */
static void call_visitor(void)                  /* the player asks for one, for the selected place */
{
    const creature_t *team[TEAM];
    static creature_t c;
    visit_t v;
    uint32_t i, p = tm.sel;
    for (i = 0; i < TEAM; i++) team[i] = own[i].used ? &own[i].c : 0;
    if (!visitor(&c, &v, team, p, rand32())) { pop("NOBODY CAME", "PRESS IT AGAIN"); return; }
    crit_make(&made, c.dna);
    if (v.how == 1) put(put(put(made.kin, own[p].c.name), " + "), own[v.mate].c.name);
    else if (v.how == 2) put(put(made.kin, "RELATIVE OF "), own[p].c.name);
    else put(made.kin, "STRANGER");
    add_guest(p, &made);
}
static void guest_out(uint32_t i, int32_t n) { for (; n + 1 < (int32_t)tm.ng[i]; n++) guest[i][n] = guest[i][n + 1]; tm.ng[i]--; }
static void keep_guest(void)                    /* it joins; the other guests stay, so that you can keep two of them */
{
    uint32_t i = tm.sel;
    own[i] = guest[i][tm.at[i]];
    guest_out(i, tm.at[i]);
    tm.at[i] = -1;
    box_add(own[i].c.dna);
    pop(own[i].c.name, "JOINS THE TEAM");
}
static void send_home(void)                     /* the guest that plays; or all of them, when yours plays */
{
    uint32_t i = tm.sel;
    int32_t n = tm.at[i];
    char name[NAMES];
    if (n < 0) {
        if (tm.ng[i] > 1) pop("ALL GUESTS", "GO HOME"); else pop(guest[i][0].c.name, "GOES HOME");
        tm.ng[i] = 0;
        return;
    }
    put(name, guest[i][n].c.name);
    guest_out(i, n);
    play_guest(i, own[i].used || !tm.ng[i] ? -1 : 0);
    pop(name, "GOES HOME");
}
static void swap_creature(int32_t d)
{
    uint32_t i, k, n = 0, free[NBOX];
    int32_t at = -1;
    const uint8_t *me = who[tm.sel].used ? who[tm.sel].c.dna : 0;
    if (here()) { turn_guest(d); return; }
    for (i = 0; i < nbox; i++) {
        int is = me && same_dna(box[i], me), busy = 0;
        for (k = 0; k < TEAM; k++) busy |= own[k].used && same_dna(own[k].c.dna, box[i]);
        if (is) at = (int32_t)n;
        if (is || !busy) free[n++] = i;
    }
    if (!n) { pop("NOBODY", "IS FREE"); return; }
    i = free[(uint32_t)(at + (me || d < 0 ? d : 1) + (int32_t)n * 9) % n];
    all_up();
    crit_make(&own[tm.sel], box[i]);
    cast_track(tm.sel);
    pop(own[tm.sel].c.name, TYPE_NAME[own[tm.sel].c.type]);
}

/* ---- breeding: any two that you see, from the team or the guests. The child comes as a guest */
typedef struct { const crit_t *p; uint8_t place, guest; } cand_t;
static cand_t cand[TEAM * (MAXGUESTS + 2)];
static uint32_t cand_add(uint32_t n, const crit_t *p, uint32_t place, uint32_t is_guest)
{
    uint32_t i;
    if (!p || !p->used) return n;
    for (i = 0; i < n; i++) if (same_dna(cand[i].p->c.dna, p->c.dna)) return n;
    cand[n].p = p; cand[n].place = (uint8_t)place; cand[n].guest = (uint8_t)is_guest;
    return n + 1u;
}
static uint32_t candidates(void)
{
    uint32_t i, k, n = 0;
    for (i = 0; i < TEAM; i++) {
        n = cand_add(n, playing(i), i, tm.at[i] >= 0);
        n = cand_add(n, &own[i], i, 0);
        for (k = 0; k < tm.ng[i]; k++) n = cand_add(n, &guest[i][k], i, 1);
    }
    return n;
}
static void set_parent(uint32_t w, uint32_t k) { br[w].p = *cand[k].p; br[w].place = cand[k].place; br[w].guest = cand[k].guest; }
static void open_breed(void)
{
    uint32_t n = candidates(), k, a = n, b = n;
    if (n < 2u) { pop("BREED NEEDS", "TWO CREATURES"); return; }
    if (judging()) {                            /* a child plays: offer its parents again, for a brother or sister */
        const crit_t *g = &guest[tm.sel][tm.at[tm.sel]];
        for (k = 0; k < n; k++) { if (g->pa && cand[k].p->uid == g->pa) a = k; if (g->pb && cand[k].p->uid == g->pb) b = k; }
    }
    if (a == n || b == n) {
        for (a = 0; a < n; a++) if (cand[a].place == tm.sel) break;
        if (a == n) a = 0;
        b = n;
        for (k = 0; k < n && b == n; k++) if (k != a && cand[k].place == cand[a].place) b = k;
        for (k = 0; k < n && b == n; k++) if (k != a && (cand[k].p->c.type == DRUM) == (cand[a].p->c.type == DRUM)) b = k;
        if (b == n) b = a ? 0 : 1;
    }
    all_up();
    set_parent(0, a); set_parent(1, b);
    tm.breed = 1; tm.pop_on = 0;
}
static void turn_parent(uint32_t w, int32_t d)
{
    uint32_t n = candidates(), k, m = 0, list[TEAM * (MAXGUESTS + 2)];
    int32_t at = 0;
    for (k = 0; k < n; k++) {
        if (same_dna(cand[k].p->c.dna, br[1u - w].p.c.dna)) continue;
        if (same_dna(cand[k].p->c.dna, br[w].p.c.dna)) at = (int32_t)m;
        list[m++] = k;
    }
    if (m) set_parent(w, list[(uint32_t)(at + d + (int32_t)m * 9) % m]);
}
static void pick_partner(uint32_t i)            /* the same button again: the next one at that place */
{
    uint32_t n = candidates(), k, m = 0, list[MAXGUESTS + 2];
    int32_t at = -1;
    for (k = 0; k < n; k++) {
        if (cand[k].place != i || same_dna(cand[k].p->c.dna, br[0].p.c.dna)) continue;
        if (same_dna(cand[k].p->c.dna, br[1].p.c.dna)) at = (int32_t)m;
        list[m++] = k;
    }
    if (!m) { char s[12]; put_i(put(s, "PLACE "), (int32_t)i + 1); pop(s, br[0].place == i ? "IS PARENT 1" : "IS EMPTY"); return; }
    set_parent(1, list[(uint32_t)(at + 1) % m]);
}
static int kind_is(uint32_t i, uint32_t drum)
{
    const crit_t *o = own[i].used ? &own[i] : tm.ng[i] ? &guest[i][0] : 0;
    return o && (o->c.type == DRUM) == drum;
}
static int group_same(const uint8_t *a, const uint8_t *b, uint32_t k) { uint32_t i; for (i = 0; i < NG; i++) if (GROUP_OF[i] == k && a[i] != b[i]) return 0; return 1; }
static void press_breed(void)
{
    static const char *const GROUP_NAME[4] = {"TIMBRE", "ENVELOPE", "EXTRAS", "RHYTHM"};
    static creature_t c;
    uint8_t shown[4];
    uint32_t n, k, i, drum, place = TEAM;
    if (!tm.breed) { open_breed(); return; }
    n = candidates();
    for (k = 0; k < 40u; k++) {                 /* not one that you cannot tell from its parents */
        inherit(c.dna, br[0].p.c.dna, br[1].p.c.dna, 4, rand32(), shown);
        creature_sound(&c);
        for (i = 0; i < n; i++) if (same_name(cand[i].p->c.name, c.name)) break;
        if (i == n && apart(&c.t, &br[0].p.c.t) >= 60 && apart(&c.t, &br[1].p.c.t) >= 60) break;
    }
    drum = c.type == DRUM;
#define ROOM(q) (tm.ng[q] < MAXGUESTS)
    for (i = 0; i < 2u && place == TEAM; i++) if (kind_is(br[i].place, drum) && ROOM(br[i].place)) place = br[i].place;
    for (i = 0; i < TEAM && place == TEAM; i++) if (!own[i].used && ROOM(i) && (!tm.ng[i] || kind_is(i, drum))) place = i;
    for (i = 0; i < 2u && place == TEAM; i++) if (ROOM(br[i].place)) place = br[i].place;
#undef ROOM
    if (place == TEAM) { pop("TOO MANY GUESTS", "LET SOME GO"); return; }
    crit_make(&made, c.dna);
    made.pa = br[0].p.uid; made.pb = br[1].p.uid;
    put(put(put(made.kin, br[0].p.c.name), " + "), br[1].p.c.name);
    for (k = 0; k < 4u; k++) {                  /* a gene that no parent shows: it was hidden */
        const char *from = br[shown[k] >> 7].p.c.name;
        if (!(shown[k] & 3u) || (k == 3u && !drum) || group_same(c.dna, br[0].p.c.dna, k) || group_same(c.dna, br[1].p.c.dna, k)) continue;
        put(put(put(made.note, GROUP_NAME[k]), " HID IN "), from);
    }
    tm.breed = 0;
    add_guest(place, &made);
}

/* ---- the step sequencer. One bar on the screen, one step on each white key; black keys pick the bar and the drum part */
static uint32_t step_mark(void) { return 1u + (uint32_t)seq_at() * 4u + tm.part; }   /* many turns on one step undo as one */
static void toggle_seq(void)
{
    all_up();
    tm.breed = 0; tm.seq ^= 1u; tm.write = 0; tm.touched = 0; tm.pop_on = 0;
    if (tm.seq) { song.rec = song.armed = 0; tm.bar = (uint32_t)rt_min((int32_t)tm.bar, T()->bars - 1); }
}
static void pop_loop(void) { char s[12]; put(put_i(s, T()->bars), T()->bars > 1 ? " BARS" : " BAR"); pop("LOOP", s); }
static void pick_bar(uint32_t b)                /* a bar past the end makes the loop longer */
{
    if (b >= T()->bars) { song_mark(tm.sel, MARK_NONE); song_bars(tm.sel, b < 2u ? 2u : 4u); pop_loop(); }
    tm.bar = b; tm.touched = 0;
}
static void audition(void)                      /* hear the step when the loop does not play */
{
    track_t *tr = T();
    int32_t e = step_find(tr, seq_at(), is_kit() ? (int32_t)tm.part : -1, 0);
    if (song.on || tr->cast.kind == NOBODY) return;
    if (is_kit()) { if (e >= 0) drum_hit(tm.sel, tm.part, tr->ev[e].vel); return; }
    SONG_LOCK();
    all_off(LIVE(tm.sel));
    for (; e >= 0; e = step_find(tr, seq_at(), -1, e + 1)) note_on(LIVE(tm.sel), &tr->cast.v[0], tr->ev[e].note, levelled(tr->ev[e].vel, tr));
    SONG_UNLOCK();
    tm.aud_on = 1; tm.aud_at = fm1_ms; tm.aud_owner = LIVE(tm.sel);
}
static int32_t low_note(void)                   /* the lowest note of the marked step, or -1 */
{
    const track_t *tr = T();
    int32_t e, lo = -1;
    for (e = step_find(tr, seq_at(), -1, 0); e >= 0; e = step_find(tr, seq_at(), -1, e + 1)) if (lo < 0 || tr->ev[e].note < lo) lo = tr->ev[e].note;
    return lo;
}
static void tap_step(uint32_t w)
{
    track_t *tr = T();
    uint32_t again = tm.touched && tm.step == w;
    uint8_t nt[4];
    int32_t lo;
    if (tr->cast.kind == NOBODY) { pop_place("IS EMPTY"); return; }
    tm.step = w; tm.touched = 1; tm.taps++;
    if (is_kit()) { if (step_hit(tm.sel, seq_at(), (int32_t)tm.part, 100)) audition(); return; }
    lo = low_note();
    if (lo >= 0) tr->pen = (uint8_t)rt_clamp(lo, 24, 96);         /* the next new step gets this note */
    if (lo < 0) { song_mark(tm.sel, MARK_NONE); step_notes(tm.sel, seq_at(), nt, chord(nt, tr->pen, tr->shape, song.scale), 100, STEP); audition(); }
    else if (again) { song_mark(tm.sel, MARK_NONE); step_clear(tm.sel, seq_at(), -1); }
    else audition();
}
static const int8_t WHITE_OF[27] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15};   /* key -> white key */
static const int8_t BLACK_OF[27] = {-1, 0, -1, 1, -1, 2, -1, -1, 3, -1, 4, -1, -1, 5, -1, 6, -1, 7, -1, -1, 8, -1, 9, -1, -1, 10, -1};
static uint32_t drum_part(uint32_t k) { int32_t w = WHITE_OF[k]; if (w < 0) w = WHITE_OF[k - 1u]; return (uint32_t)w & 3u; }
static void seq_key(uint32_t k)
{
    int32_t w = WHITE_OF[k], b = BLACK_OF[k];
    if (w >= 0) tap_step((uint32_t)w);
    else if (b < 4) pick_bar((uint32_t)b);
    else if (is_kit() && b > 4 && b < 9) { tm.part = (uint32_t)b - 5u; tm.touched = 0; }
}
enum { E_NOTE, E_OCT, E_LEN, E_VEL };
static int step_edit(uint32_t what, int32_t d)  /* change the notes, or the hit, of the marked step */
{
    track_t *tr = T();
    int32_t part = is_kit() ? (int32_t)tm.part : -1, e;
    if (tr->cast.kind == NOBODY || (step_find(tr, seq_at(), part, 0) < 0 && !beat_vel(tr, part, (int32_t)tm.step))) return 0;
    song_mark(tm.sel, step_mark()); step_own(tm.sel);
    SONG_LOCK();
    for (e = step_find(tr, seq_at(), part, 0); e >= 0; e = step_find(tr, seq_at(), part, e + 1)) {
        ev_t *x = &tr->ev[e];
        if (what == E_NOTE) x->note = (uint8_t)rt_clamp(scale_move(x->note, d, song.scale), 0, 127);
        else if (what == E_OCT) x->note = (uint8_t)rt_clamp(x->note + 12 * d, 24, 96);
        else if (what == E_LEN) x->len = (uint16_t)(rt_clamp((x->len + STEP / 2) / STEP + d, 1, 16) * STEP);
        else x->vel = (uint8_t)rt_clamp(x->vel + 5 * d, 10, 127);
    }
    SONG_UNLOCK();
    audition();
    return 1;
}
static int32_t hit_vel(const track_t *tr, int32_t at, int32_t p) { int32_t e = step_find(tr, at, p, 0); return e >= 0 ? tr->ev[e].vel : beat_vel(tr, p, at & 15); }

/* ---- the knobs and buttons */
enum { K_SELECT, K_ALGORITHM, K_1, K_2, K_3, K_4, K_PRESETS };   /* the platform's encoder ids */
static void turn_shape(int32_t d)
{
    track_t *tr = T();
    int32_t kit = is_kit(), n = kit ? NBEAT : NSHAPE, was = tr->shape, lo, e;
    uint8_t nt[4];
    tr->shape = (uint8_t)rt_clamp(tr->shape + d, 0, n - 1);
    pop(kit ? "BEAT" : tm.seq ? "CHORD" : "ONE KEY PLAYS", kit ? BEAT_NAME[tr->shape] : SHAPE_NAME[tr->shape]);
    if (!tm.seq || kit || was == tr->shape || (lo = low_note()) < 0) return;
    e = step_find(tr, seq_at(), -1, 0);         /* the marked step gets the new chord */
    { int32_t vel = tr->ev[e].vel, len = tr->ev[e].len;
      song_mark(tm.sel, step_mark()); step_notes(tm.sel, seq_at(), nt, chord(nt, lo, tr->shape, song.scale), vel, len); audition(); }
}
static void turn_bars(int32_t d)
{
    static const uint8_t I[5] = {0, 0, 1, 1, 2};
    song_bars(tm.sel, BARS[rt_clamp(I[T()->bars] + d, 0, 2)]);
    tm.bar = (uint32_t)rt_min((int32_t)tm.bar, T()->bars - 1);
}
static void turn(uint32_t k, int32_t d)         /* one click, d = +1 or -1 */
{
    track_t *tr = T();
    tm.touch_at = fm1_ms;
    if (tm.menu) return;
    if (tm.breed && (k == K_SELECT || k == K_PRESETS)) { turn_parent(k == K_PRESETS, d); return; }
    switch (k) {
    case K_SELECT: if (tm.seq) move_step(d); else pick_track((tm.sel + (uint32_t)(d + 6)) % 6u); break;
    case K_PRESETS: swap_creature(d); break;
    case K_ALGORITHM: turn_shape(d); break;
    case K_1:
        tm.turns++;
        if (!tm.seq) { tr->level = (int16_t)rt_clamp(tr->level + 5 * d, 0, 120); pop_i("LEVEL", tr->level); }
        else if (is_kit()) { tm.part = (uint32_t)rt_clamp((int32_t)tm.part + d, 0, 3); tm.touched = 0; }
        else {
            int32_t lo = low_note(), to = scale_move(lo >= 0 ? lo : tr->pen, d, song.scale);
            if (to >= 24 && to <= 96) { step_edit(E_NOTE, d); tr->pen = (uint8_t)to; }
        }
        break;
    case K_2: if (tm.seq && !is_kit()) step_edit(E_LEN, d); else { turn_bars(d); pop_loop(); } break;
    case K_3: if (tm.seq) step_edit(E_VEL, d); else { all_up(); song.scale = (song.scale + (uint32_t)(d + NSCALE)) % NSCALE; pop("SCALE", SCALE_NAME[song.scale]); } break;
    case K_4: song.bpm = rt_clamp(song.bpm + 2 * d, 50, 200); pop_i("TEMPO", song.bpm); break;
    default: break;
    }
}
static void octave_by(int32_t d)
{
    track_t *tr = T();
    char s[8], *p = s;
    all_up();
    if (tm.seq && !tm.write && !is_kit()) { if (!step_edit(E_OCT, d)) tr->pen = (uint8_t)rt_clamp(tr->pen + 12 * d, 24, 96); return; }
    tr->oct = (int8_t)rt_clamp(tr->oct + d, -2, 2);
    if (tr->oct > 0) *p++ = '+';
    put_i(p, tr->oct);
    pop("OCTAVE", s);
}
static void press_play(void)
{
    if (song.on) { all_up(); SONG_LOCK(); song_stop(); SONG_UNLOCK(); return; }
    song.rec = 0;
    if (song.armed) { song.armed = 0; song.rec = 1; song.pass++; }
    SONG_LOCK(); song_start(); SONG_UNLOCK();
}
static void press_rec(void)
{
    if (tm.seq) { all_up(); tm.write ^= 1u; if (tm.write) pop("WRITE", "PLAY THE NOTES"); return; }
    if (song.rec) { song.rec = 0; all_up(); }
    else if (song.armed) song.armed = 0;
    else if (song.on) { song.rec = 1; song.pass++; }
    else { song.armed = 1; pop("READY", "PLAY A KEY"); }
}
static void press_undo(void) { pop("UNDO", song_undo(tm.sel) ? "LAST CHANGE GONE" : "NOTHING TO UNDO"); tm.bar = (uint32_t)rt_min((int32_t)tm.bar, T()->bars - 1); }
static void press_home(void)
{
    if (tm.breed) tm.breed = 0;
    else if (here()) send_home();
    else if (tm.seq) tm.all ^= 1u;
    else call_visitor();
}
static void press_place(uint32_t i) { if (tm.breed) pick_partner(i); else if (i == tm.sel) toggle_mute(); else pick_track(i); }

/* ---- a new team */
static void wild_of(crit_t *k, uint32_t type)   /* a random creature of a type that is easy to play in tune */
{
    static creature_t c;
    uint32_t n;
    for (n = 0; n < 20000u; n++) {
        wild(c.dna, rand32());
        creature_sound(&c);
        if (c.type == type && c.t.noise < 60 && (type == BELL || type == DRUM || c.t.metal < 40)) break;
    }
    crit_make(k, c.dna);
}
static void new_game(uint32_t full)             /* one drum creature and five empty places, or six at once */
{
    static const uint8_t ROLES[TEAM] = {DRUM, BASS, PAD, LEAD, PLUCK, BELL};
    uint32_t i;
    all_up();
    SONG_LOCK(); song_stop(); SONG_UNLOCK();
    nbox = 0; tm.sel = tm.bar = tm.step = tm.part = tm.seq = tm.all = tm.write = tm.breed = 0;
    song.bpm = 100; song.scale = 2;
    for (i = 0; i < TEAM; i++) {
        track_t *tr = &track[i];
        SONG_LOCK();
        tr->n = 0; tr->npast = 0; tr->mark = MARK_NONE; tr->bars = 2; tr->shape = tr->other = 0; tr->oct = 0; tr->level = 80; tr->mute = 0; tr->pen = 60;
        SONG_UNLOCK();
        tm.ng[i] = 0;
        own[i].used = 0;
        if (!i || full) wild_of(&own[i], ROLES[i]);
        cast_track(i);
        tr->shape = full && ROLES[i] == PAD ? 3 : 0; tr->other = 0;
    }
}

/* ---- the save: everything that a power-off must not take. One record that fits a slot of the flash */
#define SAVE_VER 0x31305452u                    /* "RT01" */
#define SAVE_MAX 16372u
typedef struct {
    uint32_t ver, seq;
    uint8_t scale, bpm, sel, nbox;
    struct { uint8_t used, ng, level, mute, bars, shape, other, kit; int8_t oct; uint8_t pen; uint16_t n; } t[TEAM];
    uint8_t data[1];                            /* dna of the team, dna and kin of the guests, dna of the box, the notes */
} save_t;
_Static_assert(sizeof(save_t) + TEAM * DNA + TEAM * MAXGUESTS * (DNA + NAMES) + NBOX * DNA + TEAM * MAXEV * 5 <= SAVE_MAX, "the save does not fit its slot");
static uint32_t save_buf[SAVE_MAX / 4u] RT_POOL;
static uint8_t *bytes_out(uint8_t *p, const void *s, uint32_t n) { const uint8_t *q = (const uint8_t *)s; while (n--) *p++ = *q++; return p; }
static const uint8_t *bytes_in(void *d, const uint8_t *p, uint32_t n) { uint8_t *q = (uint8_t *)d; while (n--) *q++ = *p++; return p; }
static void team_pack(uint32_t *buf, uint32_t seq)
{
    save_t *s = (save_t *)buf;
    uint8_t *p = s->data;
    uint32_t i, k;
    for (i = 0; i < SAVE_MAX / 4u; i++) buf[i] = 0;
    s->ver = SAVE_VER; s->seq = seq; s->scale = (uint8_t)song.scale; s->bpm = (uint8_t)song.bpm; s->sel = (uint8_t)tm.sel; s->nbox = (uint8_t)nbox;
    for (i = 0; i < TEAM; i++) {
        const track_t *tr = &track[i];
        int kit = own[i].used && own[i].c.type == DRUM, is = tr->cast.kind == KIT;   /* a guest may play: the save is about your own */
        s->t[i].used = own[i].used; s->t[i].ng = (uint8_t)tm.ng[i]; s->t[i].level = (uint8_t)tr->level; s->t[i].mute = tr->mute; s->t[i].bars = tr->bars;
        s->t[i].shape = kit == is ? tr->shape : tr->other; s->t[i].other = kit == is ? tr->other : tr->shape; s->t[i].oct = tr->oct; s->t[i].pen = tr->pen;
        if (own[i].used) p = bytes_out(p, own[i].c.dna, DNA);
        for (k = 0; k < tm.ng[i]; k++) { p = bytes_out(p, guest[i][k].c.dna, DNA); p = bytes_out(p, guest[i][k].kin, NAMES); }
    }
    for (i = 0; i < nbox; i++) p = bytes_out(p, box[i], DNA);
    for (i = 0; i < TEAM; i++) {
        const track_t *tr = &track[i];
        for (k = 0; k < (uint32_t)tr->n; k++) {
            const ev_t *e = &tr->ev[k];
            uint32_t w = e->t | (uint32_t)e->len << 11 | (uint32_t)(e->part + 1) << 22 | (uint32_t)e->note << 25;
            if (!e->len) continue;
            p = bytes_out(p, &w, 4); *p++ = e->vel;
            s->t[i].n++;
        }
    }
}
static int team_unpack(const uint32_t *buf)     /* 0 = this record is not one of ours; nothing changed */
{
    const save_t *s = (const save_t *)buf;
    const uint8_t *p = s->data;
    uint32_t i, k, size = 0;
    if (s->ver != SAVE_VER || s->scale >= NSCALE || s->bpm < 50 || s->bpm > 200 || s->sel >= TEAM || s->nbox > NBOX) return 0;
    for (i = 0; i < TEAM; i++) {
        if (s->t[i].used > 1 || s->t[i].ng > MAXGUESTS || s->t[i].n > MAXEV || s->t[i].level > 120 || s->t[i].mute > 1 || s->t[i].shape >= NSHAPE || s->t[i].other >= NSHAPE
            || (s->t[i].bars != 1 && s->t[i].bars != 2 && s->t[i].bars != 4) || s->t[i].oct < -2 || s->t[i].oct > 2) return 0;
        size += s->t[i].used * (uint32_t)DNA + s->t[i].ng * (uint32_t)(DNA + NAMES) + s->t[i].n * 5u;
    }
    if (sizeof(save_t) + size + s->nbox * (uint32_t)DNA > SAVE_MAX) return 0;
    all_up();
    SONG_LOCK(); song_stop(); SONG_UNLOCK();
    song.scale = s->scale; song.bpm = s->bpm;
    tm.sel = s->sel; tm.bar = tm.step = tm.part = tm.seq = tm.all = tm.write = tm.breed = 0;
    for (i = 0; i < TEAM; i++) {
        tm.at[i] = -1; tm.ng[i] = s->t[i].ng; own[i].used = 0;
        if (s->t[i].used) { p = bytes_in(own[i].c.dna, p, DNA); crit_make(&own[i], own[i].c.dna); }
        for (k = 0; k < tm.ng[i]; k++) {
            crit_t *g = &guest[i][k];
            p = bytes_in(g->c.dna, p, DNA); crit_make(g, g->c.dna);
            p = bytes_in(g->kin, p, NAMES); g->kin[NAMES - 1] = 0;
        }
    }
    nbox = s->nbox;
    for (i = 0; i < nbox; i++) p = bytes_in(box[i], p, DNA);
    for (i = 0; i < TEAM; i++) {
        track_t *tr = &track[i];
        set_place(i, own[i].used ? &own[i] : 0, 1);
        SONG_LOCK();
        tr->npast = 0; tr->mark = MARK_NONE; tr->n = 0; tr->bars = s->t[i].bars; tr->level = s->t[i].level; tr->mute = s->t[i].mute; tr->oct = s->t[i].oct;
        tr->shape = (uint8_t)rt_min(s->t[i].shape, tr->cast.kind == KIT ? NBEAT - 1 : NSHAPE - 1); tr->other = s->t[i].other; tr->pen = (uint8_t)rt_clamp(s->t[i].pen, 24, 96);
        for (k = 0; k < s->t[i].n; k++) {
            uint32_t w;
            p = bytes_in(&w, p, 4);
            ev_add(tr, (int32_t)(w & 2047u), (int32_t)(w >> 11 & 2047u), (int32_t)(w >> 25), rt_min((int32_t)(w >> 22 & 7u), 4) - 1, *p++, -1);
        }
        SONG_UNLOCK();
    }
    return 1;
}
static uint32_t team_hash(const uint32_t *buf)  /* of the record without its number: did anything change? */
{
    uint32_t i, x = 2166136261u;
    for (i = 2; i < SAVE_MAX / 4u; i++) x = (x ^ buf[i]) * 16777619u;
    return x;
}

/* ---- every pass of the main loop */
static void team_poll(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < TEAM; i++) {
        if (pend[i] && !track[i].next_on) { pend[i] = 0; who[i] = whon[i]; }
        if (track[i].hits != tm.seen[i]) { tm.seen[i] = track[i].hits; tm.hit_at[i] = fm1_ms; }
    }
    for (i = 0; i < NV; i++) n += synth[i].stage < ST_OFF;
    if (n > tm.voices_most) tm.voices_most = n;
    if (tm.aud_on && fm1_ms - tm.aud_at > 260u) { tm.aud_on = 0; if (!held_n()) { SONG_LOCK(); all_off(tm.aud_owner); SONG_UNLOCK(); } }
}
