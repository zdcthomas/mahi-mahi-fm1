/* SPDX-License-Identifier: GPL-3.0-only */
/* Mahi Mahi: the tutorial. It asks for one action at a time, at the bottom of the real screens, and goes on when the team
 * shows that you did it; nothing is locked meanwhile. What a step asks for follows what is on the screen: with the wrong
 * page open, it asks to close that page first. The app (dinghy.c) puts your team away before and brings it back after.
 * Main loop only, no hardware. */
#pragma once
#include "rt_team.h"

enum { TU_HELLO, TU_DRUMS, TU_PLAY, TU_BEAT, TU_PLACE, TU_VISIT, TU_TRY, TU_KEEP, TU_CHORD, TU_REC, TU_RECOFF, TU_ARP, TU_CHILD, TU_KEEP2,
       TU_SEQ, TU_STEP, TU_NOTE, TU_SEQOFF, TU_MUTE, TU_END, NTUT };
#define TU_WIDE 28u                             /* letters in a line */
#define TU_READ 3500u                           /* ms: what a step taught stays this long */
enum { H_OCT_DOWN = 0, H_FX = 2, H_HOME = 8, H_SAVE = 9, H_ARP = 10, H_SEQ = 11, H_PLAY = 12, H_REC = 13 };   /* the platform's button ids */
static struct {
    uint32_t on, first, i, done, at;            /* first: there was no team before, so there is none to go back to */
    uint32_t keys, taps, turns, sel;            /* the counts when the step began */
    int32_t shape;
    uint32_t hint;                              /* the buttons that the step wants: their lights blink */
    char a[NAMES + 24], b[NAMES + 24];
} tut;

static void tut_base(void) { tut.keys = tm.keys; tut.taps = tm.taps; tut.turns = tm.turns; tut.sel = tm.sel; tut.shape = T()->shape; }
static void tut_go(uint32_t i) { tut.i = i; tut.done = 0; }
static void tut_say(const char *a, const char *b, uint32_t hint) { put(tut.a, a); put(tut.b, b); tut.hint = hint; }
static uint32_t own_n(void) { uint32_t i, n = 0; for (i = 0; i < TEAM; i++) n += own[i].used; return n; }
static int tut_place(uint32_t drum)             /* a creature of this kind must be selected; if not, ask for it */
{
    static const char *const PLACE_NAME[TEAM] = {"FX", "SCL", "ENV", "LFO", "EDIT", "GLO"};
    uint32_t i;
    const crit_t *p = playing(tm.sel);
    if (p && (drum == 2u || (p->c.type == DRUM) == drum)) return 0;
    for (i = 0; i < TEAM; i++) if (i != tm.sel && (p = playing(i)) != 0 && (drum == 2u || (p->c.type == DRUM) == drum)) break;
    if (i == TEAM && here() && !judging()) { tut_say("TURN PRESETS", "HEAR THE GUEST", 0); return 1; }
    if (i == TEAM) { tut_say("PRESS HOME", "YOU NEED A VISITOR HERE", 1u << H_HOME); return 1; }
    put(put(tut.a, "PRESS "), PLACE_NAME[i]);
    put(put(tut.b, "SELECT "), p->c.name);
    tut.hint = 1u << (H_FX + i);
    return 1;
}
/* Sets what the step says now; 1 = it is done, and the text is what it taught */
static int tut_step(void)
{
    const crit_t *p = playing(tm.sel);
    uint32_t keys = tm.keys - tut.keys, i = tut.i;
    if (tm.breed && i != TU_ARP && i != TU_CHILD && i != TU_END) { tut_say("PRESS HOME", "CLOSE THE BREED PAGE", 1u << H_HOME); return 0; }
    if (tm.seq && i < TU_SEQ) { tut_say("PRESS SEQ", "CLOSE THE STEPS", 1u << H_SEQ); return 0; }
    if (!tm.seq && (i == TU_STEP || i == TU_NOTE)) { tut_say("PRESS SEQ", "OPEN THE STEPS", 1u << H_SEQ); return 0; }
    if (tm.write && (i == TU_STEP || i == TU_NOTE)) { tut_say("PRESS REC", "STOP WRITE", 1u << H_REC); return 0; }
    switch (i) {
    case TU_HELLO:
        if (!keys) { tut_say("WELCOME TO MAHI MAHI", "PLAY A KEY", 0); return 0; }
        tut_say("LEAVE, OR SKIP A STEP:", "OCT- AND OCT+ TOGETHER", 3u << H_OCT_DOWN); return 1;
    case TU_DRUMS:
        if (tut_place(1)) return 0;
        if (keys < 5u) { put(put(tut.a, p->c.name), " IS A DRUMMER"); put(tut.b, "PLAY SOME WHITE KEYS"); tut.hint = 0; return 0; }
        tut_say("KICK, SNARE, HAT, OPEN HAT,", "THEN THE SAME AGAIN", 0); return 1;
    case TU_PLAY:
        if (!song.on) { tut_say("PRESS PLAY", "EVERY DRUMMER HAS A BEAT", 1u << H_PLAY); return 0; }
        tut_say("THIS BEAT IS IN ITS GENES", "PLAY YOUR OWN HITS OVER IT", 0); return 1;
    case TU_BEAT:
        if (tut_place(1)) return 0;
        if (T()->shape == tut.shape) { tut_say("TURN ALGORITHM", "LESS OR MORE OF THE BEAT", 0); return 0; }
        tut_say("TURN IT UNTIL YOU LIKE IT", "OFF: ONLY WHAT YOU PLAY", 0); return 1;
    case TU_PLACE:
        if (p) { tut_say("PRESS SCL", "THAT IS PLACE 2: EMPTY", 1u << (H_FX + 1)); return 0; }
        tut_say("FX SCL ENV LFO EDIT GLO:", "SIX PLACES, SIX TRACKS", 63u << H_FX); return 1;
    case TU_VISIT:
        if (judging() && pend[tm.sel]) { tut_say("SOMEBODY COMES", "WAIT FOR THE NEXT BAR", 0); return 0; }
        if (!judging()) { tut_say("PRESS HOME", "CALL A VISITOR", 1u << H_HOME); return 0; }
        put(put(tut.a, p->c.name), " IS HERE"); put(tut.b, "A GUEST: NOT YOURS YET"); tut.hint = 0; return 1;
    case TU_TRY:
        if (tut_place(0)) return 0;
        if (keys < 6u) { tut_say("PLAY SOME KEYS", "DO YOU LIKE THE SOUND?", 0); return 0; }
        tut_say("BODY AND SOUND COME FROM", "THE SAME GENES", 0); return 1;
    case TU_KEEP:
        if (own_n() > 1u) { put(put(tut.a, own[tm.sel].used ? own[tm.sel].c.name : "IT"), " IS YOURS"); put(tut.b, "YOUR TEAM HAS TWO NOW"); tut.hint = 0; return 1; }
        if (judging()) tut_say("SAVE: KEEP IT", "HOME: LET IT GO", 1u << H_HOME | 1u << H_SAVE);
        else if (own[tm.sel].used) tut_say("PRESS SCL", "GO TO AN EMPTY PLACE", 1u << (H_FX + 1));
        else if (here()) tut_say("TURN PRESETS", "HEAR THE GUEST", 0);
        else tut_say("PRESS HOME", "CALL THE NEXT VISITOR", 1u << H_HOME);
        return 0;
    case TU_CHORD:
        if (tut_place(0)) return 0;
        if (T()->shape == tut.shape || !T()->shape) { tut_say("TURN ALGORITHM, PLAY A KEY", "CHORDS FROM ONE KEY", 0); return 0; }
        put(put(tut.a, "ONE KEY PLAYS: "), SHAPE_NAME[T()->shape]); put(tut.b, "THE CHORDS FOLLOW THE SCALE"); tut.hint = 0; return 1;
    case TU_REC:
        if (tut_place(2)) return 0;
        if (!song.rec) {
            tut.keys = tm.keys;
            if (song.armed) tut_say("PLAY A KEY", "IT STARTS THE RECORDING", 0); else tut_say("PRESS REC", "RECORD WHAT YOU PLAY", 1u << H_REC);
            return 0;
        }
        if (keys < 5u) { tut_say("PLAY SOME NOTES", "THE CLICK KEEPS THE TIME", 0); return 0; }
        tut_say("THE LOOP PLAYS THEM BACK", "PLAY MORE: IT ADDS THEM", 0); return 1;
    case TU_RECOFF:
        if (song.rec) { tut_say("PRESS REC AGAIN", "STOP RECORDING", 1u << H_REC); return 0; }
        tut_say("DID IT GO WRONG?", "SAVE TAKES THE NOTES BACK", 1u << H_SAVE); return 1;
    case TU_ARP:
        if (tm.breed) { tut_say("THE TWO PARENTS", "SELECT, PRESETS: OTHERS", 0); return 1; }
        if (candidates() < 2u) tut_say("PRESS HOME", "BREEDING NEEDS TWO", 1u << H_HOME);
        else tut_say("PRESS ARP", "NOW BREED TWO CREATURES", 1u << H_ARP);
        return 0;
    case TU_CHILD:
        if (tm.breed) { tut_say("PRESS ARP AGAIN", "THEY MAKE A CHILD", 1u << H_ARP); return 0; }
        if (!judging() || !guest[tm.sel][tm.at[tm.sel]].pa) { tut_say("PRESS ARP", "OPEN THE BREED PAGE", 1u << H_ARP); return 0; }
        if (pend[tm.sel]) { tut_say("THE CHILD COMES", "WAIT FOR THE NEXT BAR", 0); return 0; }
        put(put(tut.a, p->c.name), " IS BORN"); put(tut.b, "SOME OF ITS GENES HIDE"); tut.hint = 0; return 1;
    case TU_KEEP2:
        if (judging()) { tut_say("PLAY IT, THEN CHOOSE", "SAVE: KEEP  HOME: LET GO", 1u << H_HOME | 1u << H_SAVE); return 0; }
        tut_say("THE PRESETS KNOB BRINGS", "BACK ALL THAT YOU KEPT", 0); return 1;
    case TU_SEQ:
        if (!tm.seq) { tut_say("PRESS SEQ", "SEE THE LOOP AS STEPS", 1u << H_SEQ); return 0; }
        tut_say("16 WHITE KEYS: 16 STEPS", "BLACK KEYS 1 TO 4: THE BAR", 0); return 1;
    case TU_STEP:
        if (tut_place(2)) return 0;
        if (tm.taps - tut.taps < 3u) { tut_say("PRESS THREE WHITE KEYS", "PUT NOTES ON THE STEPS", 0); return 0; }
        tut_say("PRESS THE SAME KEY AGAIN", "AND ITS NOTE GOES AWAY", 0); return 1;
    case TU_NOTE:
        if (tut_place(2)) return 0;
        if (tm.turns - tut.turns < 2u) { tut_say("TURN KNOB 1", is_kit() ? "CHOOSE ANOTHER DRUM" : "CHANGE THE NOTE", 0); return 0; }
        tut_say(is_kit() ? "KNOB 2: BARS IN THE LOOP" : "KNOB 2: HOW LONG IT IS", "KNOB 3: HOW LOUD IT IS", 0); return 1;
    case TU_SEQOFF:
        if (tm.seq) { tut_say("PRESS SEQ AGAIN", "BACK TO THE TEAM", 1u << H_SEQ); return 0; }
        tut_say("HERE, KNOBS 1 TO 4 ARE", "LEVEL, LOOP, SCALE, TEMPO", 0); return 1;
    case TU_MUTE:
        if (!T()->mute) { tut_say("PRESS THE LIT PLACE AGAIN", "MUTE THIS CREATURE", 1u << (H_FX + tm.sel)); return 0; }
        tut_say("PRESS IT AGAIN: IT IS BACK", "MUTES MAKE A SONG", 1u << (H_FX + tm.sel)); return 1;
    default:                                    /* TU_END: the app takes SAVE and HOME */
        if (tut.first) tut_say("THAT IS ALL. HAVE FUN!", "SAVE: KEEP THIS TEAM", 1u << H_SAVE);
        else tut_say("SAVE: KEEP THIS NEW TEAM", "HOME: YOUR OLD TEAM BACK", 1u << H_HOME | 1u << H_SAVE);
        return 0;
    }
}
static void tut_poll(void)
{
    if (!tut.on) return;
    if (tut.done) {
        if (fm1_ms - tut.at < TU_READ) return;
        tut_go(tut.i + 1u);
    }
    if (tm.sel != tut.sel) { tut.sel = tm.sel; tut.shape = T()->shape; }
    if (tut_step()) { tut.done = 1; tut.at = fm1_ms; tut_base(); }   /* (what you do while you read counts for the next step) */
}
static void tut_start(uint32_t first) { new_game(0); tut.on = 1; tut.first = first; tut_go(0); tut_base(); tm.pop_on = 0; }
static void tut_skip(void) { if (tut.i < TU_END) { tut_go(tut.i + 1u); tut_base(); } }
