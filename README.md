# Hero's Journal

An in-game guide and progress tracker mod for **Zelda 64: Recompiled** (Majora's Mask), built for the
[Android port](https://github.com/linkzenic/Zelda64Recomp-Android) but compatible with PC too.

The aim: never need a wiki. Progress tracking, quest steps, locations of masks, heart pieces and stray fairies,
a "only show what I can reach right now" filter, and in-world markers.

## Status

**Version 0.2 (untested on a device).** Everything below builds cleanly, but has not been run in the game yet.

- **What next:** live suggestions for the best next step from your save (story first, then what unlocks the most, then what is left nearby). Nothing you already have is suggested, and temples are only suggested again when re-clearing opens something new. Auto-follow tracks the top suggestion for you.
- **Guide panel** with What next, Progress, Quests, This area, Locations (filter: all / missing / reachable now) and Settings tabs.
- **This area:** every stray fairy, Gold Skulltula, chest and freestanding heart piece in the place you are now, read from the game's room data, with GOT / MISSING, distance, height and a Track button.
- **Quest tracker:** main quest through all four temples and the Moon, plus Anju & Kafei, Romani Ranch, Kamaro,
  Gorman Troupe, Postman and Bomb Shop side quests. Pick one with **Track** and it shows on screen.
- **136 tracked locations:** all 24 masks, 52 Pieces of Heart, 4 Heart Containers, songs, major items, upgrades,
  bottles, stray fairies and both Spider Houses, each with a hint on how to get it.
- **On-screen markers (WoW style)** for your tracked objective (with distance) and nearby uncollected fairies (including ones hidden in pots, crates, barrels, beehives, grass and bubbles), skulltulas, chests and heart pieces. They show through walls,
  plus an arrow at the screen edge when the target is off screen.
- **Route to other areas:** when your objective is somewhere else, the marker sits on the door or loading zone that takes you one step closer (shortest route through the game's own exit data, read from the ROM at runtime). Grottos route to the area the grotto is in.
- **Time advice:** for time-gated steps (Room Key, Sakon, Kafei, aliens, Night 3 events, ...) the guide says whether now is the right time, when to play the Song of Double Time, when to slow the clock with the Inverted Song of Time, or that it is too late this cycle. Times come from the decomp's NPC schedules.
- **Map icons** on the minimap and the pause dungeon map.

All of it is read from your live save and from the game's own scene data while you play. See
[docs/DATA_SOURCES.md](docs/DATA_SOURCES.md) and [docs/WORLD.md](docs/WORLD.md).

## Installing on Android

1. Download `heros_journal.nrm` from the [latest release](../../releases) (or from the newest "Build mod" run under the **Actions** tab, in the `heros_journal` artifact zip).
2. Open Zelda 64: Recompiled on your phone and go to the **Mods** menu.
3. Choose the install option and pick `heros_journal.nrm` with the Android file picker. (The port keeps mods in its `Zelda64/mods/` folder, so copying the file there also works.)
4. Make sure **Hero's Journal** is switched on in the mod list, then start or continue your game.
5. Optional: in the mod's options you can change the open combo to **L + R** or **D-Pad Down**, which can be easier with touch controls.

The mod is pure game code (a `.nrm` with no native library), which is the kind of mod the Android port can load.

## Building it yourself

You only need this if you want to change the code. GitHub builds it automatically on every push.

Requirements: `clang` (18.x, LLVM 19.1.0 is known broken for MIPS), `ld.lld`, `make`, `zip`, and `RecompModTool` from
[N64Recomp](https://github.com/N64Recomp/N64Recomp).

```sh
git clone --recursive <this repo>
make
RecompModTool mod.toml build    # produces build/heros_journal.nrm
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
