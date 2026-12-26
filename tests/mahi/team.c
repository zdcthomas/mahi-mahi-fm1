/* random hands on the panel: nothing may break, and a save must bring back the same team */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static uint32_t fm1_ms, ent;
#define RT_ENTROPY() (++ent * 7919u)
static int locked;
static void lock(void) { if (locked++) { printf("FAIL nested lock\n"); exit(1); } }
static void unlock(void) { if (--locked) { printf("FAIL unlock\n"); exit(1); } }
#define SONG_LOCK() lock()
#define SONG_UNLOCK() unlock()
#include "rt_team.h"
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s (action %u, seed %u)\n", __LINE__, #x, step, seed); exit(1); } } while (0)
static uint32_t a[SAVE_MAX / 4], b[SAVE_MAX / 4];
int main(int argc, char **argv)
{
    uint32_t seed = (uint32_t)atoi(argv[1]), n = (uint32_t)atoi(argv[2]), step, i, k, kept = 0, bred = 0, saves = 0, visits = 0, maxev = 0;
    (void)argc;
    srand(seed); chance = seed * 99991u + 1u;
    song_init(); new_game(seed & 1u);
    for (step = 0; step < n; step++) {
        int r = rand() % 100;
        uint32_t q = (uint32_t)rand();
        if (r < 30) { uint32_t m = 1u + q % 60u; while (m--) { int32_t o[RT_BLOCK] = {0}; song_run(o); for (i = 0; i < RT_BLOCK; i++) CHECK(o[i] < 1000000 && o[i] > -1000000); } fm1_ms += 40; }
        else if (r < 48) { k = q % 27u; if (tm.seq && !tm.write) seq_key(k); else key_down(k, F3 + (int32_t)k + 12 * T()->oct, drum_part(k), 100); }
        else if (r < 60) key_up(q % 27u);
        else if (r < 76) turn(q % 7u, q & 64u ? 1 : -1);
        else if (r < 80) press_place(q % 6u);
        else if (r < 83) { uint32_t was = here(); press_home(); visits += !was && here(); }
        else if (r < 86) { if (judging()) { keep_guest(); kept++; } else press_undo(); }
        else if (r < 89) { uint32_t was = tm.breed; press_breed(); bred += was && !tm.breed; }
        else if (r < 91) toggle_seq();
        else if (r < 93) press_play();
        else if (r < 95) press_rec();
        else if (r < 97) octave_by(q & 1u ? 1 : -1);
        else if (r < 98 && !song.on) {
            all_up(); team_poll();
            for (i = 0; i < TEAM; i++) if (tm.at[i] >= 0) play_guest(i, -1);   /* (a load starts with your own) */
            team_poll();
            team_pack(a, 1); CHECK(team_unpack(a)); team_pack(b, 1);
            for (i = 0; i < SAVE_MAX; i++) { if (((uint8_t *)a)[i] != ((uint8_t *)b)[i]) printf("byte %u: %u, %u\n", i, ((uint8_t *)a)[i], ((uint8_t *)b)[i]); CHECK(((uint8_t *)a)[i] == ((uint8_t *)b)[i]); }
            saves++;
            for (k = 0; k < 20; k++) { memcpy(b, a, sizeof b); ((uint8_t *)b)[4u + (uint32_t)rand() % 140u] = (uint8_t)rand(); if (team_unpack(b)) team_unpack(a); }   /* a damaged record: refused, or harmless */
        }
        team_poll();
        CHECK(tm.sel < TEAM && tm.step < 16 && tm.bar < T()->bars && nbox <= NBOX && tm.part < 4);
        for (i = 0; i < TEAM; i++) {
            const track_t *t = &track[i];
            const crit_t *p = playing(i), *w = pend[i] ? &whon[i] : &who[i];
            CHECK(tm.ng[i] <= MAXGUESTS && tm.at[i] >= -1 && tm.at[i] < (int32_t)tm.ng[i] && t->n >= 0 && t->n <= MAXEV && t->npast <= NUNDO);
            CHECK((p != 0) == (w->used != 0)); if (p) CHECK(same_dna(p->c.dna, w->c.dna));
            CHECK(t->next_on == pend[i] && t->shape < (t->cast.kind == KIT ? NBEAT : NSHAPE));
            CHECK(t->cast.kind == (who[i].used ? who[i].c.type == DRUM ? KIT : NOTES : NOBODY));
            if (t->n > (int)maxev) maxev = (uint32_t)t->n;
            for (k = 0; k < (uint32_t)t->n; k++) CHECK(t->ev[k].t < 4 * TICKS && t->ev[k].len < 4 * TICKS && t->ev[k].part < 4 && t->ev[k].note < 128);
        }
    }
    printf("ok seed %u: %u actions, %u visitors, %u kept, %u bred, %u saves, most notes in a loop %u, voices %u, cuts %u\n", seed, n, visits, kept, bred, saves, maxev, tm.voices_most, steals);
    return 0;
}
