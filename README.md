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
