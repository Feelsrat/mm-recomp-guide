# Hero's Journal data sources

Everything the guide says about the game comes from one of these places. Nothing is filled in from memory.

| Source | What it gives | Licence | How it is used |
| --- | --- | --- | --- |
| [zeldaret/mm](https://github.com/zeldaret/mm) decompilation (`mm-decomp/`, commit `385c45ad`) | flags, scene/actor/item ids, save layout, reset rules | CC0 | headers compiled in; facts cited by file:line below |
| [OoTMM](https://github.com/OoTMM/OoTMM) `data/checks/mm/*.xml`, `data/defs/scenes.yml` (commit `d1f831d1`) | collectible/chest flag numbers of freestanding Pieces of Heart and chests | MIT | numbers copied into `tools/data/dataset.py`, each one cross-checked against the decomp (see "Freestanding pieces") |
| [MM Randomizer](https://github.com/ZoeyZolotova/mm-rando) `MMR.Randomizer/Resources/REQ_CASUAL.txt`, logic version 31 (commit `60be102c`) | what you need to reach each check | GPL-3.0 | read as data by `tools/data/mmr_logic.py`; only the flattened result (`tools/data/mmr_reqs.json`, lists of guide caps) is kept |
| hints (`hint` text) | written for this project | CC0 (repo licence) | plain-language descriptions, kept short and general where a detail could not be checked |

Licence note on MMR: we ship no MMR code or files. `mmr_reqs.json` is a reduced statement of facts ("the Hookshot needs the
Zora Mask and the bow") derived from MMR's logic file. If the project wants to avoid any GPL question, swap the
input of `mmr_logic.py` for OoTMM's MIT world graph (`data/world/mm/*.yml`); the rest of the pipeline stays the same.
External repositories were cloned to `/home/claude/ext-data/` and only read as data (`python3 -I`), never executed.

## Pipeline

```
python3 -I tools/data/mmr_logic.py <mm-rando>/MMR.Randomizer/Resources/REQ_CASUAL.txt tools/data/mmr_reqs.json
python3 -I tools/data/generate.py      # -> src/data/locations_gen.c, quests_gen.c, tables_gen.c
python3 -I tools/data/validate.py      # counts, names exist in the decomp, persistence vs reset rules
```

`validate.py` fails if any `SCENE_*`, `ACTOR_*`, `WEEKEVENTREG_*`, `SLOT_*`, `QUEST_*`, `ITEM_*`, `GI_*` name used by the
data or the runtime is not defined in `mm-decomp/include`, if a `persistsCycle` value disagrees with
`sPersistentCycleWeekEventRegs` / the scene table's persistent flags, or if the counts drift.

## Runtime facts (src/data/guide_data.c)

| Fact | Decomp source |
| --- | --- |
| `PACK_WEEKEVENTREG_FLAG(index, mask)`, `CHECK_WEEKEVENTREG` | include/z64save.h:592, :1536 |
| `CHECK_QUEST_ITEM` | include/z64save.h:491 |
| Current scene's flags are in `play->actorCtx.sceneFlags` (`Flags_GetSwitch/Treasure/Collectible`) | src/code/z_actor.c:778, :806, :876 |
| Other scenes' flags live in `gSaveContext.cycleSceneFlags[Play_GetOriginalSceneId(id)]` (saved on exit, restored on entry); `permanentSceneFlags` is only written when saving | src/code/z_play.c:1871 (`Play_SaveCycleSceneFlags`), src/code/z_actor.c:2473, src/code/z_parameter.c:943 |
| Scene variants that share flags (`Play_GetOriginalSceneId`: inverted temple, clear swamp, spring village/islands, inverted Stone Tower) | src/code/z_play.c:1833 |
| Skulltula counters: Swamp in the high 16 bits, Ocean in the low 16 bits of `skullTokenCount` | src/code/z_inventory.c:707-727 |
| `inventory.strayFairies[]` indexed by dungeon (0 Woodfall .. 3 Stone Tower) | src/overlays/actors/ovl_En_Elforg/z_en_elforg.c |
| Reset on the Song of Time: week event flags not in `sPersistentCycleWeekEventRegs`, scene flags not in the scene's persistent mask, stray fairies, skull tokens, ammo, bottle contents, trade slots, Razor Sword -> Kokiri | src/code/z_sram_NES.c:49-250 (table), ~440-650 (reset) |
| Trade items share slots: `SLOT_TRADE_DEED` (Moon's Tear, 4 deeds, consecutive ITEM ids), `SLOT_TRADE_KEY_MAMA`, `SLOT_TRADE_COUPLE` | src/code/z_inventory.c (`gItemSlots`), include/z64item.h |
| Bombers' Notebook: MET events are recorded only with the notebook, other events always | src/code/z_message.c `Message_BombersNotebookQueueEvent` |
| En_Box: item `(params>>5)&0x7F`, chest flag `params&0x1F`; collectible flag `rot.x & 0x7F` (0 when rot.x==180) is set for GI_HEART_PIECE / GI_BOTTLE | src/overlays/actors/ovl_En_Box/z_en_box.h:39-41, src/overlays/actors/ovl_En_Box/z_en_box.c:200-207, :488-489, :500-502 |
| ActorEntry rotation decoding (X uses raw degrees when `id & 0x4000`) | src/code/z_actor.c `Actor_SpawnEntry` |
| En_Item00 collectible flag `(params & 0x7F00) >> 8`, type `ITEM00_HEART_PIECE` = 6 | include/z64actor.h:189, :222 |
| Treasure Chest Shop: win flag is switch `((params>>8)&0xFF) + form` | src/overlays/actors/ovl_En_Takaraya/z_en_takaraya.c:107, :186, :311; .h:11 |
| Heart Containers use collectible flag 0x1F | src/overlays/actors/ovl_Item_B_Heart/z_item_b_heart.c:41, :68 |

### Learned checks
Chest pieces (and Dampe's bottle) keep their flag in the scene data, which the decomp does not contain. When the
player is in the room that holds the chest, `guide_data.c` scans `play->setupActorList` for the `ActorEntry` that
matches `gGuideCustomLearn[]` (actor id + params, the params include the chest flag from OoTMM), decodes the flag the
same way the game does, caches it for the session and then reads the scene flags. Until that room has been visited in
the current session such a location shows as not collected.

### Mystery Milk
`CAP_MYSTERY_MILK` is never set: the decomp has no item named Mystery Milk, so its `ITEM_*` value cannot be confirmed.

## Location flags

Week event flags (all `include/z64save.h`) and the code that sets them:

| Location | Flag | Set in |
| --- | --- | --- |
| Mayor HP | `RECEIVED_MAYOR_HEART_PIECE` | ovl_En_Dt/z_en_dt.c:699 |
| Postman counting game HP | `RECEIVED_POSTMAN_COUNTING_GAME_HEART_PIECE` | ovl_En_Mm3/z_en_mm3.c:447 |
| Rosa Sisters HP | `RECEIVED_ROSA_SISTERS_HEART_PIECE` | ovl_En_Rz/z_en_rz.c:510 |
| Toilet hand HP | `73_08` (after `OFFER_ITEM(GI_HEART_PIECE)`) | ovl_En_Bjt/z_en_bjt.c:47-60 |
| Grandma HPs | `BOMBERS_NOTEBOOK_EVENT_RECEIVED_GRANDMA_SHORT/LONG_STORY_HP` | ovl_En_Nb/z_en_nb.c:152 / :125 |
| Keaton HP | `RECEIVED_KEATON_HEART_PIECE` | ovl_En_Kitan/z_en_kitan.c:190 |
| Deku Playground HP | `RECEIVED_DEKU_PLAYGROUND_HEART_PIECE` | ovl_En_Lift_Nuts/z_en_lift_nuts.c:925 |
| Town / Swamp gallery HP | `RECEIVED_TOWN/SWAMP_SHOOTING_GALLERY_HEART_PIECE` | ovl_En_Syateki_Man/z_en_syateki_man.c:954 / :894 |
| Town / Swamp quivers | `RECEIVED_TOWN/SWAMP_SHOOTING_GALLERY_QUIVER_UPGRADE` | z_en_syateki_man.c:948 / :891 |
| Honey & Darling HP | `RECEIVED_HONEY_AND_DARLING_HEART_PIECE` | ovl_En_Fu/z_en_fu.c:928 |
| Swordsman's School HP | `RECEIVED_SWORDSMANS_SCHOOL_HEART_PIECE` | ovl_En_Kendo_Js/z_en_kendo_js.c:691 |
| Postbox HP | `81_08` (after `OFFER_ITEM(GI_HEART_PIECE)`) | ovl_En_Pst/z_en_pst.c:242-246 |
| Gossip grotto HP | `RECEIVED_GOSSIP_STONE_GROTTO_HEART_PIECE` | ovl_En_Gs/z_en_gs.c:509 |
| Business scrub HP | `RECEIVED_BUSINESS_SCRUB_HEART_PIECE` | ovl_En_Scopenuts/z_en_scopenuts.c:408 |
| Pictograph contest HP | `87_04` (after `OFFER_ITEM(GI_HEART_PIECE)`) | ovl_En_Shn/z_en_shn.c:88-93 |
| Boat archery HP | `26_40` (after `OFFER_ITEM(GI_HEART_PIECE)`) | ovl_En_Dnh/z_en_dnh.c:184-190 |
| Frog Choir HP | `RECEIVED_FROG_CHOIR_HEART_PIECE` | ovl_En_Minifrog/z_en_minifrog.c:545 |
| Beaver race HP / bottle | `RECEIVED_BEAVER_BROS_HEART_PIECE` / `RECEIVED_BEAVER_RACE_BOTTLE` | ovl_En_Az/z_en_az.c:1183 / :1011 |
| Seahorse HP | `RECEIVED_SEAHORSE_HEART_PIECE` | ovl_En_Ot/z_en_ot.c:399 |
| Fisherman HP | `RECEIVED_FISHERMANS_JUMPING_GAME_HEART_PIECE` | ovl_En_Jgame_Tsn/z_en_jgame_tsn.c:395 |
| Evan HP | `RECEIVED_EVAN_HEART_PIECE` | ovl_En_Zos/z_en_zos.c:266 |
| Doggy Racetrack HP | `RECEIVED_DOGGY_RACETRACK_HEART_PIECE` | ovl_En_Aob_01/z_en_aob_01.c:913 |
| Ghost Hut HP | `RECEIVED_SPIRIT_HOUSE_HEART_PIECE` | ovl_En_Gb2/z_en_gb2.c:646 |
| Bank HP / Adult Wallet | `RECEIVED_BANK_HEART_PIECE` / `RECEIVED_BANK_WALLET_UPGRADE` | ovl_En_Ginko_Man/z_en_ginko_man.c:582 / :569 |
| Lab fish HP | `RECEIVED_MARINE_RESEARCH_LAB_FISH_HEART_PIECE` | ovl_En_Col_Man/z_en_col_man.c:140 |
| Giant Wallet | `RECEIVED_OCEANSIDE_WALLET_UPGRADE` | ovl_En_Sth/z_en_sth.c:385 |
| Kotake bottle | `RECEIVED_KOTAKE_BOTTLE` | ovl_En_Trt/z_en_trt.c:459, ovl_En_Trt2/z_en_trt2.c:414 |
| Aliens bottle | `RECEIVED_ALIENS_BOTTLE` | ovl_En_Invadepoh/z_en_invadepoh.c:4136 |
| Goron race bottle | `RECEIVED_GORON_RACE_BOTTLE` | ovl_En_Gk/z_en_gk.c:1018 |
| Madame Aroma bottle | `57_08` (after `OFFER_ITEM(GI_CHATEAU_BOTTLE)`) | ovl_En_Al/z_en_al.c:219-236 |
| Great Spin Attack | `RECEIVED_GREAT_SPIN_ATTACK` | ovl_En_Elfgrp/z_en_elfgrp.c:488 |
| Moon's Tear | `74_40` | ovl_Obj_Moon_Stone/z_obj_moon_stone.c:129 |
| Land Title Deed | `RECEIVED_LAND_TITLE_DEED` | ovl_En_Sellnuts/z_en_sellnuts.c:520 |
| Room Key | `RECEIVED_ROOM_KEY` | ovl_En_An/z_en_an.c:415 |
| Clock Town stray fairy | `08_80` | ovl_En_Elforg/z_en_elforg.c:436 |
| Temples cleared (caps) | `CLEARED_*_TEMPLE` | ovl_Dm_Char01 (Woodfall), ovl_Dm_Char06 / ovl_Door_Warp1:730 (Snowhead), Door_Warp1:745, :755 and z_demo.c:648, :656 |
| Main quest "Enter the Moon" | `ENTERED_THE_MOON` | name and persistence from the decomp (z_sram_NES.c:80); the code that sets it is not in the decomp's C (scene/cutscene data) |

Masks, songs, remains and major items use the inventory (`SLOT_*`) or quest items (`QUEST_*`); the giver actors were
found by their `GI_MASK_*` / `Item_Give` use (En_Js, En_Box, En_Fsn, En_Hs, En_In, En_Ma_Yto, En_Toto, En_Pm, En_Geg,
En_Yb, En_Sth, En_Stone_heishi, En_Guruguru, En_Baba, En_Dno, En_Al; Dm_Char03 Deku, Dm_Char05 Goron/Zora/Gibdo/Couple,
En_Elfgrp Great Fairy's Mask).

### Freestanding pieces (OoTMM flag, decomp cross-check)
Every collectible flag below is listed by OoTMM and is also a persistent collectible bit of that scene in
`include/tables/scene_table.h`, which is how the game keeps Pieces of Heart collected across cycles:
South Clock Town 0x0A, North Clock Town 0x0A, Road to Southern Swamp 0x01, Southern Swamp 0x1E, Deku Palace 0x1E,
Goron Village 0x1E, grottos 0x02 (Bio Baba beehive), Zora Cape 0x07, Pirates' Fortress interior 0x0C, Zora Hall rooms
0x1E, Path to Snowhead 0x08, Great Bay Coast 0x05, Ikana Canyon 0x1E, Ancient Castle 0x0A, moon trials 0x01,
boss lairs 0x1F. Chest pieces use OoTMM's chest flag only to pick the right `ActorEntry` (see Learned checks).

## Requirements

* Caps (`GuideCap`) are read from the save: inventory slots, equipment/upgrade macros (`GET_CUR_EQUIP_VALUE`,
  `GET_CUR_UPG_VALUE`), `playerData.isMagicAcquired / isDoubleMagicAcquired / doubleDefense`, quest items, and the
  four `CLEARED_*` flags. A trade item cap means "holding it now".
* `mmr_logic.py` expands MMR's logic (required + conditional items, time windows) to OR-of-AND over caps, treats tricks
  and non-vanilla settings as unavailable, drops alternatives that need the item itself, prunes caps implied by others
  (only implications that hold for every way MMR allows to obtain them, restricted to progression items), and keeps the
  3 smallest alternatives of at most 6 caps. Dropping alternatives only makes the guide say "not reachable yet" more
  often, never wrongly "reachable".
* Derived caps (Ikana Canyon, Great Bay Temple, Stone Tower Temple, Inverted Stone Tower, Moon access) are computed at
  runtime from their own flattened MMR requirement (`gGuideDerivedCaps`). `CAP_ALL_MASKS` = all 20 non-transformation
  mask slots filled.
* Manual overrides (each explained next to the entry in `dataset.py`): Deku Mask and Song of Healing (MMR starts with
  them; vanilla needs the Song of Time), Blast Mask (MMR also asks for the Letter to Kafei and Pendant, a randomizer
  restriction), Frog Choir HP, Extended Magic Power and the Snowhead stray fairy summary (MMR's only paths need 8-9 caps;
  6 kept, the others implied in the unmodified game), quest steps "Promise to meet Anju", "Post the letter", "Enter
  the Moon", "Defeat Majora", "Stop Sakon".
