# UMBRAL

A melodic techno groovebox for the M-VAVE FM-1, played live. Free and open source.

![UMBRAL's first screen](docs/card.png)

Drums, bass, synth and pads play themselves, in key and in time. You steer them:

- **Two knobs for the whole mix**, TENSION and SPACE.
- **A break under your thumb.** Hold REC and it climbs; let go and it counts its bars, then drops. Six kinds of drop.
- **Four styles**: UMBRAL, NOVA, BERLIN and DUSK, each with its own sounds and its own way of writing.
- **Chords on the left keys, a lead on the right ones** that never leaves the scale. Record both as you play them.
- **SEQ writes a new part** for the track that is open; EDIT opens it step by step, and the drums as a drum machine.
- Several sounds a track, envelopes, LFOs, four effect slots, a reverb send for each drum, eight mutes, scenes.

## Manual

- English: https://afroda.dev/en/audio/umbral/manual
- Español: https://afroda.dev/es/audio/umbral/manual

## Install

**Back up first.** Every FM-1 firmware keeps its saves in the same flash memory, each in its own way. UMBRAL cannot read
what another firmware saved, and its own saves are written over part of that memory. The same goes the other way round.

Take `umbral-X.Y.fwsc` from the [releases](https://github.com/albertoroda/umbral-fm1/releases) and install it with an
FM-1 installer. The package carries felucca-bsp's update loader, so any other firmware, or M-VAVE's own, installs over
UMBRAL in the same way.

If the FM-1 does not start, hold OCT- while you switch it on: it waits for an update over USB.

UMBRAL answers over USB as `FM-1_54` and its version in six digits (3.35 is `FM-1_54033500`).

## Sounds

Everything is synthesised by the code in this repository. There are no samples of anyone's instruments or records. The
hi-hats are the one thing kept as tables: `app/tools/bake_hats.c` renders them from UMBRAL's own hat model.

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
