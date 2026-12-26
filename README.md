# Mahi Mahi

**A groovebox for the M-VAVE FM-1 whose sounds are creatures: you meet them, play them, keep them and breed them.**

<p align="center">
  <img src="docs/screens/team.png" width="240" alt="Six sound creatures, one for each track">
  <img src="docs/screens/steps.png" width="240" alt="The step sequencer with a drum creature's own beat">
  <img src="docs/screens/breed.png" width="240" alt="The breeding screen: two parents and a heart">
</p>

One genome makes a creature's FM voice, its body and its name, so a sound looks like what it is: noisy ones grow
fur, metallic ones grow legs, vibrato makes a snake. A team of six plays the six tracks of a small groovebox. Call a
visitor, hear it in your loop, and keep it or let it go. Two creatures make a child, and hidden genes let an old look or
sound come back generations later. Drum creatures are born with a beat of their own.

A tutorial of 20 small steps starts by itself when no team is saved.

**Status:** it runs on the FM-1. Not there yet: MIDI clock sync and MIDI out. It does not build for the SMK-37 (the
controls are laid out for the FM-1's buttons).

## Install it

Installing firmware is at your own risk, and it replaces what is on your FM-1. Get `mahi-mahi-X.Y.fwsc` from the
[releases](https://github.com/zdcthomas/mahi-mahi-fm1/releases), or build it. Then, in a copy of this repo on Linux or macOS:

```sh
pip3 install mido python-rtmidi
python3 tools/fm1_install.py mahi-mahi-X.Y.fwsc      # over USB; asks before it writes, then restarts into it
```

Keep the cable in until it says done. If an install is cut off, run the same command again: the FM-1 waits in its
update mode. If a firmware does not start, hold **OCT-** while you switch on for the USB rescue, and install again. To
go back to M-VAVE's own firmware, use the [FM-1 Firmware Hub](https://thefirmwarehub.com).

## The controls

| | The team | Steps (SEQ) | Breed (ARP) |
| --- | --- | --- | --- |
| Keys | play the selected creature | white: the 16 steps; black: the bar and the drum | |
| FX SCL ENV LFO EDIT GLO | places 1 to 6; again: mute | | parent 2 |
| HOME | call a visitor / let it go | one track or all six; while a guest plays: let it go | cancel |
| SAVE | undo; while a guest plays: keep it | | |
| ARP | breed | | make the child |
| PLAY, REC | play, record | REC: write the notes you play | |
| OCT- / OCT+ | the octave | the octave of the marked step | |
| SELECT | the place | the step | parent 1 |
| PRESETS | swap a creature in, compare the guests | | parent 2 |
| ALGORITHM | what a key plays: a note up to a seventh chord; a drum creature: how much of its own beat | | |
| KNOB 1..4 | level, loop bars, scale, tempo | note or drum, length (a drum creature: loop bars), loudness, tempo | |

**OCT- and OCT+ together** open the menu: a new team, six at once, the last team, the tutorial. **MASTER** is the volume.
MIDI in plays the selected creature.

The team saves itself when the loop is stopped and you do nothing for 3 seconds. The last team is kept too.

## Build it

On Linux (x86-64) with Python 3, Pillow and curl; the host mode and the tests also need a C compiler (`cc`), and the tests need node:

```sh
tools/ci_setup.sh                # JieLi's toolchain and three SDK files, pinned by SHA-256
./build.sh                       # -> build/mahi-mahi.fwsc; fails on what would brick an FM-1
tests/run_host.sh                # the same firmware on your computer: a WAV and the screens as PNG
sh tests/run_tests.sh            # all host tests, after a build
```

CI does the same for every push. A tag `vX.Y`, with a `## X.Y` section in [CHANGELOG.md](CHANGELOG.md), publishes a
release with a build attestation.

## The code

```
firmware/src/dinghy.c      <- the panel, and what holds it together, on Dinghy's platform
firmware/src/rt_model.h    <- genome -> voice, traits, type, name, colours, beat; mutation and inheritance
firmware/src/rt_sprite.h   <- traits -> the picture
firmware/src/rt_song.h     <- the FM voices and the six loops, in the audio interrupt
firmware/src/rt_team.h     <- the team, guests, breeding, what each control does, saving
firmware/src/rt_tut.h      <- the tutorial
firmware/src/rt_ui.h       <- the screens and the lights
prototype/                 <- the page that it was designed on: open it in a browser
tests/mahi/                <- the C code against the prototype, bit for bit; random hands on the panel
```

- The model, the pictures and the sound equal the prototype's, sample for sample (`tests/mahi/run.sh`).
  `tools/gen_mahi.js` writes `rt_tables.h` from it.
- Measured in [fm1-emu](https://github.com/joakimeriksson/fm1-emu) with `FM1_STRICT=1`: the longest audio interrupt with
  24 voices allowed is 1.10 ms of its 5.8 ms.
- Package identity `FM-1_95N`, store magic `RING`, backup tag `RT`: the last two are from its working name, Ringtone.

## Credits and licence

GPL-3.0-only. Mahi Mahi is a fork of [Dinghy](https://github.com/zvenson/dinghy) by zvenson, and nearly everything under
the instrument is Dinghy's: the start-up, updates, USB rescue, MIDI, USB audio, storage and the host mode. Dinghy in
turn stands on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments) and
[SLOOP](https://github.com/isod89/sloop-fm1) by isod89. Who made what, and the third-party parts:
[LICENSING.md](LICENSING.md). Dinghy's own README is in [docs/DINGHY.md](docs/DINGHY.md); its docs on
[the calls](docs/API.md) and [the chip's rules](docs/RULES.md) hold here too.

Not made or endorsed by M-VAVE or by the projects above.
