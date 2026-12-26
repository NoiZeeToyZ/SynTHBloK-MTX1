# MTX-1

A free VCV Rack 2 module by **NoiZee ToyZ**, part of **[SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK)**.

> **To use it, install SynTHBloK.** This repo shows the module's code, pictures and history. The module itself ships
> in SynTHBloK 2.4.3, the one free plugin with all 31 NoiZee ToyZ modules, so it never shows up twice in your rack.
> In VCV Rack: **Library**, search **SynTHBloK**, **Add**. Or download it from the [SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases).

<img src="images/Jam.png" height="380" alt="MTX-1 in VCV Rack">

A step sequencer with eight trigger tracks and eight CV strips, made for the Maschine JAM. It also works with other grids, or only with the mouse. It makes no sound by itself: it plays your other modules.

## First patch

1. Patch the jacks to the right of the pads to your drums' trigger inputs. Row 1 is the top jack.
2. Press **RUN**, then click some pads.
3. Press **RAND** for a new groove. Ctrl+Z takes it back.
4. Patch **CLK O** to your other sequencers to keep them in time.

## Left side

| Control | What it does |
|---|---|
| **1** to **8** | Pick one of eight patterns |
| **RAND** | A new pattern in the current slot |
| Pads | Steps on and off. Ctrl-click one to accent that step. |
| **A** to **H** | Pick one of eight banks for the strips |
| Strips | CV you set by hand, sent to the jacks above them |
| **LOOP** arrows | Make the pattern shorter or longer, 1 to 8 steps |

## Right side

| Control | What it does |
|---|---|
| **TEMPO** | 40 to 240 BPM, when nothing is patched into CLK I |
| **SWING** | Delays every second step |
| **LENGTH** | 1 to 8 steps |
| **CHANCE** | How often a step plays. The first step of track 1 always does. |
| **ACCENT** | Level of the ACC jack on accented steps |
| **DIR** | Steps through the directions: forward, reverse, ping-pong and random |
| **JAM KNOB** | Follows the knob on the JAM, and goes out at the KNOB jack |
| **LINK** (screen) | Click TEMPO, SWING, LENGTH or CHANCE, and the JAM KNOB moves them too |
| **MIDI** | Controller on or off |

## The screen

It shows the tempo, the step, the direction, the strip bank and the clock it follows. Click the **IN** or **OUT** line to choose your controller's MIDI ports. Click or scroll on **DIR** to change the direction.

## Keys

| Key | What it does |
|---|---|
| **RUN**, **RESET** | Start and stop, and back to step 1 |
| **CLEAR** | Empties the current pattern |
| **±5V** | The strip jacks send -5 to +5 V, in place of 0 to 10 V |
| **LEARN** | Finds which page your JAM is on. Press it, then press the JAM's top-left pad. |

## Jacks

| Jack | What it does |
|---|---|
| Right of the pads | A trigger for each track |
| Under the pads | The eight strips as CV |
| **DIR** | CV picks the direction: 0 to 2.5 V forward, then reverse, ping-pong and random |
| **KNOB** | The JAM KNOB, 0 to 10 V |
| **ACC** | The ACCENT level, on accented steps |
| **RUN**, **RST** | Triggers press RUN and RESET |
| **CLK I** | 1/16 clock in |
| **CLK O** | 1/16 clock out |

## Maschine JAM

| On the JAM | What it does |
|---|---|
| Pads, strips, buttons 1 to 8 and A to H | The same as on the panel |
| PLAY, CLEAR, REC | RUN, CLEAR, LEARN |
| SONG | RAND |
| DUPLICATE | Copies the pattern to the next slot and goes there |
| TEMPO | RESET |
| GRID | ±5V |
| Arrow keys | Up and down: length. Left and right: strip bank. |
| Hold MUTE or SOLO, then a pad | Mutes or solos that track |

Right-click to pick another grid under **Controller**, or to change the colours of the JAM's lights.

## In this repo

Module: **MTX-1**. Code as in SynTHBloK 2.4.3:

- [`src/BoldFont.hpp`](src/BoldFont.hpp)
- [`src/FxEditScreen.hpp`](src/FxEditScreen.hpp)
- [`src/FxTypes.hpp`](src/FxTypes.hpp)
- [`src/GridController.hpp`](src/GridController.hpp)
- [`src/GridPort.hpp`](src/GridPort.hpp)
- [`src/GridProfiles.hpp`](src/GridProfiles.hpp)
- [`src/JackLed.hpp`](src/JackLed.hpp)
- [`src/JackRings.hpp`](src/JackRings.hpp)
- [`src/JamOwner.hpp`](src/JamOwner.hpp)
- [`src/KnobTicks.hpp`](src/KnobTicks.hpp)
- [`src/Matrix8_ui.hpp`](src/Matrix8_ui.hpp)
- [`src/MtxLook.hpp`](src/MtxLook.hpp)
- [`src/NztGrayKnob.hpp`](src/NztGrayKnob.hpp)
- [`src/NztKnobLook.hpp`](src/NztKnobLook.hpp)
- [`src/NztLook.hpp`](src/NztLook.hpp)
- [`src/NztSoftKey.hpp`](src/NztSoftKey.hpp)
- [`src/NztTitleFont.hpp`](src/NztTitleFont.hpp)
- [`src/OledUi.hpp`](src/OledUi.hpp)
- [`src/PolishTheme.hpp`](src/PolishTheme.hpp)
- [`src/SharedSlot.hpp`](src/SharedSlot.hpp)
- [`src/SongLink.hpp`](src/SongLink.hpp)
- [`src/SongPlay.hpp`](src/SongPlay.hpp)
- [`src/SynTHBloKJam.cpp`](src/SynTHBloKJam.cpp)
- [`src/TempoLink.hpp`](src/TempoLink.hpp)
- [`src/UserHold.hpp`](src/UserHold.hpp)
- [`src/plugin.hpp`](src/plugin.hpp)

To build it, build the whole plugin: [NoiZeeToyZ/SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK) (`make`, `make dist`, `make install`).

## History

- [This repo's history](https://github.com/NoiZeeToyZ/SynTHBloK-MTX1/commits): from when MTX-1 was its own plugin, then these updates from SynTHBloK
- [Every change to `src/SynTHBloKJam.cpp` in SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK/commits/master/src/SynTHBloKJam.cpp)
- [All SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases)

## Licence

GPL-3.0-or-later (see `LICENSE.txt`). The SynTHBloK and NoiZee ToyZ names and logos are not covered by the licence.

[NoiZee ToyZ on GitHub](https://github.com/NoiZeeToyZ) · [noizeetoyz.liquidnick.com](https://noizeetoyz.liquidnick.com)
