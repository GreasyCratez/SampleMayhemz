# Sample Mayhemz

![Sample Mayhemz](docs/screenshots/sample-mayhemz.png)

A touch pad for your own samples, for Akai MPC standalones, by GreasyCratez. Sister of Mayhemz. Put a sound in each of four
corners and slide a finger: they cross-fade, morph, vocode, scatter into grains and trade slices in time with the song.

**Status: 0.2.0, built and tested offline; tested on an MPC Key 61 (MPC OS 3.11).**

## Play it

1. Put it on a plugin track.
2. Press pad 1 (bank A) for the demo beat, or just put a finger on the pad.
3. Slide the finger: **X and Y blend the four corner sounds** (A top left, B top right, C bottom left, D bottom right).

| Where | What it does |
|---|---|
| Pads 1-8 | Slots 1-8. One Shot, Loop (hit it again to stop) or Gate. A pad on a corner starts all four corners and moves the blend point there |
| Pads 9-16 | Eight cue points of the last slot (equal eighths, or detected hits) |
| Keys mode (CORNERS: Play) | Keys play the blend chromatically, up to six voices; key 60 is the pitch as it is |
| Layers (CORNERS: Layer A-D) | A second slot on a corner, played together with the first: all eight slots can sound at once |
| Blend | Fade, Morph, Vocode, Grains, Slices, Bands |
| Pad Plays | BLEND: the finger moves the blend. MANGLE: it plays the two effects. BOTH |
| AGE | From new to ruined: less highs, wow, noise, crackle, dropouts, fewer bits |
| TAIL, HOLD | An echo after you lift; keep the sound on |
| MOTION | REC records your finger for the Length, then loops it in time, forwards, backwards or both |
| 1-8, WRITE | Eight memories of the sound |

Pages: **PAD**, **SAMPLES** (one sub page per slot: pick a WAV, LOAD, start, end, tune, level, sync, beats, choke),
**CORNERS**, **MANGLE**, **MOTION**, **MIX**. 

## Your own samples

WAV, mono or stereo, 16/24/32 bit or float (8 bit also reads), up to 30 s (longer files are cut). Put them in a folder
called `Sample Mayhemz Samples` on a drive, or browse anywhere. AIFF, MP3 and FLAC are not read. Paths are saved with the
project; if a drive letter changes the file is looked for again, and the slot says "Missing: ..." if it is gone. Tempo comes
from the file name ("... 90bpm.wav"), else from the length (Beats lets you set it). **Keep: My Files** (default) keeps your own
slots when you change preset.

**Or without a touch screen:** put the files in `Content/Banks` inside the plugin folder. On the SAMPLES Q-Links set **Bank Slot** (1 to 8), then turn **Bank** to a file: it loads into that slot at once. Added files? Turn the knob back to None and it looks again. Updating the plugin replaces that folder, so keep a copy of your files.

## Layers

On **CORNERS**, each corner has a slot and a **Layer**: Off, or a second slot that plays along with it, in time, in every
Blend mode. Balance the two with their Levels (MIX). Pads 5-8 still play their slots alone. When you change preset, a layer
of your own file stays (Keep: My Files); layers of preset sounds go.

## Effects (two at once, each with Depth, Axes, Flip, When)

Scratch, Shuttle, Tape Stop, Rewind, Stutter, Slice Repeat, Skip, Freeze, Grain Shift, Stretch, Half Speed, Reverse,
Vinyl Age, Cassette Age, Crush, DJ Filter, Vowel, Ring, Gate, Echo Out, Chop. The record-type effects work on what has just
played; if your finger starts the sound they wait one beat first.

## Honest limits

- Vocode is quieter (about 8 dB) half way between two corners.
- Morph and Vocode look ahead 35 ms to stay in time, so a pad hit sounds 35 ms late in those two modes.
- Time stretch is grain based: a beat can sit up to about 6 ms off within a pass (no drift over five minutes).
- Four extra voices for non-corner pads and cues (the older one fades when a fifth starts), six keys in Keys mode.
- CPU: worst factory program about 2.8 % of one core of a desktop PC, measured offline. The MPC is slower; not measured there.
- Factory sounds are made by `tools/make_content.py`; no recordings of others.

## Install

Copy `GreasyCratez - VST - Sample Mayhemz` into a `VST2 Plugins` folder on a drive of the MPC. MPC OS 3.10.1 or later, and
External plugins enabled (Preferences, Enhancements (Beta), Enable Enhancements and External Plugin Support). It is an
instrument, so it does not run on the MPC Sample.

## Build

`python tools/build_all.py` (art is baked in `tools/chassis/`; `tools/panel_paint.py` + `tools/render_all.py` rebuild it).

## Changes

- **0.2.2**: a `Banks` folder inside the plugin folder, with Bank and Bank Slot knobs on the SAMPLES Q-Links, so your files load without a touch screen. Tested on the MPC Key 61 (MPC OS 3.11.0.12).
- **0.2.1**: factory preset volumes evened out, so this plugin matches the other GreasyCratez instruments. Saved projects keep their volume.
- **0.2.0**: layers. Every corner can play two slots at once (CORNERS, Layer A-D). Changing a sound while Blend is Grains no
  longer clicks. Saved projects sound the same.
- **0.1.1**: every preset now brings its own sounds, and pads 1-4 always play the four corners of the preset. In 0.1.0 most
  presets played the same four sounds. Your own files stay in their slots, and saved projects keep their sounds.
- **0.1.0** (2026-12-29): first public release.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT licence, © 2026 GreasyCratez. Factory sounds are our own, made by code. Fonts under the SIL Open Font License.
