// Hero's Journal, world team: runtime scene scan.
//
// Two sources of tracked objects, both read from the running game:
//  (a) live actors in play->actorCtx.actorLists (rooms that are loaded right now);
//  (b) the actor lists of every room file of the current scene, read with the game's own
//      DmaMgr_RequestSync into a recomp_alloc buffer. Room files are listed in play->roomList
//      (set by Scene_CommandRoomList, z_scene.c). One room file is read per frame after a scene
//      change, never per frame afterwards, and the buffer is freed when the scan finishes.
//      Header parsing follows Scene_ExecuteCommands / Scene_CommandAltHeaderList (z_scene.c),
//      spawn filtering follows Actor_SpawnSetupActors / Actor_SpawnEntry (z_actor.c).
#include "world_internal.h"
#include "recomputils.h"

WorldObj gWorldStatic[WORLD_STATIC_MAX];
s32 gWorldStaticCount = 0;
s16 gWorldSceneLocs[WORLD_SCENE_LOC_MAX];
s32 gWorldSceneLocCount = 0;
u8 gWorldScanDone = true;

static s32 sScanRoom = 0;
static s32 sScanRoomCount = 0;
s32 gWorldScanRoomsRead = 0;   // diagnostics: rooms whose file was read
s32 gWorldScanRoomsNoList = 0; // diagnostics: rooms read but no actor list found (bad data or none)
s32 gWorldScanSkipped = 0;     // diagnostics: rooms skipped (size or buffer)
s32 world_scan_room_index(void) { return sScanRoom; }
s32 world_scan_room_count(void) { return sScanRoomCount; }
static u8* sRoomBuf = NULL;      // recomp_alloc'd, 16-byte aligned view in sRoomBufAligned
static u8* sRoomBufAligned = NULL;
static u32 sRoomBufCap = 0;

#define ROOM_FILE_MAX_SIZE 0x100000 // ignore anything bigger than 1 MiB (no MM room is near this)
#define ROOM_CMD_MAX 64

static void world_free_buf(void) {
    if (sRoomBuf != NULL) {
        recomp_free(sRoomBuf);
    }
    sRoomBuf = NULL;
    sRoomBufAligned = NULL;
    sRoomBufCap = 0;
}

static bool world_ensure_buf(u32 size) {
    if (size <= sRoomBufCap && sRoomBufAligned != NULL) {
        return true;
    }
    world_free_buf();
    sRoomBuf = recomp_alloc(size + 16);
    if (sRoomBuf == NULL) {
        return false;
    }
    sRoomBufAligned = (u8*)(((uintptr_t)sRoomBuf + 15) & ~(uintptr_t)15);
    sRoomBufCap = size;
    return true;
}

s32 world_match_location(s16 actorId, s16 params) {
    s32 i;

    for (i = 0; i < gWorldSceneLocCount; i++) {
        const GuideLocation* loc = &gGuideLocations[gWorldSceneLocs[i]];
        u16 mask = (u16)loc->actorParamsMask;

        if (loc->actorId != actorId) {
            continue;
        }
        if (((u16)params & mask) == ((u16)loc->actorParamsValue & mask)) {
            return gWorldSceneLocs[i];
        }
    }
    return -1;
}

// Containers that can hold a stray fairy: the game turns a drop index into an ITEM00 type with
// func_800A8150 (z_en_item00.c); ITEM00_BIG_FAIRY spawns a stray fairy whose collected state is the
// container's collectible flag (Item_DropCollectible, Item_CanDropBigFairy). Param layouts from each
// actor's header / drop function in the decomp.
static bool world_container_fairy(s16 actorId, u16 p, s32* outFlag) {
    s32 index;
    s32 flag;

    switch (actorId) {
        case ACTOR_OBJ_TSUBO: // OBJ_TSUBO_P003F, OBJ_TSUBO_PFE00 (z_obj_tsubo.c func_80927690)
            index = p & 0x3F;
            flag = (p >> 9) & 0x7F;
            break;
        case ACTOR_OBJ_KIBAKO:    // KIBAKO_COLLECTIBLE_ID / _FLAG
        case ACTOR_OBJ_KIBAKO2:   // KIBAKO2_COLLECTIBLE_ID / _FLAG
        case ACTOR_OBJ_COMB:      // OBJCOMB_GET_3F / OBJCOMB_GET_7F00
        case ACTOR_OBJ_TARU:      // OBJ_TARU_GET_3F / OBJ_TARU_GET_7F00
        case ACTOR_OBJ_FLOWERPOT: // ENOBJFLOWERPOT_GET_3F / _GET_7F00
            index = p & 0x3F;
            flag = (p >> 8) & 0x7F;
            break;
        case ACTOR_EN_KUSA: // only ENKUSA_TYPE_GRASS_2 uses a fixed drop: KUSA_GET_PARAM_FC / KUSA_GET_COLLECTIBLE_ID
            if ((p & 0x3) != 3) {
                return false;
            }
            index = (p >> 2) & 0x3F;
            flag = (p >> 8) & 0x7F;
            break;
        case ACTOR_EN_TUBO_TRAP: // EnTuboTrap_DropCollectible
            index = (p >> 8) & 0x3F;
            flag = p & 0x7F;
            break;
        default:
            return false;
    }
    if (func_800A8150(index) != ITEM00_BIG_FAIRY) {
        return false;
    }
    *outFlag = flag;
    return true;
}

bool world_is_fairy_container(s16 id) {
    return (id == ACTOR_OBJ_TSUBO) || (id == ACTOR_OBJ_KIBAKO) || (id == ACTOR_OBJ_KIBAKO2) || (id == ACTOR_OBJ_COMB) ||
           (id == ACTOR_OBJ_TARU) || (id == ACTOR_OBJ_FLOWERPOT) || (id == ACTOR_EN_KUSA) || (id == ACTOR_EN_TUBO_TRAP) ||
           (id == ACTOR_EN_ELFBUB);
}

bool world_classify(s16 actorId, s16 params, WorldObj* out) {
    u16 p = (u16)params;

    out->flagType = WFLAG_NONE;
    out->flag = 0;

    {
        s32 cflag;
        if (world_container_fairy(actorId, (u16)params, &cflag)) {
            out->kind = LOC_STRAY_FAIRY;
            out->flagType = WFLAG_COLLECTIBLE;
            out->flag = cflag;
            return true;
        }
    }

    switch (actorId) {
        case ACTOR_EN_ELFBUB:
            // Bubble: spawns a STRAY_FAIRY_TYPE_BUBBLE fairy with ENELFBUB_GET_SWITCH_FLAG (z_en_elfbub.c)
            out->kind = LOC_STRAY_FAIRY;
            out->flagType = WFLAG_SWITCH;
            out->flag = (p & 0xFE00) >> 9;
            return true;

        case ACTOR_EN_ELFORG:
            // EnElforg_Init / EnElforg_FreeFloating (z_en_elforg.c)
            switch (WG_STRAY_FAIRY_TYPE(p)) {
                case WG_STRAY_FAIRY_TYPE_FAIRY_FOUNTAIN:
                case WG_STRAY_FAIRY_TYPE_RETURNING_TO_FOUNTAIN:
                case WG_STRAY_FAIRY_TYPE_CHEST: // the chest itself is tracked
                    return false;
                case WG_STRAY_FAIRY_TYPE_CLOCK_TOWN:
                    out->flagType = WFLAG_CT_FAIRY;
                    break;
                case WG_STRAY_FAIRY_TYPE_COLLECTIBLE:
                    out->flagType = WFLAG_COLLECTIBLE;
                    out->flag = WG_STRAY_FAIRY_GET_FLAG(p);
                    break;
                default:
                    out->flagType = WFLAG_SWITCH;
                    out->flag = WG_STRAY_FAIRY_GET_FLAG(p);
                    break;
            }
            out->kind = LOC_STRAY_FAIRY;
            return true;

        case ACTOR_EN_SW:
            // EnSw: type 0 is a normal Skullwalltula; others are gold. func_808D9968 checks the treasure flag.
            if (WG_ENSW_GETS_3(p) == 0) {
                return false;
            }
            out->kind = LOC_GOLD_SKULLTULA;
            if (WG_ENSW_GETS_3FC(p) != 0x3F) {
                out->flagType = WFLAG_TREASURE;
                out->flag = WG_ENSW_GETS_3FC(p);
            }
            return true;

        case ACTOR_EN_SI:
            // Skulltula token: Flags_SetTreasure(ENSI_GET_CHEST_FLAG) on pickup (z_en_si.c)
            out->kind = LOC_GOLD_SKULLTULA;
            out->flagType = WFLAG_TREASURE;
            out->flag = WG_ENSI_GET_CHEST_FLAG(p);
            return true;

        case ACTOR_EN_BOX: {
            s32 item = WG_ENBOX_GET_ITEM(p);

            if (item == GI_HEART_PIECE) {
                out->kind = LOC_HEART_PIECE;
            } else if (item == GI_HEART_CONTAINER) {
                out->kind = LOC_HEART_CONTAINER;
            } else if (item == GI_STRAY_FAIRY) {
                out->kind = LOC_STRAY_FAIRY;
            } else if ((item >= GI_MASK_DEKU) && (item <= GI_MASK_KAFEIS_MASK)) {
                out->kind = LOC_MASK;
            } else {
                out->kind = LOC_CHEST;
            }
            out->flagType = WFLAG_TREASURE;
            out->flag = WG_ENBOX_GET_CHEST_FLAG(p);
            return true;
        }

        case ACTOR_EN_ITEM00:
            // EnItem00_Init: collectibleFlag = ENITEM00_GET_7F00, type = params & 0xFF
            if ((p & 0xFF) == ITEM00_HEART_PIECE) {
                out->kind = LOC_HEART_PIECE;
            } else if ((p & 0xFF) == ITEM00_HEART_CONTAINER) {
                out->kind = LOC_HEART_CONTAINER;
            } else {
                return false;
            }
            out->flagType = WFLAG_COLLECTIBLE;
            out->flag = WG_ENITEM00_GET_7F00(p);
            return true;

        default:
            return false;
    }
}

bool world_flag_collected(PlayState* play, const WorldObj* obj) {
    if ((obj->locIndex >= 0) && (obj->locIndex < gGuideLocationCount) &&
        guide_location_collected(play, &gGuideLocations[obj->locIndex])) {
        return true;
    }
    switch (obj->flagType) {
        case WFLAG_SWITCH:
            return Flags_GetSwitch(play, obj->flag) != 0;
        case WFLAG_TREASURE:
            return Flags_GetTreasure(play, obj->flag) != 0;
        case WFLAG_COLLECTIBLE:
            return Flags_GetCollectible(play, obj->flag) != 0;
        case WFLAG_CT_FAIRY:
            return CHECK_WEEKEVENTREG(WEEKEVENTREG_08_80) != 0;
        default:
            return false;
    }
}

s16 world_live_params(Actor* actor) {
    if (actor->id == ACTOR_EN_ITEM00) {
        // EnItem00_Init strips the collectible flag out of params into collectibleFlag.
        EnItem00* item = (EnItem00*)actor;
        return (s16)(((item->collectibleFlag & 0x7F) << 8) | (actor->params & 0xFF));
    }
    return actor->params;
}

bool world_room_loaded(PlayState* play, s32 room) {
    if (room < 0) {
        return true;
    }
    return (room == play->roomCtx.curRoom.num) || (room == play->roomCtx.prevRoom.num);
}

void world_scan_reset(PlayState* play) {
    s32 i;

    gWorldStaticCount = 0;
    gWorldSceneLocCount = 0;
    if (gGuideTarget.type == TARGET_WORLD_OBJ) {
        gGuideTarget.type = TARGET_NONE; // indices refer to the previous scan
        gGuideTarget.index = -1;
    }
    sScanRoom = 0;
    sScanRoomCount = 0;
    gWorldScanRoomsRead = 0;
    gWorldScanRoomsNoList = 0;
    gWorldScanSkipped = 0;
    gWorldScanDone = true;
    world_free_buf();

    if (play == NULL) {
        return;
    }

    for (i = 0; (i < gGuideLocationCount) && (gWorldSceneLocCount < WORLD_SCENE_LOC_MAX); i++) {
        if ((gGuideLocations[i].sceneId == play->sceneId) && (gGuideLocations[i].actorId >= 0)) {
            gWorldSceneLocs[gWorldSceneLocCount++] = i;
        }
    }

    if ((play->roomList.romFiles != NULL) && (play->roomList.count > 0)) {
        sScanRoomCount = play->roomList.count;
        if (sScanRoomCount > ROOM_MAX) {
            sScanRoomCount = ROOM_MAX;
        }
        gWorldScanDone = false;
    }
}

// Resolve a 0x03 (room segment) address inside the loaded room file; returns NULL if out of range.
static void* world_room_ptr(u32 segAddr, u32 fileSize, u32 len) {
    u32 off;

    if ((segAddr >> 24) != 0x03) {
        return NULL;
    }
    off = segAddr & 0x00FFFFFF;
    if ((off + len < off) || (off + len > fileSize)) {
        return NULL;
    }
    return sRoomBufAligned + off;
}

// Walks one header; returns the actor list command found (or NULL). Follows the alternate header for
// the current scene layer like Scene_CommandAltHeaderList does.
static SCmdBase* world_find_actor_cmd(u32 headerOff, u32 fileSize, bool allowAlt) {
    SCmdBase* found = NULL;
    s32 i;

    for (i = 0; i < ROOM_CMD_MAX; i++) {
        SCmdBase* cmd;

        if (headerOff + (i + 1) * sizeof(SCmdBase) > fileSize) {
            break;
        }
        cmd = (SCmdBase*)(sRoomBufAligned + headerOff + i * sizeof(SCmdBase));

        if (cmd->code == SCENE_CMD_ID_END) {
            break;
        }
        if (cmd->code == SCENE_CMD_ID_ACTOR_LIST) {
            found = cmd;
        } else if (allowAlt && (cmd->code == SCENE_CMD_ID_ALTERNATE_HEADER_LIST) && (gSaveContext.sceneLayer > 0) &&
                   (gSaveContext.sceneLayer < 32)) {
            u32* altList = world_room_ptr(cmd->data2, fileSize, gSaveContext.sceneLayer * sizeof(u32));

            if (altList != NULL) {
                u32 alt = altList[gSaveContext.sceneLayer - 1];

                if ((alt != 0) && (world_room_ptr(alt, fileSize, sizeof(SCmdBase)) != NULL)) {
                    // The game runs the alt header and then stops the main header (writes END after this command).
                    SCmdBase* altCmd = world_find_actor_cmd(alt & 0x00FFFFFF, fileSize, false);

                    return (altCmd != NULL) ? altCmd : found;
                }
            }
        }
    }
    return found;
}

static void world_scan_room(PlayState* play, s32 room) {
    RomFile* rf = &play->roomList.romFiles[room];
    u32 size;
    SCmdBase* cmd;
    ActorEntry* entries;
    s32 num;
    s32 i;
    s32 halfDay = play->actorCtx.halfDaysBit;

    if (rf->vromEnd <= rf->vromStart) {
        return;
    }
    size = rf->vromEnd - rf->vromStart;
    if ((size < sizeof(SCmdBase)) || (size > ROOM_FILE_MAX_SIZE) || !world_ensure_buf(size)) {
        gWorldScanSkipped++;
        return;
    }

    // Whole file: compressed files can only be read whole (DmaMgr_ProcessRequest, z_std_dma.c).
    DmaMgr_RequestSync(sRoomBufAligned, rf->vromStart, size);

    gWorldScanRoomsRead++;
    cmd = world_find_actor_cmd(0, size, true);
    if (cmd == NULL) {
        gWorldScanRoomsNoList++;
        return;
    }
    num = cmd->data1;
    entries = world_room_ptr(cmd->data2, size, num * sizeof(ActorEntry));
    if (entries == NULL) {
        return;
    }

    for (i = 0; (i < num) && (gWorldStaticCount < WORLD_STATIC_MAX); i++) {
        ActorEntry* e = &entries[i];
        s16 id = e->id & 0x1FFF; // as Actor_SpawnEntry
        s32 entryHalfDay = ((e->rot.x & 7) << 7) | (e->rot.z & 0x7F);
        WorldObj* obj = &gWorldStatic[gWorldStaticCount];
        bool tracked;

        if (entryHalfDay == 0) {
            entryHalfDay = HALFDAYBIT_ALL;
        }
        if ((halfDay != 0) && !(entryHalfDay & halfDay)) {
            continue; // would not be spawned at this time of day
        }

        tracked = world_classify(id, e->params, obj);
        obj->locIndex = world_match_location(id, e->params);
        if (!tracked) {
            if (obj->locIndex < 0) {
                continue;
            }
            obj->kind = gGuideLocations[obj->locIndex].kind;
            obj->flagType = WFLAG_NONE;
            obj->flag = 0;
        } else if ((id == ACTOR_EN_ITEM00) && (obj->flag == 0) && (obj->locIndex < 0)) {
            continue; // flag 0 = no collectible flag: cannot tell if it was taken while the room is unloaded
        }
        obj->pos.x = e->pos.x;
        obj->pos.y = e->pos.y;
        obj->pos.z = e->pos.z;
        obj->actorId = id;
        obj->params = e->params;
        obj->room = room;
        obj->isLive = false;
        gWorldStaticCount++;
    }
}

void world_scan_step(PlayState* play) {
    if (gWorldScanDone) {
        return;
    }
    if ((play->roomList.romFiles == NULL) || (sScanRoom >= sScanRoomCount)) {
        gWorldScanDone = true;
        world_free_buf();
        return;
    }
    world_scan_room(play, sScanRoom);
    sScanRoom++;
    if (sScanRoom >= sScanRoomCount) {
        gWorldScanDone = true;
        world_free_buf();
    }
}

// Live actor matching (id + params), or a static entry (id + params) whose live counterpart is found by home
// position. Returns false if nothing matches in this scene.
static bool world_find_live(PlayState* play, s16 actorId, u16 mask, u16 value, const Vec3f* home, Actor** out) {
    s32 cat;

    for (cat = 0; cat < ACTORCAT_MAX; cat++) {
        Actor* actor = play->actorCtx.actorLists[cat].first;
        s32 guard = 0;

        while ((actor != NULL) && (guard++ < 512)) {
            if ((actor->id == actorId) && (actor->update != NULL)) {
                if (home != NULL) {
                    f32 dx = actor->home.pos.x - home->x;
                    f32 dy = actor->home.pos.y - home->y;
                    f32 dz = actor->home.pos.z - home->z;

                    if ((dx * dx + dy * dy + dz * dz) < 4.0f * 4.0f) {
                        *out = actor;
                        return true;
                    }
                } else if (((u16)world_live_params(actor) & mask) == (value & mask)) {
                    *out = actor;
                    return true;
                }
            }
            actor = actor->next;
        }
    }
    return false;
}

bool world_find_live_at(PlayState* play, s16 actorId, const Vec3f* home, Actor** out) {
    return world_find_live(play, actorId, 0, 0, home, out);
}

// Marker anchor (a point above the object) plus its world position. Used by markers and find_actor_pos.
bool world_find_anchor(PlayState* play, s16 actorId, s16 paramsMask, s16 paramsValue, Vec3f* outPos, Vec3f* outAnchor,
                       s8* outRoom) {
    Actor* actor = NULL;
    u16 mask = (u16)paramsMask;
    u16 value = (u16)paramsValue;
    s32 i;

    if ((play == NULL) || (actorId < 0)) {
        return false;
    }

    if (world_find_live(play, actorId, mask, value, NULL, &actor)) {
        goto live;
    }

    for (i = 0; i < gWorldStaticCount; i++) {
        WorldObj* obj = &gWorldStatic[i];

        if ((obj->actorId != actorId) || (((u16)obj->params & mask) != (value & mask))) {
            continue;
        }
        if (world_room_loaded(play, obj->room) && world_find_live(play, actorId, 0, 0, &obj->pos, &actor)) {
            goto live;
        }
        if (outPos != NULL) {
            *outPos = obj->pos;
        }
        if (outAnchor != NULL) {
            *outAnchor = obj->pos;
            outAnchor->y += 60.0f;
        }
        if (outRoom != NULL) {
            *outRoom = obj->room;
        }
        return true;
    }
    return false;

live:
    if (outPos != NULL) {
        *outPos = actor->world.pos;
    }
    if (outAnchor != NULL) {
        *outAnchor = actor->focus.pos;
        outAnchor->y += 25.0f;
    }
    if (outRoom != NULL) {
        *outRoom = actor->room;
    }
    return true;
}

bool guide_world_find_actor_pos(PlayState* play, s16 actorId, s16 paramsMask, s16 paramsValue, Vec3f* outPos) {
    return world_find_anchor(play, actorId, paramsMask, paramsValue, outPos, NULL, NULL);
}
