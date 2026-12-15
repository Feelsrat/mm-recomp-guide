# World team: scene scan, markers, map icons

Code: `src/world/` (`scan.c`, `markers.c`, `mapicons.c`, `world_internal.h`). All facts come from
`mm-decomp/` or are read from the running game. Nothing is written to game state.

## Scene scan (`scan.c`)

Two sources, merged every frame:

1. **Live actors**: `play->actorCtx.actorLists[0..ACTORCAT_MAX)`, only initialized actors
   (`update != NULL`, `init == NULL`). These cover the rooms that are loaded now
   (`roomCtx.curRoom` / `roomCtx.prevRoom`).
2. **Room files**: after a scene, scene-layer or half-day change, every room of `play->roomList`
   is read **one room per frame** with the game's own `DmaMgr_RequestSync` into a `recomp_alloc`
   buffer. The buffer is freed when the scan ends. The whole file is read, because compressed files
   can only be read whole (`DmaMgr_ProcessRequest`, `z_std_dma.c`). The room header is walked like
   `Scene_ExecuteCommands`, including the alternate header for `gSaveContext.sceneLayer`
   (`Scene_CommandAltHeaderList`). Each `ActorEntry` is filtered by its half-day bits like
   `Actor_SpawnSetupActors`, and its id is `id & 0x1FFF` as in `Actor_SpawnEntry`. Every segmented
   pointer is bounds-checked against the file size. At most 320 entries are kept.

Entries from rooms that are loaded now are ignored, and the live actors are used for those rooms
instead. Live actors have exact positions and only exist if they were not already collected.

### Collectibles (decomp param macros, restated in `world_internal.h`)

| Actor | Tracked when | Collected flag |
|---|---|---|
| `En_Elforg` (stray fairy) | type not fountain / returning / chest | collectible flag (type 7), `WEEKEVENTREG_08_80` (Clock Town, type 3), else switch flag; flag = `(params & 0xFE00) >> 9` |
| `En_Sw` (gold skulltula) | `params & 3 != 0` | treasure flag `ENSW_GETS_3FC` (none if 0x3F) |
| `En_Si` (token) | always | treasure flag `(params & 0xFC) >> 2` |
| `En_Box` (chest) | always; kind from `GetItemId` (heart piece / container, stray fairy, mask, otherwise chest) | treasure flag `params & 0x1F` |
| `En_Item00` | Piece of Heart / Heart Container | collectible flag `(params & 0x7F00) >> 8` (live actors: `EnItem00.collectibleFlag`) |

Data-table entries (`gGuideLocations` with `sceneId == play->sceneId` and `actorId >= 0`) are
matched by `actorId` and `(params & mask) == (value & mask)`. If an object matches an entry, that
entry's kind, `guide_location_collected` and `req` are used for it. Entries held by other actors
(NPCs) are added as their own markers.

`guide_world_find_actor_pos` checks, in order:
1. a live actor that matches id and params;
2. a room-file entry that matches. If its room is loaded, the live actor with the same `home.pos`
   is used (this covers actors that change their params in Init); otherwise the spawn position.

## Markers (`markers.c`)

* `guide_world_update` (per frame, from `Play_UpdateMain`) resolves the target (a location, or a
  quest's current step), builds up to 96 markers sorted by distance (the target always comes
  first), and works out the status text. `guide_compute_caps` runs every 30 frames.
* Drawing: entry and return hooks on **`Attention_Draw`**. The game draws its own lock-on arrow
  (`gLockOnArrowDL`, gameplay_keep `0x0401F0F0`) to `POLY_XLU_DISP` there, so the matrices and
  segments are known to be valid. Each marker is drawn with the same DL and transform
  (`Matrix_Translate`, `RotateYS(frames*0xBB8)`, scale 0.035/0.06/0.05 times a factor that grows with
  distance), bobbing up and down, with these colors: target green, fairy pink, skulltula gold,
  chest brown, heart red, mask violet, other light blue. Up to 24 nearby markers are drawn within
  2000 units, and the target marker is always drawn.
* Hidden while paused, in a cutscene (`Play_InCsMode`), during a textbox (`Message_GetState`),
  during a transition, on game over, and during the Soaring or Song of Time cutscene.
* Off-screen hint: if the target is in this scene but off screen (or behind the camera), a green
  triangle appears at the screen edge (`OVERLAY_DISP`, the interface's centered ortho view, with
  vertices from `GRAPH_ALLOC`), and a one-line `GfxPrint` text "Name 35m" appears at the top. If the
  target is in another scene, the text is "> Scene name". Distances are approximate: 1 m ≈ 33 units.
* `guide_world_target_status(play)` (added to `guide.h`) returns the same status for the UI.

## Map icons (`mapicons.c`)

* **Minimap**: an entry hook on `MapDisp_Minimap_DrawDoorActors` (it only runs when the minimap
  room is drawn) and a return hook on `MapDisp_DrawMinimap`. Icons use the transform from
  `MapDisp_Minimap_DrawActorIcon` (`sMapDisp` from datasyms, `MapDisp_GetMapOffset/TexDim/Scale`,
  `MapDisp_IsDataRotated`). They are clipped to the minimap texture and filtered to the same floor:
  the storey from `MapDisp_GetStoreyY`, or a height window of ±400 units. Each icon is a small
  colored square with a dark outline, drawn with `minimapAlpha`.
* **Pause dungeon map**: an entry hook on `MapDisp_DrawBossIcon` captures the view rectangle and
  `scaleFrac`, and a return hook on `MapDisp_DrawDungeonMap` draws icons with the `MapDisp_DrawChests`
  transform, filtered with `MapDisp_IsOnStorey`. The RDP state is saved and restored with the RT64
  `gEXPush*/gEXPop*` commands. Boss scenes are skipped because their map is the dungeon's map.
* **Pause world map**: not done. The overworld page draws region textures and has no world-to-screen
  mapping per scene.

## Needs on-device testing

* `DmaMgr_RequestSync` into `recomp_alloc` memory (mod heap memory as the DMA target).
* The visual result of the `SETUPDL_7` lock-on arrow at larger scales, and the minimap and pause
  icon positions in scenes that are flipped or rotated (`SCENE_35TAKI`).
* The cost of the one-room-per-frame scan on large scenes (all of it happens on the game thread).
