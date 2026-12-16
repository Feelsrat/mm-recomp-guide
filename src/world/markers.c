// Hero's Journal, world team: per-frame update, 3D markers and the off-screen target hint.
//
// Draw point: a return hook on Attention_Draw (z_actor.c). It is called from Interface_Draw
// (z_parameter.c; also from the recomp's patched Interface_Draw) after the minimap, when the
// pause background is not being pre-rendered. Attention_Draw itself appends the lock-on arrow
// (gLockOnArrowDL) to POLY_XLU_DISP with world matrices, and the lock-on reticle to OVERLAY_DISP
// in the interface's centered orthographic view, so both buffers are in a known state there.
#include "modding.h"
#include "world_internal.h"
#include "recomputils.h"

// gameplay_keep is always on segment 4 during gameplay. Address from mm.us.rev1.datasyms.toml
// (gLockOnArrowDL, the arrow Attention_Draw draws over the actor Tatl hovers).
#define WG_LOCK_ON_ARROW_DL ((Gfx*)0x0401F0F0)

WorldMarker gWorldMarkers[WORLD_FRAME_MAX];
s32 gWorldMarkerCount = 0;
u8 gWorldHidden = true;

// Current target, resolved in guide_world_update.
static u8 sTargetActive = false;   // there is a target that is not finished
static u8 sTargetHere = false;     // target is in this scene and has a position
static Vec3f sTargetAnchor;
static char sTargetName[40];
static char sStatus[96];
static char sHudLine[64];
static u8 sTargetIsExit = false;  // marker is on the loading zone toward another scene

static s16 sScanSceneId = -1;
static s32 sScanLayer = -1;
static void* sScanRoomList = NULL;
static s16 sScanHalfDay = -1;

static GuideCaps sCaps;
static s32 sCapsTimer = 0;

static PlayState* sDrawPlay = NULL;

// Diagnostics
static u32 sDrawCalls = 0;      // Attention_Draw return hook calls
static u32 sDrawnFrames = 0;    // frames where markers were actually drawn
static s32 sLiveFound = 0;      // collectible actors seen live this frame
static u8 sHiddenWhy = 0;       // 0 shown, 1 no player, 2 pause/cutscene, 3 textbox, 4 transition, 5 game over
static char sDebug[128];

#define NEARBY_3D_RADIUS 2000.0f
#define NEARBY_3D_MAX 24

// ---------------------------------------------------------------------------------------------
// Small string helpers (no libc in mods)
// ---------------------------------------------------------------------------------------------
static void str_cat(char* dst, s32 cap, const char* src) {
    s32 n = 0;

    if (src == NULL) {
        return;
    }
    while ((n < cap - 1) && (dst[n] != '\0')) {
        n++;
    }
    while ((n < cap - 1) && (*src != '\0')) {
        char c = *src++;
        // the debug font only has printable ASCII
        dst[n++] = ((c >= ' ') && (c < 0x7F)) ? c : '?';
    }
    dst[n] = '\0';
}

static void str_cat_int(char* dst, s32 cap, s32 v) {
    char tmp[12];
    s32 i = 0;
    char out[13];
    s32 o = 0;

    if (v < 0) {
        out[o++] = '-';
        v = -v;
    }
    do {
        tmp[i++] = '0' + (v % 10);
        v /= 10;
    } while ((v != 0) && (i < 11));
    while (i > 0) {
        out[o++] = tmp[--i];
    }
    out[o] = '\0';
    str_cat(dst, cap, out);
}

// ---------------------------------------------------------------------------------------------
// Colors per kind
// ---------------------------------------------------------------------------------------------
void world_kind_color(u8 kind, u8 isTarget, u8* r, u8* g, u8* b) {
    if (isTarget) {
        *r = 60, *g = 255, *b = 90; // target: green
        return;
    }
    switch (kind) {
        case LOC_STRAY_FAIRY:
            *r = 255, *g = 120, *b = 220; // pink
            break;
        case LOC_GOLD_SKULLTULA:
            *r = 255, *g = 210, *b = 40; // gold
            break;
        case LOC_CHEST:
            *r = 190, *g = 120, *b = 60; // brown
            break;
        case LOC_HEART_PIECE:
        case LOC_HEART_CONTAINER:
            *r = 255, *g = 50, *b = 50; // red
            break;
        case LOC_MASK:
            *r = 170, *g = 110, *b = 255; // violet
            break;
        default:
            *r = 120, *g = 200, *b = 255; // light blue: songs, items, NPC checks
            break;
    }
}

// ---------------------------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------------------------
static bool world_is_hidden(PlayState* play) {
    Player* player = GET_PLAYER(play);

    sHiddenWhy = 1;
    if (player == NULL) {
        return true;
    }
    sHiddenWhy = 2;
    if (IS_PAUSED(&play->pauseCtx) || Play_InCsMode(play) || play->soaringCsOrSoTCsPlaying) {
        return true;
    }
    sHiddenWhy = 3;
    if (Message_GetState(&play->msgCtx) != TEXT_STATE_NONE) {
        return true;
    }
    sHiddenWhy = 4;
    if ((play->transitionTrigger != TRANS_TRIGGER_OFF) || (play->transitionMode != TRANS_MODE_OFF)) {
        return true;
    }
    sHiddenWhy = 5;
    if (play->gameOverCtx.state != GAMEOVER_INACTIVE) {
        return true;
    }
    sHiddenWhy = 0;
    return false;
}

static bool world_kind_visible(u8 kind) {
    return (kind < LOC_KIND_COUNT) && gGuideSettings.kindFilter[kind];
}

static bool world_reachable(s16 locIndex) {
    if (!gGuideSettings.reachableOnly || (locIndex < 0) || (locIndex >= gGuideLocationCount)) {
        return true;
    }
    return guide_location_reachable(&gGuideLocations[locIndex], &sCaps);
}

static void world_add_marker(const Vec3f* anchor, u8 kind, u8 isTarget, s8 room) {
    WorldMarker* m;

    if (gWorldMarkerCount >= WORLD_FRAME_MAX) {
        return;
    }
    m = &gWorldMarkers[gWorldMarkerCount++];
    m->pos = *anchor;
    m->kind = kind;
    m->isTarget = isTarget;
    m->room = room;
}

static bool world_near_target(const Vec3f* anchor) {
    f32 dx, dz;

    if (!sTargetHere) {
        return false;
    }
    dx = anchor->x - sTargetAnchor.x;
    dz = anchor->z - sTargetAnchor.z;
    return (dx * dx + dz * dz) < (20.0f * 20.0f);
}

// Is this actor id handled by the generic collectible pass (so the data-table pass must skip it)?
static bool world_is_collectible_actor(s16 id) {
    return (id == ACTOR_EN_ELFORG) || (id == ACTOR_EN_SW) || (id == ACTOR_EN_SI) || (id == ACTOR_EN_BOX) ||
           (id == ACTOR_EN_ITEM00) || world_is_fairy_container(id);
}

// Nearest uncollected tracked object of `kind` in the current scene (live actors in loaded rooms plus
// room-file entries for the others). Returns how many are left; fills outAnchor with the nearest one.
static s32 world_nearest_of_kind(PlayState* play, u8 kind, Vec3f* outAnchor) {
    Player* player = GET_PLAYER(play);
    s32 left = 0;
    f32 best = 1e30f;
    s32 cat;
    s32 i;

    for (cat = 0; cat < ACTORCAT_MAX; cat++) {
        Actor* actor = play->actorCtx.actorLists[cat].first;
        s32 guard = 0;

        while ((actor != NULL) && (guard++ < 512)) {
            WorldObj obj;

            if ((actor->update != NULL) && (actor->init == NULL) && world_is_collectible_actor(actor->id) &&
                (actor->id != ACTOR_EN_ELFBUB) && world_classify(actor->id, world_live_params(actor), &obj) &&
                (obj.kind == kind) && !world_flag_collected(play, &obj)) {
                Vec3f a = actor->focus.pos;
                f32 d;

                a.y += 25.0f;
                d = Math_Vec3f_DistXYZ(&player->actor.world.pos, &a);
                left++;
                if (d < best) {
                    best = d;
                    *outAnchor = a;
                }
            }
            actor = actor->next;
        }
    }
    for (i = 0; i < gWorldStaticCount; i++) {
        WorldObj* obj = &gWorldStatic[i];

        if ((obj->kind != kind) || world_room_loaded(play, obj->room) || world_flag_collected(play, obj)) {
            continue;
        }
        {
            Vec3f a = obj->pos;
            f32 d;

            a.y += 60.0f;
            d = Math_Vec3f_DistXYZ(&player->actor.world.pos, &a);
            left++;
            if (d < best) {
                best = d;
                *outAnchor = a;
            }
        }
    }
    return left;
}

static void world_resolve_target(PlayState* play) {
    const char* name = NULL;
    s16 sceneId = -1;
    const char* routeHint = NULL;
    s16 actorId = -1;
    s16 mask = 0;
    s16 value = 0;
    bool done = false;
    Player* player = GET_PLAYER(play);

    sTargetActive = false;
    sTargetHere = false;
    sTargetIsExit = false;
    sTargetName[0] = '\0';
    sStatus[0] = '\0';
    sHudLine[0] = '\0';

    if (gGuideTarget.type == TARGET_LOCATION) {
        const GuideLocation* loc;

        if ((gGuideTarget.index < 0) || (gGuideTarget.index >= gGuideLocationCount)) {
            return;
        }
        loc = &gGuideLocations[gGuideTarget.index];
        name = loc->name;
        sceneId = loc->sceneId;
        routeHint = loc->hint;
        actorId = loc->actorId;
        mask = loc->actorParamsMask;
        value = loc->actorParamsValue;
        done = guide_location_collected(play, loc);
    } else if (gGuideTarget.type == TARGET_QUEST) {
        const GuideQuest* quest;
        s32 step;

        if ((gGuideTarget.index < 0) || (gGuideTarget.index >= gGuideQuestCount)) {
            return;
        }
        quest = &gGuideQuests[gGuideTarget.index];
        if ((quest->steps == NULL) || (quest->stepCount <= 0)) {
            return;
        }
        step = guide_quest_current_step(play, quest);
        if ((step < 0) || (step >= quest->stepCount)) {
            str_cat(sStatus, sizeof(sStatus), quest->name);
            str_cat(sStatus, sizeof(sStatus), ": complete");
            return;
        }
        name = quest->steps[step].title;
        sceneId = quest->steps[step].sceneId;
        routeHint = quest->steps[step].detail;
        actorId = quest->steps[step].actorId;
        mask = quest->steps[step].actorParamsMask;
        value = quest->steps[step].actorParamsValue;
        {
            GuideSubStep ss;

            if (guide_step_substep(play, &quest->steps[step], &ss)) {
                name = ss.title;
                sceneId = ss.sceneId;
                routeHint = ss.detail;
                actorId = ss.actorId;
                mask = ss.pmask;
                value = ss.pval;
            }
        }
    } else if (gGuideTarget.type == TARGET_WORLD_OBJ) {
        WorldObj* obj;
        Actor* live = NULL;

        if ((gGuideTarget.index < 0) || (gGuideTarget.index >= gWorldStaticCount) || (player == NULL)) {
            return;
        }
        obj = &gWorldStatic[gGuideTarget.index];
        str_cat(sTargetName, sizeof(sTargetName), guide_world_obj_name(gGuideTarget.index));
        if (world_flag_collected(play, obj)) {
            str_cat(sStatus, sizeof(sStatus), sTargetName);
            str_cat(sStatus, sizeof(sStatus), ": done");
            return;
        }
        sTargetActive = true;
        sTargetHere = true;
        sTargetAnchor = obj->pos;
        sTargetAnchor.y += 40.0f;
        if (world_room_loaded(play, obj->room) && world_find_live_at(play, obj->actorId, &obj->pos, &live)) {
            sTargetAnchor = live->focus.pos;
            sTargetAnchor.y += 25.0f;
        }
        {
            s32 meters = (s32)(Math_Vec3f_DistXYZ(&player->actor.world.pos, &sTargetAnchor) * 0.03f);
            str_cat(sStatus, sizeof(sStatus), sTargetName);
            str_cat(sStatus, sizeof(sStatus), " - ");
            str_cat_int(sStatus, sizeof(sStatus), meters);
            str_cat(sStatus, sizeof(sStatus), "m");
        }
        return;
    } else {
        return;
    }

    str_cat(sTargetName, sizeof(sTargetName), (name != NULL) ? name : "Target");
    if (done) {
        str_cat(sStatus, sizeof(sStatus), sTargetName);
        str_cat(sStatus, sizeof(sStatus), ": done");
        return;
    }
    sTargetActive = true;

    if ((sceneId >= 0) && (world_route_canon(sceneId) != world_route_canon(play->sceneId))) {
        s16 routeScene = world_route_target_scene(routeHint, sceneId);
        s16 hop = -1;

        str_cat(sStatus, sizeof(sStatus), sTargetName);
        str_cat(sStatus, sizeof(sStatus), " - go to ");
        str_cat(sStatus, sizeof(sStatus), guide_scene_name(sceneId));
        if ((player != NULL) && (routeScene != world_route_canon(play->sceneId)) &&
            world_route_exit_pos(play, routeScene, &sTargetAnchor, &hop)) {
            s32 meters = (s32)(Math_Vec3f_DistXYZ(&player->actor.world.pos, &sTargetAnchor) * 0.03f);

            sTargetHere = true;
            sTargetIsExit = true;
            str_cat(sStatus, sizeof(sStatus), (hop == -2) ? ", way out " : ", via ");
            if (hop >= 0) {
                str_cat(sStatus, sizeof(sStatus), guide_scene_name(hop));
                str_cat(sStatus, sizeof(sStatus), " ");
            }
            str_cat_int(sStatus, sizeof(sStatus), meters);
            str_cat(sStatus, sizeof(sStatus), "m");
            str_cat(sHudLine, sizeof(sHudLine), "> ");
            str_cat(sHudLine, sizeof(sHudLine), (hop >= 0) ? guide_scene_name(hop) : "Way out");
            if (world_route_canon(hop) != world_route_canon(sceneId)) {
                str_cat(sHudLine, sizeof(sHudLine), " (to ");
                str_cat(sHudLine, sizeof(sHudLine), guide_scene_name(sceneId));
                str_cat(sHudLine, sizeof(sHudLine), ")");
            }
            return;
        }
        if (routeScene != sceneId) {
            // Grotto: the route ends in the scene the grotto is in; the hint says which hole.
            str_cat(sStatus, sizeof(sStatus), " (a grotto in ");
            str_cat(sStatus, sizeof(sStatus), guide_scene_name(routeScene));
            str_cat(sStatus, sizeof(sStatus), ")");
        }
        str_cat(sHudLine, sizeof(sHudLine), "> ");
        str_cat(sHudLine, sizeof(sHudLine), guide_scene_name(sceneId));
        return;
    }

    // Summary targets ("all stray fairies here", spider house tokens): point at the nearest one left.
    if ((gGuideTarget.type == TARGET_LOCATION) && (player != NULL) &&
        ((gGuideLocations[gGuideTarget.index].checkType == CHECK_STRAY_FAIRY) ||
         (gGuideLocations[gGuideTarget.index].checkType == CHECK_SKULL_COUNT))) {
        u8 kind = (gGuideLocations[gGuideTarget.index].checkType == CHECK_STRAY_FAIRY) ? LOC_STRAY_FAIRY
                                                                                         : LOC_GOLD_SKULLTULA;
        s32 left = world_nearest_of_kind(play, kind, &sTargetAnchor);

        if (left > 0) {
            f32 dist = Math_Vec3f_DistXYZ(&player->actor.world.pos, &sTargetAnchor);
            s32 meters = (s32)(dist * 0.03f);

            sTargetHere = true;
            sTargetName[0] = '\0';
            str_cat(sTargetName, sizeof(sTargetName), (kind == LOC_STRAY_FAIRY) ? "Nearest fairy" : "Nearest token");
            str_cat(sStatus, sizeof(sStatus), sTargetName);
            str_cat(sStatus, sizeof(sStatus), " - ");
            str_cat_int(sStatus, sizeof(sStatus), meters);
            str_cat(sStatus, sizeof(sStatus), "m, ");
            str_cat_int(sStatus, sizeof(sStatus), left);
            str_cat(sStatus, sizeof(sStatus), " left here");
            str_cat(sHudLine, sizeof(sHudLine), sStatus);
            return;
        }
    }

    if ((sceneId >= 0) && (actorId >= 0) && (player != NULL) &&
        world_find_anchor(play, actorId, mask, value, NULL, &sTargetAnchor, NULL)) {
        f32 dist = Math_Vec3f_DistXYZ(&player->actor.world.pos, &sTargetAnchor);
        // Approximate meters: human Link is about 45 units (~1.4 m) tall, so ~3 cm per unit.
        s32 meters = (s32)(dist * 0.03f);

        sTargetHere = true;
        str_cat(sStatus, sizeof(sStatus), sTargetName);
        str_cat(sStatus, sizeof(sStatus), " - ");
        str_cat_int(sStatus, sizeof(sStatus), meters);
        str_cat(sStatus, sizeof(sStatus), "m");

        str_cat(sHudLine, sizeof(sHudLine), sTargetName);
        sHudLine[30] = '\0';
        str_cat(sHudLine, sizeof(sHudLine), " ");
        str_cat_int(sHudLine, sizeof(sHudLine), meters);
        str_cat(sHudLine, sizeof(sHudLine), "m");
        return;
    }

    str_cat(sStatus, sizeof(sStatus), sTargetName);
    if (sceneId >= 0) {
        str_cat(sStatus, sizeof(sStatus), " - in this area");
    }
}

static void world_collect_nearby(PlayState* play) {
    s32 i;
    s32 cat;

    // (a) live actors in loaded rooms
    sLiveFound = 0;
    for (cat = 0; cat < ACTORCAT_MAX; cat++) {
        Actor* actor = play->actorCtx.actorLists[cat].first;
        s32 guard = 0;

        while ((actor != NULL) && (guard++ < 512)) {
            WorldObj obj;
            s16 params;
            Vec3f anchor;

            if ((actor->update == NULL) || (actor->init != NULL) || !world_is_collectible_actor(actor->id) ||
                (actor->id == ACTOR_EN_ELFBUB)) { // the bubble's live child fairy is tracked instead
                actor = actor->next;
                continue;
            }
            params = world_live_params(actor);
            sLiveFound++;
            if (world_classify(actor->id, params, &obj)) {
                obj.locIndex = world_match_location(actor->id, params);
                if ((obj.locIndex >= 0) && (obj.locIndex < gGuideLocationCount)) {
                    obj.kind = gGuideLocations[obj.locIndex].kind;
                }
                anchor = actor->focus.pos;
                anchor.y += 25.0f;
                if (!world_flag_collected(play, &obj) && world_kind_visible(obj.kind) &&
                    world_reachable(obj.locIndex) && !world_near_target(&anchor)) {
                    world_add_marker(&anchor, obj.kind, false, actor->room);
                }
            }
            actor = actor->next;
        }
    }

    // (b) room-file entries in rooms that are not loaded
    for (i = 0; i < gWorldStaticCount; i++) {
        WorldObj* obj = &gWorldStatic[i];
        Vec3f anchor;

        if (world_room_loaded(play, obj->room) || !world_is_collectible_actor(obj->actorId)) {
            continue;
        }
        if (world_flag_collected(play, obj) || !world_kind_visible(obj->kind) || !world_reachable(obj->locIndex)) {
            continue;
        }
        anchor = obj->pos;
        anchor.y += 60.0f;
        if (!world_near_target(&anchor)) {
            world_add_marker(&anchor, obj->kind, false, obj->room);
        }
    }

    // (c) data-table locations held by other actors (NPCs, ...)
    for (i = 0; i < gWorldSceneLocCount; i++) {
        s16 li = gWorldSceneLocs[i];
        const GuideLocation* loc = &gGuideLocations[li];
        Vec3f anchor;
        s8 room = -1;

        if (world_is_collectible_actor(loc->actorId) || !world_kind_visible(loc->kind) || !world_reachable(li)) {
            continue;
        }
        if (guide_location_collected(play, loc)) {
            continue;
        }
        if (world_find_anchor(play, loc->actorId, loc->actorParamsMask, loc->actorParamsValue, NULL, &anchor, &room) &&
            !world_near_target(&anchor)) {
            world_add_marker(&anchor, loc->kind, false, room);
        }
    }
}

// Sort markers by distance to the player (target stays first). n <= WORLD_FRAME_MAX.
static void world_sort_markers(PlayState* play) {
    Player* player = GET_PLAYER(play);
    f32 dist[WORLD_FRAME_MAX];
    s32 i, j;
    s32 start = (gWorldMarkerCount > 0 && gWorldMarkers[0].isTarget) ? 1 : 0;

    if (player == NULL) {
        return;
    }
    for (i = 0; i < gWorldMarkerCount; i++) {
        f32 dx = gWorldMarkers[i].pos.x - player->actor.world.pos.x;
        f32 dy = gWorldMarkers[i].pos.y - player->actor.world.pos.y;
        f32 dz = gWorldMarkers[i].pos.z - player->actor.world.pos.z;

        dist[i] = dx * dx + dy * dy + dz * dz;
    }
    for (i = start + 1; i < gWorldMarkerCount; i++) {
        WorldMarker m = gWorldMarkers[i];
        f32 d = dist[i];

        for (j = i - 1; (j >= start) && (dist[j] > d); j--) {
            gWorldMarkers[j + 1] = gWorldMarkers[j];
            dist[j + 1] = dist[j];
        }
        gWorldMarkers[j + 1] = m;
        dist[j + 1] = d;
    }
}

// ---------------------------------------------------------------------------------------------
// World team API
// ---------------------------------------------------------------------------------------------
void guide_world_init(void) {
    gWorldMarkerCount = 0;
    gWorldHidden = true;
    sScanSceneId = -1;
    sScanRoomList = NULL;
    world_scan_reset(NULL);
}

void guide_world_on_scene_start(PlayState* play) {
    // Called on scene and room changes. The room-file scan only depends on the scene, its layer and the
    // time of day, so it is restarted only when one of those changes (see guide_world_update).
    if (play == NULL) {
        return;
    }
    if ((play->sceneId != sScanSceneId) || (gSaveContext.sceneLayer != sScanLayer) ||
        ((void*)play->roomList.romFiles != sScanRoomList)) {
        sScanSceneId = play->sceneId;
        sScanLayer = gSaveContext.sceneLayer;
        sScanRoomList = play->roomList.romFiles;
        sScanHalfDay = play->actorCtx.halfDaysBit;
        world_scan_reset(play);
    }
}

void guide_world_update(PlayState* play) {
    if (play == NULL) {
        return;
    }
    if ((play->sceneId != sScanSceneId) || (gSaveContext.sceneLayer != sScanLayer) ||
        ((void*)play->roomList.romFiles != sScanRoomList) || (play->actorCtx.halfDaysBit != sScanHalfDay)) {
        sScanSceneId = play->sceneId;
        sScanLayer = gSaveContext.sceneLayer;
        sScanRoomList = play->roomList.romFiles;
        sScanHalfDay = play->actorCtx.halfDaysBit;
        world_scan_reset(play);
    }
    world_scan_step(play);
    world_route_step();

    if (--sCapsTimer <= 0) {
        guide_compute_caps(play, &sCaps);
        sCapsTimer = 30;
    }

    gWorldHidden = world_is_hidden(play);
    gWorldMarkerCount = 0;

    world_resolve_target(play);
    if (sTargetHere) {
        world_add_marker(&sTargetAnchor, 0xFF, true, -1);
    }
    if (gGuideSettings.showNearby || gGuideSettings.showMapIcons) {
        world_collect_nearby(play);
    }
    world_sort_markers(play);

}

// ---------------------------------------------------------------------------------------------
// "This area" list
// ---------------------------------------------------------------------------------------------
static const char* world_obj_where(const WorldObj* obj) {
    u16 p = (u16)obj->params;

    switch (obj->actorId) {
        case ACTOR_EN_ELFORG:
            switch (p & 0xF) { // STRAY_FAIRY_TYPE
                case 2:
                    return "in a bubble";
                case 4:
                    return "inside an enemy";
                case 5:
                    return "hidden, hit the spot";
                default:
                    return "floating in the open";
            }
        case ACTOR_EN_ELFBUB:
            return "in a bubble";
        case ACTOR_EN_BOX:
            return "in a chest";
        case ACTOR_OBJ_TSUBO:
        case ACTOR_EN_TUBO_TRAP:
            return "in a pot";
        case ACTOR_OBJ_FLOWERPOT:
            return "in a flower pot";
        case ACTOR_OBJ_KIBAKO:
        case ACTOR_OBJ_KIBAKO2:
            return "in a crate";
        case ACTOR_OBJ_TARU:
            return "in a barrel";
        case ACTOR_OBJ_COMB:
            return "in a beehive";
        case ACTOR_EN_KUSA:
            return "under grass";
        case ACTOR_EN_SW:
            return "on a wall or ceiling";
        case ACTOR_EN_SI:
            return "token on the ground";
        case ACTOR_EN_ITEM00:
            return "lying in the open";
        default:
            return "";
    }
}

static char sObjName[64];

const char* guide_world_obj_name(s16 index) {
    sObjName[0] = '\0';
    if ((index < 0) || (index >= gWorldStaticCount)) {
        return "Object in this area";
    }
    switch (gWorldStatic[index].kind) {
        case LOC_STRAY_FAIRY:
            str_cat(sObjName, sizeof(sObjName), "Stray fairy");
            break;
        case LOC_GOLD_SKULLTULA:
            str_cat(sObjName, sizeof(sObjName), "Gold Skulltula");
            break;
        case LOC_HEART_PIECE:
            str_cat(sObjName, sizeof(sObjName), "Piece of Heart");
            break;
        case LOC_HEART_CONTAINER:
            str_cat(sObjName, sizeof(sObjName), "Heart Container");
            break;
        case LOC_MASK:
            str_cat(sObjName, sizeof(sObjName), "Mask");
            break;
        default:
            str_cat(sObjName, sizeof(sObjName), "Chest");
            break;
    }
    if (gWorldStatic[index].actorId != ACTOR_EN_BOX || gWorldStatic[index].kind != LOC_CHEST) {
        str_cat(sObjName, sizeof(sObjName), ", ");
        str_cat(sObjName, sizeof(sObjName), world_obj_where(&gWorldStatic[index]));
    }
    return sObjName;
}

bool guide_world_scan_done(void) {
    return gWorldScanDone;
}

void guide_world_count(PlayState* play, u8 kind, s32* total, s32* collected) {
    s32 i;

    *total = 0;
    *collected = 0;
    if (play == NULL) {
        return;
    }
    for (i = 0; i < gWorldStaticCount; i++) {
        if (gWorldStatic[i].kind == kind) {
            (*total)++;
            if (world_flag_collected(play, &gWorldStatic[i])) {
                (*collected)++;
            }
        }
    }
}

s32 guide_world_list(PlayState* play, GuideWorldItem* out, s32 max) {
    Player* player;
    s32 n = 0;
    s32 i, j;

    if ((play == NULL) || ((player = GET_PLAYER(play)) == NULL)) {
        return 0;
    }
    for (i = 0; (i < gWorldStaticCount) && (n < max); i++) {
        WorldObj* obj = &gWorldStatic[i];
        GuideWorldItem* it;
        f32 d;

        if (obj->flagType == WFLAG_NONE) {
            continue; // data-table NPCs are listed in the Locations tab
        }
        it = &out[n++];
        d = Math_Vec3f_DistXYZ(&player->actor.world.pos, &obj->pos);
        it->kind = obj->kind;
        it->collected = world_flag_collected(play, obj);
        it->room = obj->room;
        it->index = (s16)i;
        it->meters = (s16)(d * 0.03f);
        it->dyMeters = (s16)((obj->pos.y - player->actor.world.pos.y) * 0.03f);
        it->where = world_obj_where(obj);
    }
    // insertion sort: missing first, then nearest
    for (i = 1; i < n; i++) {
        GuideWorldItem t = out[i];
        j = i - 1;
        while ((j >= 0) && ((out[j].collected > t.collected) ||
                            ((out[j].collected == t.collected) && (out[j].meters > t.meters)))) {
            out[j + 1] = out[j];
            j--;
        }
        out[j + 1] = t;
    }
    return n;
}

const char* guide_world_debug_text(PlayState* play) {
    static const char* sWhy[] = { "no", "noplayer", "pause/cs", "text", "transition", "gameover" };
    sDebug[0] = '\0';
    str_cat(sDebug, sizeof(sDebug), "draw ");
    str_cat_int(sDebug, sizeof(sDebug), (s32)sDrawCalls);
    str_cat(sDebug, sizeof(sDebug), "/");
    str_cat_int(sDebug, sizeof(sDebug), (s32)sDrawnFrames);
    str_cat(sDebug, sizeof(sDebug), " scan ");
    str_cat_int(sDebug, sizeof(sDebug), world_scan_room_index());
    str_cat(sDebug, sizeof(sDebug), "/");
    str_cat_int(sDebug, sizeof(sDebug), world_scan_room_count());
    str_cat(sDebug, sizeof(sDebug), " rd");
    str_cat_int(sDebug, sizeof(sDebug), gWorldScanRoomsRead);
    str_cat(sDebug, sizeof(sDebug), " nl");
    str_cat_int(sDebug, sizeof(sDebug), gWorldScanRoomsNoList);
    str_cat(sDebug, sizeof(sDebug), " sk");
    str_cat_int(sDebug, sizeof(sDebug), gWorldScanSkipped);
    str_cat(sDebug, sizeof(sDebug), " obj ");
    str_cat_int(sDebug, sizeof(sDebug), gWorldStaticCount);
    str_cat(sDebug, sizeof(sDebug), " loc ");
    str_cat_int(sDebug, sizeof(sDebug), gWorldSceneLocCount);
    str_cat(sDebug, sizeof(sDebug), " live ");
    str_cat_int(sDebug, sizeof(sDebug), sLiveFound);
    str_cat(sDebug, sizeof(sDebug), " mk ");
    str_cat_int(sDebug, sizeof(sDebug), gWorldMarkerCount);
    str_cat(sDebug, sizeof(sDebug), " hide ");
    str_cat(sDebug, sizeof(sDebug), sWhy[sHiddenWhy < 6 ? sHiddenWhy : 0]);
    str_cat(sDebug, sizeof(sDebug), " scene ");
    str_cat_int(sDebug, sizeof(sDebug), (play != NULL) ? play->sceneId : -1);
    str_cat(sDebug, sizeof(sDebug), gGuideSettings.showMarkers ? " on" : " OFF");
    str_cat(sDebug, sizeof(sDebug), " route ");
    str_cat_int(sDebug, sizeof(sDebug), gRouteScenesRead);
    str_cat(sDebug, sizeof(sDebug), "/");
    str_cat_int(sDebug, sizeof(sDebug), gRouteEdges);
    return sDebug;
}

const char* guide_world_target_status(PlayState* play) {
    if (gGuideTarget.type == TARGET_NONE) {
        return "";
    }
    return sStatus;
}

// ---------------------------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------------------------
__attribute__((unused)) static void world_draw_3d(PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 i;
    s32 drawn = 0;
    f32 bob = Math_SinS(play->gameplayFrames * 0x800) * 6.0f;

    OPEN_DISPS(play->state.gfxCtx);

    POLY_XLU_DISP = Gfx_SetupDL(POLY_XLU_DISP, SETUPDL_7);

    for (i = 0; i < gWorldMarkerCount; i++) {
        WorldMarker* m = &gWorldMarkers[i];
        f32 dist;
        f32 scale;
        u8 r, g, b;

        if (!m->isTarget && (!gGuideSettings.showNearby || (drawn >= NEARBY_3D_MAX))) {
            continue;
        }
        dist = Math_Vec3f_DistXYZ(&player->actor.world.pos, &m->pos);
        if (!m->isTarget && (dist > NEARBY_3D_RADIUS)) {
            continue;
        }
        if (!m->isTarget) {
            drawn++;
        }
        // Grow with distance so far markers stay readable (same base scale as Attention_Draw's arrow).
        scale = 1.0f + dist / 600.0f;
        if (scale > 4.0f) {
            scale = 4.0f;
        }
        if (m->isTarget) {
            scale *= 1.3f;
        }
        world_kind_color(m->kind, m->isTarget, &r, &g, &b);

        Matrix_Translate(m->pos.x, m->pos.y + bob * scale, m->pos.z, MTXMODE_NEW);
        Matrix_RotateYS(play->gameplayFrames * 0xBB8, MTXMODE_APPLY);
        Matrix_Scale(0.035f * scale, 0.06f * scale, 0.05f * scale, MTXMODE_APPLY);
        gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, r, g, b, 255);
        MATRIX_FINALIZE_AND_LOAD(POLY_XLU_DISP++, play->state.gfxCtx);
        gSPDisplayList(POLY_XLU_DISP++, WG_LOCK_ON_ARROW_DL);
    }

    CLOSE_DISPS(play->state.gfxCtx);
}

static void world_draw_text_at(PlayState* play, const char* text, s32 cx, s32 y) {
    GfxPrint printer;
    s32 len = 0;
    s32 x;

    while ((text[len] != '\0') && (len < 40)) {
        len++;
    }
    if (len == 0) {
        return;
    }
    x = cx - len * 4;
    if (x < 4) {
        x = 4;
    }
    if (x > SCREEN_WIDTH - 4 - len * 8) {
        x = SCREEN_WIDTH - 4 - len * 8;
    }
    if (y < 4) {
        y = 4;
    }
    if (y > SCREEN_HEIGHT - 12) {
        y = SCREEN_HEIGHT - 12;
    }

    OPEN_DISPS(play->state.gfxCtx);
    bzero(&printer, sizeof(printer));
    GfxPrint_Init(&printer);
    GfxPrint_Open(&printer, OVERLAY_DISP);
    GfxPrint_SetColor(&printer, 255, 255, 255, 255);
    GfxPrint_SetPosPx(&printer, x, y);
    GfxPrint_PrintString(&printer, text);
    OVERLAY_DISP = GfxPrint_Close(&printer);
    CLOSE_DISPS(play->state.gfxCtx);
    Gfx_SetupDL39_Overlay(play->state.gfxCtx);
}

static void world_draw_text(PlayState* play, const char* text, s32 y) {
    GfxPrint printer;
    s32 len = 0;
    s32 x;

    while ((text[len] != '\0') && (len < 40)) {
        len++;
    }
    if (len == 0) {
        return;
    }
    x = (SCREEN_WIDTH - len * 8) / 2;
    if (x < 8) {
        x = 8;
    }

    OPEN_DISPS(play->state.gfxCtx);

    bzero(&printer, sizeof(printer));
    GfxPrint_Init(&printer);
    GfxPrint_Open(&printer, OVERLAY_DISP);
    GfxPrint_SetColor(&printer, 140, 255, 160, 255);
    GfxPrint_SetPosPx(&printer, x, y);
    GfxPrint_PrintString(&printer, text);
    OVERLAY_DISP = GfxPrint_Close(&printer);

    CLOSE_DISPS(play->state.gfxCtx);

    // GfxPrint leaves a CI texture LUT mode set; restore the interface's usual state.
    Gfx_SetupDL39_Overlay(play->state.gfxCtx);
}

// Arrow at the screen edge pointing at the target. Coordinates are the centered orthographic view
// Interface_Draw sets up for the lock-on reticle (x right, y up, origin at screen center).
__attribute__((unused)) static void world_draw_edge_arrow(PlayState* play, f32 nx, f32 ny) {
    Vtx* vtx;
    f32 len = sqrtf(nx * nx + ny * ny);
    f32 ex, ey;
    f32 angle;

    if (len < 0.0001f) {
        nx = 0.0f;
        ny = -1.0f;
        len = 1.0f;
    }
    nx /= len;
    ny /= len;
    ex = nx * 140.0f;
    ey = ny * 95.0f;
    angle = Math_FAtan2F(ny, nx);

    OPEN_DISPS(play->state.gfxCtx);

    vtx = GRAPH_ALLOC(play->state.gfxCtx, 3 * sizeof(Vtx));
    bzero(vtx, 3 * sizeof(Vtx));
    vtx[0].v.ob[0] = 9;
    vtx[0].v.ob[1] = 0;
    vtx[1].v.ob[0] = -6;
    vtx[1].v.ob[1] = 7;
    vtx[2].v.ob[0] = -6;
    vtx[2].v.ob[1] = -7;
    vtx[0].v.cn[3] = vtx[1].v.cn[3] = vtx[2].v.cn[3] = 255;

    gDPPipeSync(OVERLAY_DISP++);
    gSPTexture(OVERLAY_DISP++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gSPClearGeometryMode(OVERLAY_DISP++, G_ZBUFFER | G_LIGHTING | G_CULL_BOTH | G_FOG | G_TEXTURE_GEN |
                                             G_TEXTURE_GEN_LINEAR);
    gSPSetGeometryMode(OVERLAY_DISP++, G_SHADE | G_SHADING_SMOOTH);
    gDPSetCycleType(OVERLAY_DISP++, G_CYC_1CYCLE);
    gDPSetRenderMode(OVERLAY_DISP++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 60, 255, 90, 230);

    Matrix_Translate(ex, ey, 0.0f, MTXMODE_NEW);
    Matrix_RotateZF(angle, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(OVERLAY_DISP++, play->state.gfxCtx);
    gSPVertex(OVERLAY_DISP++, vtx, 3, 0);
    gSP1Triangle(OVERLAY_DISP++, 0, 1, 2, 0);
    gDPPipeSync(OVERLAY_DISP++);

    CLOSE_DISPS(play->state.gfxCtx);

    // Restore the interface's usual state for whatever Interface_Draw draws next.
    Gfx_SetupDL39_Overlay(play->state.gfxCtx);
}

// ---------------------------------------------------------------------------------------------
// Screen-space markers (WoW retail style): flat icons projected from the world position, drawn on the
// interface layer so they show through walls. The tracked target gets a larger icon with its distance
// underneath and sticks to the screen edge with an arrow when it is off screen or behind the camera.
// Coordinates: the centered orthographic view Interface_Draw sets up (x right, y up, +-160 x +-120).
// ---------------------------------------------------------------------------------------------
#define SCR_HALF_W 160.0f
#define SCR_HALF_H 120.0f
#define SCR_EDGE_X 146.0f
#define SCR_EDGE_Y 100.0f

static void scr_setup(PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gSPTexture(OVERLAY_DISP++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gSPClearGeometryMode(OVERLAY_DISP++, G_ZBUFFER | G_LIGHTING | G_CULL_BOTH | G_FOG | G_TEXTURE_GEN |
                                             G_TEXTURE_GEN_LINEAR);
    gSPSetGeometryMode(OVERLAY_DISP++, G_SHADE | G_SHADING_SMOOTH);
    gDPSetCycleType(OVERLAY_DISP++, G_CYC_1CYCLE);
    gDPSetRenderMode(OVERLAY_DISP++, G_RM_XLU_SURF, G_RM_XLU_SURF2);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    CLOSE_DISPS(play->state.gfxCtx);
}

// A diamond of half-size `size` at (x, y), drawn as a dark outline plus a colored fill.
static void scr_diamond(PlayState* play, f32 x, f32 y, f32 size, u8 r, u8 g, u8 b, u8 a) {
    Vtx* vtx;
    s32 i;
    s16 o = (s16)(size + 1.5f);
    s16 n = (s16)size;
    s16 c = (s16)(size * 0.35f);

    OPEN_DISPS(play->state.gfxCtx);

    vtx = GRAPH_ALLOC(play->state.gfxCtx, 12 * sizeof(Vtx));
    bzero(vtx, 12 * sizeof(Vtx));
    // outline
    vtx[0].v.ob[1] = o;  vtx[1].v.ob[0] = o;  vtx[2].v.ob[1] = -o; vtx[3].v.ob[0] = -o;
    // fill
    vtx[4].v.ob[1] = n;  vtx[5].v.ob[0] = n;  vtx[6].v.ob[1] = -n; vtx[7].v.ob[0] = -n;
    // white center pip
    vtx[8].v.ob[1] = c;  vtx[9].v.ob[0] = c;  vtx[10].v.ob[1] = -c; vtx[11].v.ob[0] = -c;
    for (i = 0; i < 12; i++) {
        vtx[i].v.cn[3] = 255;
    }

    Matrix_Translate(x, y, 0.0f, MTXMODE_NEW);
    MATRIX_FINALIZE_AND_LOAD(OVERLAY_DISP++, play->state.gfxCtx);
    gSPVertex(OVERLAY_DISP++, vtx, 12, 0);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 10, 10, 14, (a * 3) / 4);
    gSP2Triangles(OVERLAY_DISP++, 0, 1, 2, 0, 0, 2, 3, 0);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, r, g, b, a);
    gSP2Triangles(OVERLAY_DISP++, 4, 5, 6, 0, 4, 6, 7, 0);
    if (size >= 6.0f) {
        gDPPipeSync(OVERLAY_DISP++);
        gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, a);
        gSP2Triangles(OVERLAY_DISP++, 8, 9, 10, 0, 8, 10, 11, 0);
    }
    gDPPipeSync(OVERLAY_DISP++);

    CLOSE_DISPS(play->state.gfxCtx);
}

// Small arrow next to an edge-clamped icon, pointing outwards along (dx, dy).
static void scr_edge_arrow(PlayState* play, f32 x, f32 y, f32 dx, f32 dy, u8 r, u8 g, u8 b) {
    Vtx* vtx;
    f32 angle = Math_FAtan2F(dy, dx);

    OPEN_DISPS(play->state.gfxCtx);
    vtx = GRAPH_ALLOC(play->state.gfxCtx, 3 * sizeof(Vtx));
    bzero(vtx, 3 * sizeof(Vtx));
    vtx[0].v.ob[0] = 22;
    vtx[1].v.ob[0] = 14;
    vtx[1].v.ob[1] = 6;
    vtx[2].v.ob[0] = 14;
    vtx[2].v.ob[1] = -6;
    vtx[0].v.cn[3] = vtx[1].v.cn[3] = vtx[2].v.cn[3] = 255;
    Matrix_Translate(x, y, 0.0f, MTXMODE_NEW);
    Matrix_RotateZF(angle, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(OVERLAY_DISP++, play->state.gfxCtx);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, r, g, b, 235);
    gSPVertex(OVERLAY_DISP++, vtx, 3, 0);
    gSP1Triangle(OVERLAY_DISP++, 0, 1, 2, 0);
    gDPPipeSync(OVERLAY_DISP++);
    CLOSE_DISPS(play->state.gfxCtx);
}

// Project a world point. Returns true if it is in front of the camera and on screen; (sx, sy) are in
// the centered ortho space. When behind the camera, (sx, sy) is the mirrored direction.
static bool scr_project(PlayState* play, const Vec3f* pos, f32* sx, f32* sy) {
    Vec3f clip;
    f32 w;

    SkinMatrix_Vec3fMtxFMultXYZW(&play->viewProjectionMtxF, (Vec3f*)pos, &clip, &w);
    if (w > 1.0f) {
        *sx = (clip.x / w) * SCR_HALF_W;
        *sy = (clip.y / w) * SCR_HALF_H;
        return (*sx > -SCR_EDGE_X) && (*sx < SCR_EDGE_X) && (*sy > -SCR_EDGE_Y) && (*sy < SCR_EDGE_Y);
    }
    *sx = -clip.x;
    *sy = -clip.y;
    if ((*sx * *sx + *sy * *sy) < 0.0001f) {
        *sy = -1.0f;
    }
    // push far outside so the clamp below puts it on the edge
    *sx *= 100000.0f;
    *sy *= 100000.0f;
    return false;
}

static void scr_clamp_to_edge(f32* x, f32* y) {
    f32 ax = (*x < 0.0f) ? -*x : *x;
    f32 ay = (*y < 0.0f) ? -*y : *y;
    f32 k = 1.0f;

    if (ax > SCR_EDGE_X) {
        k = SCR_EDGE_X / ax;
    }
    if (ay * k > SCR_EDGE_Y) {
        k = SCR_EDGE_Y / ay;
    }
    *x *= k;
    *y *= k;
}

static void world_draw_screen(PlayState* play) {
    Player* player = GET_PLAYER(play);
    s32 i;
    s32 drawn = 0;
    bool targetDrawn = false;
    f32 targetX = 0.0f, targetY = 0.0f;
    s32 targetMeters = 0;

    scr_setup(play);

    // Nearby collectibles first, target last so it is on top.
    for (i = gWorldMarkerCount - 1; i >= 0; i--) {
        WorldMarker* m = &gWorldMarkers[i];
        f32 dist = Math_Vec3f_DistXYZ(&player->actor.world.pos, &m->pos);
        f32 x, y, size;
        u8 r, g, b, a;
        bool onScreen = scr_project(play, &m->pos, &x, &y);

        world_kind_color(m->kind, m->isTarget, &r, &g, &b);
        if (m->isTarget) {
            if (!onScreen) {
                scr_clamp_to_edge(&x, &y);
                scr_edge_arrow(play, x, y, x, y, r, g, b);
            }
            size = 8.0f;
            scr_diamond(play, x, y, size, r, g, b, 255);
            targetDrawn = true;
            targetX = x;
            targetY = y;
            targetMeters = (s32)(dist / 33.0f);
            continue;
        }
        if (!gGuideSettings.showNearby || !onScreen || (dist > NEARBY_3D_RADIUS) || (drawn >= NEARBY_3D_MAX)) {
            continue;
        }
        drawn++;
        // Closer = bigger and more solid.
        size = 6.0f - dist / 500.0f;
        if (size < 3.5f) {
            size = 3.5f;
        }
        a = (dist < 1000.0f) ? 240 : (u8)(240 - (dist - 1000.0f) * 0.12f);
        scr_diamond(play, x, y, size, r, g, b, a);
    }

    // Restore the interface's usual state for the text and whatever Interface_Draw draws next.
    Gfx_SetupDL39_Overlay(play->state.gfxCtx);

    if (targetDrawn) {
        char buf[16];
        s32 px = (s32)(SCR_HALF_W + targetX);
        s32 py = (s32)(SCR_HALF_H - targetY) + 12;

        buf[0] = '\0';
        str_cat_int(buf, sizeof(buf), targetMeters);
        str_cat(buf, sizeof(buf), "m");
        world_draw_text_at(play, buf, px, py);
    }
}

static void world_draw_hud(PlayState* play) {
    if (!sTargetActive) {
        return;
    }
    if ((!sTargetHere || sTargetIsExit) && (sHudLine[0] != '\0')) {
        // Target is in another area: say where to go.
        world_draw_text(play, sHudLine, 30);
    }
}

RECOMP_HOOK("Attention_Draw") void guide_world_on_attention_draw(Attention* attention, PlayState* play) {
    sDrawPlay = play;
}

RECOMP_HOOK_RETURN("Attention_Draw") void guide_world_after_attention_draw(void) {
    PlayState* play = sDrawPlay;

    sDrawPlay = NULL;
    sDrawCalls++;
    if ((play == NULL) || gWorldHidden || !gGuideSettings.showMarkers || (GET_PLAYER(play) == NULL)) {
        return;
    }
    if (gWorldMarkerCount > 0) {
        world_draw_screen(play);
        sDrawnFrames++;
    }
    world_draw_hud(play);
}
