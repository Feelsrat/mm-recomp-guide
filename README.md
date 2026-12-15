# Termina Guide

An in-game guide and progress tracker mod for **Zelda 64: Recompiled** (Majora's Mask), built for the
[Android port](https://github.com/linkzenic/Zelda64Recomp-Android) but compatible with PC too.

The aim: never need a wiki. Progress tracking, quest steps, locations of masks, heart pieces and stray fairies,
a "only show what I can reach right now" filter, and in-world markers.

## Status

**Version 0.1 (skeleton).** Press the open combo in game (default: **hold L, press D-Pad Up**) to open a panel that shows:

- Day and time
- Boss remains (and which are missing)
- Masks collected, plus a list of the ones still missing
- Songs learned
- Heart pieces toward the next heart container
- Stray fairies per temple

Everything is read straight from your live save, so it is always accurate for your file.

## How to use

**Open the guide**

- **During gameplay:** press the open combo (default **hold L, press D-Pad Up**; change it in the mod's options).
  On touch controls pick **L + R** in the options: the touch D-pad is not the N64 D-pad.
  The game freezes while the guide is open (time stops too).
- **From the pause menu:** pause with Start, then press **L** (an "L  Guide" prompt shows at the top left).
  The game stays paused. This can be turned off in the options.
- **Close** with the **Close** button (top right of the panel). You return exactly where you were.

The panel works with touch (tap buttons, drag the scrollbar) and with a controller (D-pad or stick to move,
A to press, the same as the game's own menus).

**Tabs**

- **Progress:** day and time (and how long until the moon falls), boss remains, masks, hearts and pieces,
  songs, stray fairies per temple, Gold Skulltulas, and lists of what is still missing.
- **Quests:** every quest with its current step highlighted: what to do, where, and what you still need.
  **All steps** shows the full list with finished steps marked. **Track** makes it your current objective.
- **Locations:** every collectible the guide knows, grouped by area (or by type). Filters:
  **Show: All / Missing / Reachable now** ("reachable now" = not collected yet and you have everything it needs),
  and **Type** (masks, heart pieces, fairies, ...). Each row shows GOT / GO (you can get it now) / LOCKED;
  **Info** shows the hint and what is missing, **Track** makes it your current objective.
  Long lists are split into pages (Previous / Next at the bottom).
- **Settings:** on-screen objective, the pause-menu L button, 3D markers, nearby markers, reachable-only
  markers, map icons, and which location types get markers.

**Tracking.** Whatever you track appears in the bar at the top of the panel and, during gameplay, as a short
line at the top centre of the screen (hidden in cutscenes, textboxes and menus). Markers in the world follow it.
Press **Stop** in the panel to stop tracking.

**Settings are saved through the Mods menu.** The game's mod config is read-only for mods, so the toggles in
the guide's Settings tab last until you close the game. To keep a choice, set it in the Mods menu
(Termina Guide options); the guide picks up changes there right away. Marker types can only be changed in
the guide and reset to "all on" at start-up.

## Installing on Android

1. Download `mm_guide.nrm` from the [latest release](../../releases) (or from the newest "Build mod" run under the **Actions** tab, in the `mm_guide` artifact zip).
2. Open Zelda 64: Recompiled on your phone and go to the **Mods** menu.
3. Choose the install option and pick `mm_guide.nrm` with the Android file picker. (The port keeps mods in its `Zelda64/mods/` folder, so copying the file there also works.)
4. Make sure **Termina Guide** is switched on in the mod list, then start or continue your game.
5. Optional: in the mod's options you can change the open combo to **L + R** or **D-Pad Down**, which can be easier with touch controls.

The mod is pure game code (a `.nrm` with no native library), which is the kind of mod the Android port can load.

## Building it yourself

You only need this if you want to change the code. GitHub builds it automatically on every push.

Requirements: `clang` (18.x, LLVM 19.1.0 is known broken for MIPS), `ld.lld`, `make`, `zip`, and `RecompModTool` from
[N64Recomp](https://github.com/N64Recomp/N64Recomp).

```sh
git clone --recursive <this repo>
make
RecompModTool mod.toml build    # produces build/mm_guide.nrm
```

## Where the game data comes from

- **Save flags, items, masks, fairies:** the [zeldaret/mm decompilation](https://github.com/zeldaret/mm) (included as the
  `mm-decomp` submodule). Its headers name every save field the game uses, so the mod reads the same bytes the game does.
- **Function and data symbols:** [Zelda64RecompSyms](https://github.com/Zelda64Recomp/Zelda64RecompSyms), the symbol set the recomp itself uses.
- **Reachability logic (planned):** the logic files of the Majora's Mask randomizer, cross-checked against the decomp.
- **Positions for markers (planned):** read at runtime from the actors the game spawns in each room, so markers sit
  exactly where the game puts the object.

## Credits

Based on the official [MMRecompModTemplate](https://github.com/Zelda64Recomp/MMRecompModTemplate) (CC0).
