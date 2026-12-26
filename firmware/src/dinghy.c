/* SPDX-License-Identifier: GPL-3.0-only */
/* Mahi Mahi, on Dinghy: sound creatures that you meet, play, keep and breed. A genome makes a creature's FM voice, its
 * body and its name; a team of six plays the tracks of a small groovebox.
 *
 *   rt_model.h   genome -> voice, traits, type, name, colours, beat; mutation and inheritance
 *   rt_sprite.h  traits -> the picture
 *   rt_song.h    the FM voices and the six loops (the audio interrupt), the step edits, visitors
 *   rt_team.h    the team, guests, breeding, what each control does, the save record
 *   rt_tut.h     the tutorial
 *   rt_ui.h      the screens and the lights
 * The model, the pictures and the sound are a port of prototype/, equal bit for bit (tests/mahi/run.sh).
 *
 *              the team                       STEPS (SEQ)                        BREED (ARP)
 *   keys       play the selected creature     white: steps, black: bar and drum
 *   FX SCL ENV LFO EDIT GLO                   places 1 to 6; the same again: mute   parent 2
 *   HOME       a visitor / let go             one track or all six               cancel
 *   SAVE       undo; keep, while a guest plays
 *   ARP        breed                                                             make the child
 *   PLAY, REC  play, record                   REC: write the notes that you play
 *   OCT- OCT+  the octave                     the octave of the marked step
 *   SELECT     the place                      the step                           parent 1
 *   PRESETS    swap a creature in; compare the guests                            parent 2
 *   ALGORITHM  what one key plays: a note to a seventh chord; a drum creature: how much of its own beat
 *   KNOB 1..4  level, loop bars, scale, tempo   note or drum, length, loudness, tempo
 *   MASTER     the volume (platform.c)
 *   OCT- and OCT+ together: a new team, six at once, the last team, the tutorial (it starts by itself when no team is saved)
 *   MIDI in    notes for the selected creature (a drum creature takes the General MIDI kick, snare and hats)
 * The team saves itself when the loop is stopped and you do nothing for 3 seconds. */
#include <stdint.h>
static void app_idle(void);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: keys and MIDI */
#define LCD_MIRROR 1                            /* what is painted also goes to FM-1 Mirror: kit_mirror.h */
#define APP_NAME "MAHI MAHI"
#define CV_MAX (240u * 240u)                    /* the whole picture, kept in RAM: 113 KB of the pool */
#include "platform.c"
#define SONG_LOCK() fm1_irq_off()
#define SONG_UNLOCK() fm1_irq_on()
#define RT_POOL __attribute__((section(".pool")))
#ifdef DINGHY_HOST
#define NOW_TICKS() 0u
#define RT_ENTROPY() fm1_ms
#else
#define NOW_TICKS() fm1_ticks()
#define RT_ENTROPY() (rng() ^ fm1_ticks())      /* the hardware generator, and the moment */
#endif
#include "rt_ui.h"
static void quiet_now(void);
#include "kit_mirror.h"                         /* FM-1 Mirror: the screen on a computer */
#define BACKUP_STOP() quiet_now()
#define BACKUP_TAG0 'R'
#define BACKUP_TAG1 'T'
#include "kit_backup.h"                         /* the backup page: the saved teams to a file and back */

/* ---- the audio interrupt: 256 frames have 5.8 ms */
#define BLOCK_TICKS 139320u                     /* 256 / 44100 s at 24 MHz */
static volatile uint32_t snd_ticks, snd_most;   /* the time of the last one, and the longest */
static voice_t click_v;
static int32_t soft(int32_t x)                  /* full scale is 32767: above half of it, bend (six creatures can be loud) */
{
    int32_t a = x < 0 ? -x : x, d = a - 16384;
    if (d <= 0) return x;
    a = 16384 + (int32_t)((uint32_t)rt_min(d, 131071) * 16383u / (uint32_t)(rt_min(d, 131071) + 16383));
    return x < 0 ? -a : a;
}
static void app_audio(int32_t *out, uint32_t n)
{
    static int32_t beat_was = -1;
    uint32_t t0 = NOW_TICKS(), b, i, t;
    for (b = 0; b < n; b += RT_BLOCK) {
        int32_t o[RT_BLOCK];
        for (i = 0; i < RT_BLOCK; i++) o[i] = 0;
        song_run(o);
        for (i = 0; i < RT_BLOCK; i++) { int32_t y = soft(o[i]); out[2u * (b + i)] += y; out[2u * (b + i) + 1u] += y; }
    }
    if (song.on && song.rec) {                  /* a click while you record */
        int32_t q = song.tick / 96;
        if (q != beat_was) { beat_was = q; note_on(OWN_CLICK, &click_v, q % 4 ? 84 : 91, 20); }
    } else beat_was = -1;
    t = NOW_TICKS() - t0;
    snd_ticks = t;
    if (t > snd_most && fm1_ms > 1500u) snd_most = t;   /* (the start is not music) */
    if (t > BLOCK_TICKS * 7u / 10u && nv_use > 8u) {   /* too long: fewer voices, before it crackles */
        nv_use -= 2u;
        for (i = nv_use; i < NV; i++) synth[i].stage = ST_OFF;
    }
}
static void quiet_now(void) { all_up(); SONG_LOCK(); song_stop(); for (uint32_t i = 0; i < 13u; i++) all_off(i); SONG_UNLOCK(); }
static int silent(void) { uint32_t i; for (i = 0; i < NV; i++) if (synth[i].stage < ST_OFF) return 0; return 1; }

/* ---- the flash: the team in slots 0 and 1 in turn (a save that the power cuts leaves the other one), the last team in 2 */
static uint32_t save_seq, save_hash, save_seen, save_bad;
static uint32_t load_buf[SAVE_MAX / 4u] RT_POOL;
static int team_save(uint32_t again)            /* 0 = the flash has the team; only when silent: an erase stalls the sound. again: try once more after a failure */
{
    uint32_t h;
    team_pack(save_buf, save_seq + 1u);
    h = team_hash(save_buf);
    if (h == save_hash && !(again && save_bad)) return save_bad ? -1 : 0;
    if (slot_save((save_seq + 1u) & 1u, save_buf, SAVE_MAX)) { pop("THE TEAM IS", "NOT SAVED"); save_hash = h; save_bad = 1; return -1; }   /* (no second try until something changes) */
    save_seq++; save_hash = h; save_bad = 0;
    return 0;
}
static void team_load(void)
{
    uint32_t k, best = 2, seq = 0;
    for (k = 0; k < 2u; k++)
        if (!slot_load(k, load_buf, SAVE_MAX) && load_buf[0] == SAVE_VER && (best == 2u || (int32_t)(load_buf[1] - seq) > 0)) { best = k; seq = load_buf[1]; }
    for (; best < 2u; best = best == (seq & 1u) ? (seq & 1u) ^ 1u : 2u) {   /* the newest one; if it does not read, the other */
        if (!slot_load(best, load_buf, SAVE_MAX) && team_unpack(load_buf)) { save_seq = seq; team_pack(save_buf, seq); save_hash = team_hash(save_buf); return; }
    }
    tut_start(1);                               /* the first start */
}
static void wait_silent(void) { uint32_t t = fm1_ms; quiet_now(); while (!silent() && fm1_ms - t < 1500u) platform_poll(); }
static void menu_new(uint32_t full)             /* the team that plays now becomes the last team */
{
    wait_silent();
    team_pack(save_buf, 0);
    if (slot_save(2, save_buf, SAVE_MAX)) { pop("NO NEW TEAM:", "SAVE FAILED"); return; }   /* never lose a team */
    new_game(full);
    pop("A NEW TEAM", "HAS COME");
}
static void menu_last(void)                     /* the two teams change places */
{
    if (slot_load(2, load_buf, SAVE_MAX) || load_buf[0] != SAVE_VER) { pop("NO TEAM", "TO BRING BACK"); return; }
    wait_silent();
    team_pack(save_buf, 0);
    if (!team_unpack(load_buf)) { pop("NO TEAM", "TO BRING BACK"); return; }
    if (slot_save(2, save_buf, SAVE_MAX)) { team_unpack(save_buf); pop("NOT CHANGED:", "SAVE FAILED"); return; }
    pop("YOUR LAST TEAM", "IS BACK");
}

/* The tutorial has a team of its own, only in RAM. Yours is in the flash meanwhile (nothing is saved before the end) */
static void tut_open(void)
{
    wait_silent();
    if (team_save(1)) { pop("NO TUTORIAL:", "SAVE FAILED"); return; }
    tut_start(0);
}
static void tut_close(uint32_t keep)            /* keep: your old team becomes the last team, as with a new team */
{
    wait_silent();
    if (!tut.first && keep && (slot_load(save_seq & 1u, load_buf, SAVE_MAX) || slot_save(2, load_buf, SAVE_MAX))) { pop("NOT KEPT:", "SAVE FAILED"); return; }
    tut.on = 0;
    if (tut.first || keep) { if (!team_save(1)) pop("THIS TEAM", "IS YOURS"); }
    else { team_load(); pop("YOUR TEAM", "IS BACK"); }
}

/* ---- the panel and MIDI. Also from app_idle, while the screen goes out */
_Static_assert((int)H_FX == (int)BTN_FX && (int)H_HOME == (int)BTN_HOME && (int)H_SAVE == (int)BTN_SAVE && (int)H_ARP == (int)BTN_ARP && (int)H_SEQ == (int)BTN_SEQ && (int)H_PLAY == (int)BTN_PLAY && (int)H_REC == (int)BTN_REC, "rt_tut.h: the button ids");
enum { DO_TUT = 100, DO_KEEP, DO_LEAVE };
static uint32_t menu_do;                        /* a choice from the menu: done by the main loop, not while the screen draws */
static void press(uint32_t b)
{
    tm.touch_at = fm1_ms;
    rand32();                                   /* the moment of each press makes the chance */
    if ((b == BTN_OCT_DOWN && (fm1_in.buttons >> BTN_OCT_UP & 1u)) || (b == BTN_OCT_UP && (fm1_in.buttons >> BTN_OCT_DOWN & 1u))) {
        if (!tm.menu) { octave_by(b == BTN_OCT_UP ? 1 : -1); tm.menu = 1; tm.pop_on = 0; all_up(); }   /* (takes back what the first of the two did) */
        return;
    }
    if (tm.menu) {
        if (b == BTN_HOME) tm.menu = 0;
        else if (tut.on) { if (b == BTN_PLAY) menu_do = DO_LEAVE; else if (b == BTN_SEQ) { tut_skip(); tm.menu = 0; } }
        else if (b == BTN_SAVE || b == BTN_SEQ || b == BTN_ARP) menu_do = b;
        else if (b == BTN_PLAY) menu_do = DO_TUT;
        return;
    }
    if (tut.on && tut.i == TU_END && (b == BTN_SAVE || b == BTN_HOME)) { menu_do = b == BTN_SAVE ? DO_KEEP : DO_LEAVE; return; }
    switch (b) {
    case BTN_OCT_DOWN: octave_by(-1); break;
    case BTN_OCT_UP: octave_by(1); break;
    case BTN_HOME: press_home(); break;
    case BTN_SAVE: if (judging()) keep_guest(); else press_undo(); break;
    case BTN_ARP: press_breed(); break;
    case BTN_SEQ: toggle_seq(); break;
    case BTN_PLAY: press_play(); break;
    case BTN_REC: press_rec(); break;
    case BTN_FX: press_place(0); break;
    case BTN_SEL: press_place(1); break;
    case BTN_ENV: press_place(2); break;
    case BTN_LFO: press_place(3); break;
    case BTN_EDIT: press_place(4); break;
    case BTN_GLO: press_place(5); break;
    default: break;
    }
}
static void midi_note(uint32_t on, uint32_t note, uint32_t vel)
{
    static const uint8_t GM[12] = {0, 1, 1, 1, 1, 0, 2, 0, 2, 0, 3, 0};   /* C kick, C# D D# E snare, F# G# hat, Bb open hat */
    tm.touch_at = fm1_ms;
    if (on) key_down(100u + note, (int32_t)note, GM[note % 12u], (int32_t)vel); else key_up(100u + note);
}
static void panel_poll(void)
{
    static uint32_t prev;
    uint32_t e, keys, down, up, k, rel;
    uint8_t st, d1, d2;
    int32_t c;
    e = fm1_input_note_edges();                 /* first the edges, then the keys: a very short press still counts */
    keys = fm1_in.notes;
    down = (keys | e) & ~prev; up = (prev | down) & ~keys; prev = keys;
    if (down) tm.touch_at = fm1_ms;
    for (k = 0; k < 27u; k++) {
        if (down >> k & 1u) {
            if (tm.menu) continue;
            if (tm.seq && !tm.write) seq_key(k); else key_down(k, F3 + (int32_t)k + 12 * T()->oct, drum_part(k), 100);
        }
        if (up >> k & 1u) key_up(k);
    }
    e = fm1_input_edges(&rel);
    for (k = 0; k < 14u; k++) if (e >> k & 1u) press(k);
    for (k = 0; k < 7u; k++)
        for (c = rt_clamp(fm1_enc_take(k), -12, 12); c; c += c < 0 ? 1 : -1) turn(k, c < 0 ? -1 : 1);
    while (midi_get(&st, &d1, &d2)) {
#ifdef RT_REMOTE                                /* a test build: channel 16 works the panel (note n: button n, CC n: knob n) */
        if ((st & 15u) == 15u) {
            if ((st & 0xF0u) == 0x90u && d2 && d1 < 14u) press(d1);
            if ((st & 0xF0u) == 0x90u && d2 && d1 == 20u) { octave_by(1); octave_by(-1); tm.menu = 1; }
            if ((st & 0xF0u) == 0xB0u && d1 < 7u) for (c = (int32_t)d2 - 64; c; c += c < 0 ? 1 : -1) turn(d1, c < 0 ? -1 : 1);
            continue;
        }
#endif
        if ((st & 0xF0u) == 0x90u && d2) midi_note(1, d1 & 127u, d2);
        else if ((st & 0xE0u) == 0x80u) midi_note(0, d1 & 127u, 0);
        else if ((st & 0xF0u) == 0xB0u && (d1 == 120u || d1 == 123u)) all_up();
    }
    team_poll();
    if (!tm.menu) tut_poll();
}
static uint32_t idle_ok;
static void app_idle(void)
{
    if (!idle_ok) return;
    idle_ok = 0; panel_poll(); idle_ok = 1;
}

static void app_main(void)
{
    static cast_t kit;
    static creature_t c;
    uint32_t drawn = 0, load = 0;
    song_init();
    from_seed(c.dna, 1);                        /* the click: the hat of creature 1 */
    creature_sound(&c); make_kit(kit.v, kit.note, &c.v);
    click_v = kit.v[2]; click_v.id = 0;
    team_load();
    for (;;) {
        if (mirror_poll()) tiles_all = 1;       /* FM-1 Mirror opened: everything drawn again */
        if (backup_poll()) { platform_poll(); continue; }
        platform_poll();
        panel_poll();
        if (menu_do) {
            uint32_t m = menu_do;
            menu_do = 0; tm.menu = 0;
            if (m == DO_TUT) tut_open(); else if (m >= DO_KEEP) tut_close(m == DO_KEEP); else if (m == BTN_ARP) menu_last(); else menu_new(m == BTN_SEQ);
            tm.touch_at = fm1_ms;
        }
        if (fm1_ms - drawn >= 33u) {
            drawn = fm1_ms;
            load += (snd_ticks * 1000u / BLOCK_TICKS - load) >> 3;
            ui_lights();
            idle_ok = 1;
            ui_draw(load, snd_most * 1000u / BLOCK_TICKS);
            lcd_sync();
            idle_ok = 0;
        }
        /* 3 s after you did something, stopped and silent: look if there is something to save */
        if (!tut.on && save_seen != tm.touch_at && !song.on && !held_n() && fm1_ms - tm.touch_at > 3000u && silent()) { save_seen = tm.touch_at; team_save(0); }
    }
}
