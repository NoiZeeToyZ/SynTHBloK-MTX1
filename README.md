# MTX-1

A free VCV Rack 2 module by **NoiZee ToyZ**, part of **[SynTHBloK](https://github.com/NoiZeeToyZ/SynTHBloK)**.

> **To use it, install SynTHBloK.** This repo shows the module's code, pictures and history. The module itself ships
> in SynTHBloK 2.4.1, the one free plugin with all 31 NoiZee ToyZ modules, so it never shows up twice in your rack.
> In VCV Rack: **Library**, search **SynTHBloK**, **Add**. Or download it from the [SynTHBloK releases](https://github.com/NoiZeeToyZ/SynTHBloK/releases).

<img src="images/Jam.png" height="380" alt="MTX-1 in VCV Rack">

Maschine JAM controller: 8x8 pad trigger sequencer with 8 patterns, plus the 8 touch strips as CV outputs with 8 banks; JAM lights follow the module

## In this repo

Module: **MTX-1**. Code as in SynTHBloK 2.4.1:

- [`src/BoldFont.hpp`](src/BoldFont.hpp)
- [`src/GridController.hpp`](src/GridController.hpp)
- [`src/GridPort.hpp`](src/GridPort.hpp)
- [`src/GridProfiles.hpp`](src/GridProfiles.hpp)
- [`src/JackRings.hpp`](src/JackRings.hpp)
- [`src/JamOwner.hpp`](src/JamOwner.hpp)
- [`src/NztGrayKnob.hpp`](src/NztGrayKnob.hpp)
- [`src/NztTitleFont.hpp`](src/NztTitleFont.hpp)
- [`src/OledUi.hpp`](src/OledUi.hpp)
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
