/* prints one line per seed: everything the model makes. model.js prints the same from the prototype */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt_model.h"
#include "rt_sprite.h"
static uint32_t H;
static void h(uint32_t x) { H = (H ^ (x & 255u)) * 16777619u; H = (H ^ (x >> 8 & 255u)) * 16777619u; H = (H ^ (x >> 16 & 255u)) * 16777619u; H = (H ^ x >> 24) * 16777619u; }
static void hv(const voice_t *v)
{
    h(v->algo); h((uint32_t)v->ratioA); h((uint32_t)v->ratioB); h((uint32_t)v->ratioC); h((uint32_t)v->depthB); h((uint32_t)v->depthC); h(v->feedback);
    h((uint32_t)v->attackMs); h((uint32_t)v->decayMs); h((uint32_t)v->sustain); h((uint32_t)v->releaseMs); h((uint32_t)v->brightMs); h((uint32_t)v->noise);
    h((uint32_t)v->drop); h((uint32_t)v->vibrato); h((uint32_t)v->octave); h((uint32_t)v->kAtk); h((uint32_t)v->kDec); h((uint32_t)v->kRel); h((uint32_t)v->kBright);
    h((uint32_t)v->brightSus); h((uint32_t)v->kNoise); h((uint32_t)v->kDrop); h((uint32_t)v->vib64); h(v->lfoInc);
}
int main(int argc, char **argv)
{
    uint32_t a = (uint32_t)atoi(argv[1]), b = (uint32_t)atoi(argv[2]), s;
    (void)argc;
    for (s = a; s < b; s++) {
        static creature_t c;
        static uint8_t px[SW * SW], prev[DNA], kid[DNA], shown[4];
        const uint8_t *t = (const uint8_t *)&c.t;
        uint32_t i, k, f, nf;
        memcpy(prev, c.dna, DNA);
        wild(c.dna, s);
        if (s % 3u == 1u) mutate(c.dna, 5, 80, s * 77u, 24);
        if (s % 3u == 2u) { inherit(kid, prev, c.dna, 4, s * 31u, shown); memcpy(c.dna, kid, DNA); }
        creature_make(&c);
        printf("%u %s %s", s, c.name, TYPE_NAME[c.type]);
        for (i = 0; i < NTRAIT; i++) printf(" %u", t[i]);
        H = 2166136261u; hv(&c.v); printf(" v%08x", H);
        H = 2166136261u; for (i = 0; i < DNA; i++) h(c.dna[i]); printf(" d%08x", H);
        H = 2166136261u; for (i = 0; i < NPAL; i++) h(c.pal[i]); printf(" p%08x", H);
        nf = c.type == DRUM ? 6 : 3;
        for (f = 0; f < nf; f++) { sprite(px, &c, (int32_t)f); H = 2166136261u; for (i = 0; i < SW * SW; i++) h(px[i]); printf(" f%08x", H); }
        if (c.type == DRUM) {
            voice_t kit[4]; uint8_t note[4];
            make_kit(kit, note, &c.v);
            H = 2166136261u; for (k = 0; k < 4u; k++) { hv(&kit[k]); h(note[k]); } printf(" k%08x", H);
            H = 2166136261u; for (k = 0; k < 3u; k++) for (i = 0; i < 16u; i++) h(c.beat.parts[k][i]); h(c.beat.swing); h((uint32_t)c.beat.open); printf(" b%08x", H);
        }
        printf("\n");
    }
    return 0;
}
