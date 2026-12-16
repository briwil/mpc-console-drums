# mpc-console-drums

Console's drum machines as instrument plugins for standalone Akai MPCs (MPC OS 3.10.1 or later), built with
Akai's official [MPC Plugin SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) (pinned as the `sdk`
submodule). Each plugin is a sound engine on 16 pads; the MPC does the sequencing, mixing and recording.

| Plugin | Folder | Engine | Licence |
|---|---|---|---|
| DUO | `plugins/Duo` | Console's own DUO (two-oscillator percussion synth, after Fors' Dyad) | GPL-3.0-or-later |
| CYC | `plugins/Cyc` | The Cyc drum engines from [BRIBELUGE](https://github.com/thisisbribery/deluge-bribes-v1), the Deluge firmware mod | GPL-3.0-or-later (`plugins/Cyc/Content/LICENSE-BRIBELUGE`) |

The engine code is copied from [console-mpc](https://github.com/briwil/console-mpc); this repo doesn't depend on it.

## DUO

- Pads 1-16 play MIDI notes 36-51 (other notes wrap onto the same 16).
- Each pad has DUO's 12 settings, 0-127 as in Console: TUNE, FM, RATIO, NOISE, BEND, CUTOFF, DECAY, DRIVE, RES,
  BENDTM (bend time), COLOR, LEVEL. That's 192 parameters, ids `p01_tune` ... `p16_level`.
- The screen has one tab per pad, with Q-Links 1-12 on that pad's settings.
- The pads are mixed in mono to both outputs, at the same level as in Console. Note-offs are ignored; the hat
  (pad 5) chokes the open hat (pad 6).
- Console's kit is the default sound and the one program, "DUO Kit".

## CYC

- Eight engines from BRIBELUGE (unchanged, in `plugins/Cyc/src/dsp/drum_synth/`): Cyc Kik, Snr, Metal, Perc, Tone,
  Chord, Vtg Snr and the clap, two pads each, tuned apart, as in Console.
- Pads 1-16 play MIDI notes 36-51 (other notes wrap onto the same 16).
- Each pad has CYC's 9 settings: the engine's four macro knobs (COLOR, SHAPE, SWEEP, CONTOUR on most; the chord,
  vintage snare and clap name theirs differently), DECAY, DRIVE, TUNE (64 = the pad's note, a step is 0.375 of a
  semitone), PUNCH (on/off) and LEVEL, 0-127 as in Console. That's 144 parameters, ids `p01_macro1` ... `p16_level`.
- The screen has one tab per pad, with Q-Links 1-9 on that pad's settings.
- The pads are mixed in mono to both outputs, at the same level as in Console. Note-offs are ignored; the closed hat
  (pad 4) chokes the open hat (pad 5).
- Console's kit is the default sound and the one program, "CYC Kit".
- The GPL licence travels inside the plugin folder (`Content/LICENSE-BRIBELUGE`). If you give the plugin to anyone,
  give them this source too.

## Build

Needs Python 3.9+ and git. The SDK downloads its own compiler (Zig) on the first build.

```
git clone --recursive https://github.com/briwil/mpc-console-drums
cd mpc-console-drums
python3 sdk/tools/build.py plugins/Duo
python3 sdk/tools/build.py plugins/Cyc
```

The plugin folders are written to `plugins/<Name>/build/Console - VST - <NAME>/`.

## Install on the MPC

1. On the MPC: Preferences > Enhancements: turn on Enable Enhancements and External Plugin Support.
2. Copy the folder (`Console - VST - DUO`, `Console - VST - CYC`) into a folder called `VST2 Plugins` at the root of a USB stick or SD card.
3. Put the drive in the MPC, make a new Plugin track and pick DUO or CYC (manufacturer Console).
