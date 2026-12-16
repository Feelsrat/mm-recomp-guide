// Hero's Journal, world team: internal interface shared by src/world/*.c only.
#ifndef WORLD_INTERNAL_H
#define WORLD_INTERNAL_H

#include "guide.h"

// ---------------------------------------------------------------------------------------------
// Param macros copied from the decomp actor headers. Those headers include extracted assets
// (gameplay_keep.h etc.) that this repo does not have, so the macros are restated here verbatim.
// ---------------------------------------------------------------------------------------------
// ovl_En_Elforg/z_en_elforg.h
#define WG_STRAY_FAIRY_TYPE(params) ((params) & 0xF)
#define WG_STRAY_FAIRY_GET_FLAG(params) (((params) & 0xFE00) >> 9)
#define WG_STRAY_FAIRY_TYPE_FAIRY_FOUNTAIN 1
#define WG_STRAY_FAIRY_TYPE_CLOCK_TOWN 3
#define WG_STRAY_FAIRY_TYPE_CHEST 6
#define WG_STRAY_FAIRY_TYPE_COLLECTIBLE 7
#define WG_STRAY_FAIRY_TYPE_RETURNING_TO_FOUNTAIN 8
// ovl_En_Sw/z_en_sw.h: ENSW_GETS_3 != 0 is a gold skulltula; ENSW_GETS_3FC is its chest (treasure) flag
#define WG_ENSW_GETS_3(params) (((params) & 3) & 0xFF)
#define WG_ENSW_GETS_3FC(params) ((((params) & 0x3FC) >> 2) & 0xFF)
// ovl_En_Si/z_en_si.h
#define WG_ENSI_GET_CHEST_FLAG(params) (((params) & 0xFC) >> 2)
// ovl_En_Box/z_en_box.h
#define WG_ENBOX_GET_ITEM(params) (((params) >> 5) & 0x7F)
#define WG_ENBOX_GET_CHEST_FLAG(params) ((params) & 0x1F)
// z64actor.h (EnItem00): ENITEM00_GET_7F00 is the collectible flag, low byte the Item00Type
#define WG_ENITEM00_GET_7F00(params) (((params) & 0x7F00) >> 8)

// What kind of flag says a tracked object is collected.
typedef enum WorldFlagType {
    WFLAG_NONE,        // no flag (data-table NPC etc.)
    WFLAG_SWITCH,
    WFLAG_TREASURE,
    WFLAG_COLLECTIBLE,
    WFLAG_CT_FAIRY,    // Clock Town stray fairy: WEEKEVENTREG_08_80
} WorldFlagType;

typedef struct WorldObj {
    Vec3f pos;       // world position (marker anchor is above this)
    s16 actorId;
    s16 params;      // original (spawn) params
    s16 locIndex;    // gGuideLocations index or -1
    s8 room;         // room number, -1 = any
    u8 kind;         // GuideLocKind
    u8 flagType;     // WorldFlagType
    u8 flag;
    u8 isLive;
    u8 pad;
} WorldObj;

#define WORLD_STATIC_MAX 320
#define WORLD_FRAME_MAX 96
#define WORLD_SCENE_LOC_MAX 160

// scan.c
extern WorldObj gWorldStatic[WORLD_STATIC_MAX];
extern s32 gWorldStaticCount;
extern s16 gWorldSceneLocs[WORLD_SCENE_LOC_MAX]; // gGuideLocations indices for the current scene
extern s32 gWorldSceneLocCount;
extern u8 gWorldScanDone;
extern s32 gWorldScanRoomsRead;
extern s32 gWorldScanRoomsNoList;
extern s32 gWorldScanSkipped;
s32 world_scan_room_index(void);
s32 world_scan_room_count(void);
void world_scan_reset(PlayState* play);
void world_scan_step(PlayState* play); // incremental, at most one room file per call
bool world_classify(s16 actorId, s16 params, WorldObj* out); // fills kind/flagType/flag; false if untracked
bool world_flag_collected(PlayState* play, const WorldObj* obj);
bool world_is_fairy_container(s16 id);
bool world_find_live_at(PlayState* play, s16 actorId, const Vec3f* home, Actor** out);
s16 world_live_params(Actor* actor); // spawn params reconstructed for a live actor
bool world_room_loaded(PlayState* play, s32 room);
s32 world_match_location(s16 actorId, s16 params); // index into gGuideLocations or -1
// Where a (actorId, params mask/value) object is: world position, marker anchor above it and its room.
bool world_find_anchor(PlayState* play, s16 actorId, s16 paramsMask, s16 paramsValue, Vec3f* outPos, Vec3f* outAnchor,
                       s8* outRoom);

// route.c: scene graph read from the ROM, loading zones of the current scene
extern s32 gRouteScenesRead;
extern s32 gRouteEdges;
s16 world_route_canon(s16 sceneId);              // cleared/spring/inverted variants -> original scene
void world_route_step(void);                     // builds the scene graph a few scenes per call
bool world_route_ready(void);
s16 world_route_next_hop(s16 from, s16 to);      // next scene on a shortest path, -1 if none
// Loading zone in this scene that leads toward targetScene; outHop = scene it leads to (-2 = way back out).
bool world_route_exit_pos(PlayState* play, s16 targetScene, Vec3f* outPos, s16* outHop);
s16 world_route_target_scene(const char* hint, s16 sceneId); // grottos: the scene the grotto is in

// draw.c / update
typedef struct WorldMarker {
    Vec3f pos;
    u8 kind;     // GuideLocKind, or 0xFF = current target
    u8 isTarget;
    s8 room;
    u8 pad;
} WorldMarker;

extern WorldMarker gWorldMarkers[WORLD_FRAME_MAX];
extern s32 gWorldMarkerCount;
extern u8 gWorldHidden;          // markers hidden this frame (cutscene, textbox, ...)

void world_kind_color(u8 kind, u8 isTarget, u8* r, u8* g, u8* b);

#endif
