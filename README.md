# UMBRAL

**A melodic techno groovebox for the M-VAVE FM-1, made to be played live.** Free and open source.

![UMBRAL's first screen](docs/card.png)

**[▶ Play it in your browser](https://afroda.dev/en/audio/umbral/play/)** ·
[Install it](https://thefirmwarehub.com/firmware/umbralmelodictechnogroov/) ·
[Read the manual](https://afroda.dev/en/audio/umbral/manual)

| [![UMBRAL: the demo](https://i.ytimg.com/vi/SR8ZpG0kKx4/maxresdefault.jpg)](https://youtu.be/SR8ZpG0kKx4) | [![UMBRAL: MIDI and stems into a DAW](https://i.ytimg.com/vi/MGS6iIiI6Kc/maxresdefault.jpg)](https://youtu.be/MGS6iIiI6Kc) |
| :---: | :---: |
| **[▶ Watch the demo](https://youtu.be/SR8ZpG0kKx4)**<br>Scenes, tension, chords, the drop and the four styles | **[▶ From UMBRAL to your DAW](https://youtu.be/MGS6iIiI6Kc)**<br>Its ideas as MIDI and multitrack audio, and Logic Pro set up |

Press PLAY and let the music unfold.

UMBRAL turns your FM-1 into a self-playing melodic techno instrument. Drums, bass, synth and pads come together in
evolving arrangements, always in key and in time. You don't need to be a keyboard player or know music theory. You just
need to feel the music.

Two knobs put the whole sound at your fingertips:

- **TENSION** opens the filters, pushes the energy and builds intensity.
- **SPACE** shapes the atmosphere, adds depth and takes the sound somewhere else.

Bring in new patterns, play chords and melodies, hold REC to build a break, and let go for the drop.

## The sound of UMBRAL

Four sonic worlds, each with its own sounds, its own patterns and its own character:

- **UMBRAL**: hypnotic sequences, analogue-style bass and expressive leads.
- **NOVA**: expansive supersaws, soaring melodies and big drops.
- **BERLIN**: deep percussion, atmospheric plucks and spacious chords.
- **DUSK**: dark textures, warm basslines and introspective atmospheres.

## Made to be played

- Four tracks that play themselves: drums, bass, synth and pads.
- Five scenes, from the intro to the peak.
- Breaks and builds with six kinds of drop, always on the bar.
- Chords under your left hand and a lead under your right, locked to the scale.
- Live recording of your chord progressions and melodies.
- Multitrack recording on your computer over USB, with nothing to install: the stereo mix, and drums, bass, synth and pads
  each on their own.
- Its notes in your DAW: every track sends MIDI over USB on its own channel, and UMBRAL follows the DAW's clock.
- New patterns every time you press SEQ.
- Eight idea slots in each style: store what is playing without a stop, and bring any of them back on the next bar.
- Eleven performance effects.
- A step sequencer and a drum machine, for when you want to go deeper.

Four sonic worlds. One instrument. All live.

**Find your threshold. Enter UMBRAL.**

## Manual

- English: https://afroda.dev/en/audio/umbral/manual
- Español: https://afroda.dev/es/audio/umbral/manual

## Install

**Back up first.** Every FM-1 firmware keeps its saves in the same flash memory, each in its own way. UMBRAL cannot read
what another firmware saved, and its own saves are written over part of that memory. The same goes the other way round.

The easiest way is from [The Firmware Hub](https://thefirmwarehub.com/firmware/umbralmelodictechnogroov/), in the
browser. You can also take `umbral-X.Y.fwsc` from the [releases](https://github.com/albertoroda/umbral-fm1/releases) and
use any FM-1 installer. The package carries felucca-bsp's update loader, so any other firmware, or M-VAVE's own,
installs over UMBRAL in the same way.

If the FM-1 does not start, hold OCT- while you switch it on: it waits for an update over USB.

UMBRAL answers over USB as `FM-1_54` and its version in six digits (3.48 is `FM-1_54034800`).

## Ideas

Eight slots in each style, on the first eight white keys:

- **Hold SAVE and tap an empty key**: what is playing is stored there. Hold a full one for almost a second to replace it.
- **Hold SEQ and tap a full key**: that idea comes in on the next bar, or at once if the music is stopped. OCT- undoes it.
- **Turn SELECT meanwhile** to see another style's.

An idea is the style, what its tracks play and how they sound, the key, the scale, the tempo and the swing. Levels, mutes,
scene and effects stay as they are. Ideas are written to the flash shortly after you stop: do not switch off while SAVE
blinks. Tapping SAVE, with the music stopped, still saves everything else.

## Audio over USB

Ten channels in at 44.1 kHz, 16 bits: 1-2 the mix, 3-4 the drums, 5-6 the bass, 7-8 the synth, 9-10 the pads. The tracks come
before the shared reverb and echo, the effects on everything, the break's filters and the MASTER wheel.

## MIDI over USB

UMBRAL sends what it plays: channel 1 the bass, 2 the sequence, 3 the lead (your own hand too), 4 the chords, 10 the drums
(General MIDI's notes: 36 kick, 38 snare, 39 clap, 42 and 46 hi-hats, 45 tom, 49 crash, 51 ride). A muted track sends
nothing.

It follows a MIDI clock with Start, Continue, Song Position and Stop, from 80 to 180 BPM, and the screen says SYNC before the
tempo meanwhile. It sends no clock, and does not play notes it receives.

## Sounds

No samples: everything is synthesised by the code in this repository. The hi-hats are the one thing kept as tables: `app/tools/bake_hats.c` renders them from UMBRAL's own hat model.

## Build

See [BUILDING.md](BUILDING.md). The sound is in `app/engine.c` and `dsp/`, the screens and the controls in `app/app.c`,
what SEQ writes in `app/tune*.h`.

## Licence and credits

UMBRAL is by Alberto Roda, under the [Mozilla Public License 2.0](LICENSE).

It is built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0) and
[felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita (Hügelton Instruments), both linked as
submodules; their licences and notices are in `base/`. The ladder filter in `dsp/mt_core.h` follows Stefano D'Angelo's
implementation (ISC licence, in that file).

UMBRAL is not made or endorsed by M-VAVE. It comes with no warranty: you install it at your own risk.
