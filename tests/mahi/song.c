/* plays an ops file from song.js and prints what the C engine makes of it */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt_song.h"
static uint32_t H;
static void h(uint32_t x) { int k; for (k = 0; k < 32; k += 8) H = (H ^ ((x >> k) & 255u)) * 16777619u; }
static struct { take_t h; uint8_t note[4]; uint32_t n, owner; } down[8];
static uint32_t ndown;
static void up(uint32_t j)
{
    uint32_t k;
    song_up(&down[j].h);
    for (k = 0; k < down[j].n; k++) note_off(down[j].owner, down[j].note[k]);
    for (; j + 1 < ndown; j++) down[j] = down[j + 1];
    ndown--;
}
int main(int argc, char **argv)
{
    static creature_t cr[TEAM], nextc[TEAM], got;
    static int have[TEAM];
    char line[128];
    uint32_t uid = 0, k;
    FILE *f = fopen(argv[1], "r");
    (void)argc;
    song_init();
    while (fgets(line, sizeof line, f)) {
        int a = 0, b = 0, c = 0, d = 0, e = 0, g = 0, n = sscanf(line + 1, "%d %d %d %d %d %d", &a, &b, &c, &d, &e, &g);
        track_t *tr = &track[a % TEAM];
        uint8_t nt[4];
        (void)n;
        switch (line[0]) {
        case 'r': H = 2166136261u; while (a--) { int32_t o[RT_BLOCK] = {0}; uint32_t i; song_run(o); for (i = 0; i < RT_BLOCK; i++) h((uint32_t)o[i]); }
            printf("r %d %08x\n", song.tick, H); break;
        case 'c': { creature_t *x = &nextc[a]; cast_t q; wild(x->dna, (uint32_t)b); creature_make(x); cast_make(&q, x, ++uid);
            if (song.on) { tr->next = q; tr->next_on = 1; } else song_cast((uint32_t)a, &q); break; }
        case 'd': k = ndown++; memset(&down[k], 0, sizeof down[k]);
            if (c >= 0) { song_down(&down[k].h, (uint32_t)a, 0, 0, c, d); hit_part((uint32_t)a, &tr->cast, (uint32_t)c, levelled(d, tr)); }
            else { uint32_t i, m = chord(nt, b, tr->shape, song.scale); song_down(&down[k].h, (uint32_t)a, nt, m, -1, d); down[k].owner = LIVE(a); down[k].n = m;
                for (i = 0; i < m; i++) { down[k].note[i] = nt[i]; note_on(LIVE(a), &tr->cast.v[0], nt[i], levelled(d, tr)); } }
            break;
        case 'u': up((uint32_t)a); break;
        case 'p': if (song.on) { fpos_t p; while (fgetpos(f, &p), fgets(line, sizeof line, f) && line[0] == 'u' && ndown) up((uint32_t)atoi(line + 1)); fsetpos(f, &p); song_stop(); }
            else { song.rec = 0; if (song.armed) { song.armed = 0; song.rec = 1; song.pass++; } song_start(); } break;
        case 'e': if (song.rec) song.rec = 0; else if (song.armed) song.armed = 0; else if (song.on) { song.rec = 1; song.pass++; } else song.armed = 1; break;
        case 'b': if (tr->n < 60) song_bars((uint32_t)a, (uint32_t)b); break;
        case 'z': song_undo((uint32_t)a); break;
        case 's': if (tr->cast.kind == KIT) step_hit((uint32_t)a, b, c, 100);
            else { uint32_t m; song_mark((uint32_t)a, MARK_NONE); m = chord(nt, d, tr->shape, song.scale); step_notes((uint32_t)a, b, nt, m, 100, e); } break;
        case 'k': tr->level = (int16_t)b; tr->shape = (uint8_t)c; song.scale = (uint32_t)d; song.bpm = e; tr->mute = (uint8_t)g; if (g) all_off((uint32_t)a); break;
        case 'v': { const creature_t *team[TEAM]; visit_t v; for (k = 0; k < TEAM; k++) team[k] = have[k] ? &cr[k] : 0;
            if (visitor(&got, &v, team, (uint32_t)a, (uint32_t)b)) { H = 2166136261u; for (k = 0; k < DNA; k++) h(got.dna[k]); printf("v %u %s %08x\n", v.how, got.name, H); } else printf("v none\n"); break; }
        case 't': H = 2166136261u; for (k = 0; k < (uint32_t)tr->n; k++) { ev_t *x = &tr->ev[k]; h(x->t); h(x->len); h(x->part >= 0 ? 0 : x->note); h(x->vel); h((uint32_t)(int32_t)x->part); }
            printf("t %d %d %u %u %08x\n", a, tr->n, tr->bars, tr->shape, H); break;
        }
        for (k = 0; k < TEAM; k++) { static uint8_t seen[TEAM]; if (track[k].casts != seen[k]) { seen[k] = track[k].casts; cr[k] = nextc[k]; have[k] = 1; } }
    }
    printf("steals %u\n", steals);
    return 0;
}
