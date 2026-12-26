/* the tutorial: a student who does only what the screen says gets to the end, from a clean start and after any detour */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static uint32_t fm1_ms, ent;
#define RT_ENTROPY() (++ent * 7919u)
#define SONG_LOCK() ((void)0)
#define SONG_UNLOCK() ((void)0)
#include "rt_tut.h"
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s (seed %u, step %u: %s / %s)\n", __LINE__, #x, seed, tut.i, tut.a, tut.b); exit(1); } } while (0)
static uint32_t seed, cut, longest;
static uint32_t rnd32(void) { static uint32_t x = 1; x = xorshift(x ^ seed * 2654435761u ^ 1u) + 0x9E3779B9u; return x >> 4; }
static void look(void)                          /* every line fits; only a long name may be cut */
{
    uint32_t a = (uint32_t)strlen(tut.a), b = (uint32_t)strlen(tut.b);
    if (a > longest) longest = a;
    if (b > longest) longest = b;
    if (a > TU_WIDE || b > TU_WIDE) { cut++; if (tut.on && !strstr(tut.a, " IS ") && !strstr(tut.b, "SELECT ")) CHECK(!"a line is too long"); }
}
static void wait_ms(uint32_t ms)
{
    uint32_t t = fm1_ms + ms;
    while (fm1_ms < t) { int32_t o[RT_BLOCK]; uint32_t k; for (k = 0; k < 14u; k++) { memset(o, 0, sizeof o); song_run(o); } fm1_ms += 10u; team_poll(); tut_poll(); look(); }
}
static void key(uint32_t k) { if (tm.seq && !tm.write) seq_key(k); else { key_down(k, F3 + (int32_t)k + 12 * T()->oct, drum_part(k), 100); wait_ms(120); key_up(k); } wait_ms(60); }
static void button(uint32_t b)
{
    if (b == H_HOME) press_home(); else if (b == H_SAVE) { if (judging()) keep_guest(); else press_undo(); } else if (b == H_ARP) press_breed(); else if (b == H_SEQ) toggle_seq();
    else if (b == H_PLAY) press_play(); else if (b == H_REC) press_rec(); else if (b >= H_FX && b < H_FX + 6u) press_place(b - H_FX); else CHECK(!"no such button");
    wait_ms(40);
}
static void obey(void)                          /* reads the text, does that */
{
    static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    char a[96];
    uint32_t k, n;
    strcpy(a, tut.a);
    if (strstr(a, "WAIT") || strstr(tut.b, "WAIT")) { if (!song.on) CHECK(!"waits for a bar, but the loop does not play"); wait_ms(300); return; }
    if (strstr(a, "TURN ALGORITHM")) { turn(K_ALGORITHM, rnd32() & 1u ? 1 : -1); wait_ms(80); if (strstr(a, "KEY")) key(WHITE[rnd32() & 15u]); return; }
    if (strstr(a, "TURN KNOB 1")) { turn(K_1, rnd32() & 1u ? 1 : -1); wait_ms(80); return; }
    if (strstr(a, "TURN PRESETS")) { turn(K_PRESETS, 1); wait_ms(80); return; }
    if (strstr(a, "WHITE KEY") || strstr(a, "PLAY") == a || strstr(tut.b, "PLAY")) if (!strstr(a, "PRESS PLAY") && !strstr(tut.b, "RECORD WHAT") && tut.i != TU_KEEP2) { key(WHITE[rnd32() & 15u]); return; }
    for (k = n = 0; k < 14u; k++) n += tut.hint >> k & 1u;
    CHECK(n > 0);
    n = rnd32() % n;                            /* two are possible (keep, or let go): one of them */
    for (k = 0; k < 14u; k++) if (tut.hint >> k & 1u && !n--) { button(k); return; }
}
static void mess(void)                          /* hands that do not read */
{
    uint32_t q = rnd32(), r = rnd32() % 10u;
    if (r < 4u) key(q % 27u); else if (r < 7u) { turn(q % 7u, q & 64u ? 1 : -1); wait_ms(20); } else if (r < 9u) button(2u + q % 12u); else octave_by(q & 1u ? 1 : -1);
}
int main(int argc, char **argv)
{
    uint32_t from = (uint32_t)atoi(argv[1]), to = (uint32_t)atoi(argv[2]), most = 0, sum = 0, show = argc > 3;
    song_init();
    for (seed = from; seed < to; seed++) {
        uint32_t n = 0, t0, messy = seed % 4u, i, was = ~0u;
        ent = seed * 131u; chance = seed * 99991u + 1u;
        tm.keys = tm.taps = tm.turns = seed; tut_start(seed & 1u);
        t0 = fm1_ms;
        while (tut.i < TU_END) {
            wait_ms(20);
            if (show && (tut.i * 2u + tut.done) != was) { was = tut.i * 2u + tut.done; printf("%2u %s %-28s | %s\n", tut.i, tut.done ? "ok" : "do", tut.a, tut.b); }
            if (tut.done) { if (messy > 1u) for (i = rnd32() % 4u; i--;) mess(); else wait_ms(200); continue; }
            if (messy > 1u && !(rnd32() & 7u) && n < 400u) for (i = rnd32() % 12u; i--;) mess();
            if (tut.done || tut.i == TU_END) continue;   /* (the detour did the step) */
            obey();
            CHECK(++n < 2000u);
        }
        CHECK(own_n() >= 2u);
        if (messy < 2u) { if (n > most) most = n; sum += (fm1_ms - t0) / 1000u; }
        for (i = 0; i < NTUT; i++) { tut_go(i); tut_poll(); look(); mess(); }   /* skips: any step, on any page */
        tut.on = 0; song_stop();
    }
    printf("ok tutorial %u..%u: at most %u actions, %u s on average (it reads fast), longest line %u, cut names %u\n", from, to, most, sum / ((to - from) / 2u + 1u), longest, cut);
    return 0;
}
