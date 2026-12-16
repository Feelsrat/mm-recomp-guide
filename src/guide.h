// Shared interface between the parts of Hero's Journal.
//
// Ownership (one owner per file, so parallel work never collides):
//   src/guide.h                 shared interface (this file, change only by agreement)
//   src/data/*.c, tools/data/*  location + quest dataset and logic   ("data" team)
//   src/world/*.c               runtime scene scanning, 3D markers, map icons ("world" team)
//   src/ui/*.c                  tracker panel, pause-menu access, settings ("ui" team)
//   src/main.c                  init + per-frame glue
//
// All game facts must come from the zeldaret/mm decompilation in mm-decomp/ (headers and source),
// or be read from the running game. Nothing is guessed.

#ifndef GUIDE_H
#define GUIDE_H

#define HJ_VERSION "v0.8.3" // keep in sync with mod.toml (checked by the Makefile)

#include "global.h"

// ---------------------------------------------------------------------------------------------
// Capabilities: what the player can currently do. Computed from the live save.
// Requirements are written in terms of these bits.
// ---------------------------------------------------------------------------------------------
typedef enum GuideCap {
    // Forms / transformation masks
    CAP_DEKU, CAP_GORON, CAP_ZORA, CAP_FIERCE_DEITY,
    // Equipment and items
    CAP_SWORD, CAP_GILDED_SWORD, CAP_MIRROR_SHIELD, CAP_BOW, CAP_FIRE_ARROW, CAP_ICE_ARROW, CAP_LIGHT_ARROW,
    CAP_BOMBS, CAP_BOMBCHU, CAP_DEKU_STICK, CAP_DEKU_NUT, CAP_MAGIC_BEANS, CAP_POWDER_KEG, CAP_PICTOGRAPH,
    CAP_LENS, CAP_HOOKSHOT, CAP_GREAT_FAIRY_SWORD, CAP_BOTTLE, CAP_MAGIC, CAP_DOUBLE_MAGIC, CAP_DOUBLE_DEFENSE,
    CAP_ROOM_KEY, CAP_LETTER_TO_KAFEI, CAP_PENDANT, CAP_MOON_TEAR, CAP_LAND_DEED, CAP_SWAMP_DEED,
    CAP_MOUNTAIN_DEED, CAP_OCEAN_DEED, CAP_BOMBERS_NOTEBOOK, CAP_ADULT_WALLET, CAP_GIANT_WALLET,
    CAP_RED_POTION, CAP_BLUE_POTION, CAP_HOT_SPRING_WATER, CAP_ZORA_EGG, CAP_GOLD_DUST, CAP_SEAHORSE,
    CAP_MYSTERY_MILK, CAP_DEKU_PRINCESS, CAP_BIG_POE, CAP_SPRING_WATER, CAP_BUGS, CAP_FISH,
    // Songs
    CAP_SONG_TIME, CAP_SONG_HEALING, CAP_SONG_EPONA, CAP_SONG_SOARING, CAP_SONG_STORMS, CAP_SONATA,
    CAP_LULLABY, CAP_BOSSA_NOVA, CAP_ELEGY, CAP_OATH,
    // Non-transformation masks that open up checks
    CAP_MASK_BUNNY, CAP_MASK_BLAST, CAP_MASK_STONE, CAP_MASK_GREAT_FAIRY, CAP_MASK_KEATON, CAP_MASK_BREMEN,
    CAP_MASK_DON_GERO, CAP_MASK_SCENTS, CAP_MASK_ROMANI, CAP_MASK_CIRCUS_LEADER, CAP_MASK_KAFEI,
    CAP_MASK_COUPLE, CAP_MASK_TRUTH, CAP_MASK_KAMARO, CAP_MASK_GIBDO, CAP_MASK_GARO, CAP_MASK_CAPTAIN,
    CAP_MASK_GIANT, CAP_MASK_POSTMAN, CAP_MASK_ALL_NIGHT,
    // World state / progress milestones
    CAP_WOODFALL_CLEARED, CAP_SNOWHEAD_CLEARED, CAP_GREAT_BAY_CLEARED, CAP_STONE_TOWER_CLEARED,
    CAP_IKANA_CANYON_ACCESS, CAP_STONE_TOWER_INVERTED_ACCESS,
    // ---- added by the data team (appended; earlier values unchanged) ----
    // Boss remains (permanent quest items).
    CAP_REMAINS_ODOLWA, CAP_REMAINS_GOHT, CAP_REMAINS_GYORG, CAP_REMAINS_TWINMOLD,
    // Derived access milestones (computed from other caps using the logic source, see docs/DATA_SOURCES.md).
    CAP_GREAT_BAY_TEMPLE_ACCESS, CAP_STONE_TOWER_TEMPLE_ACCESS, CAP_MOON_ACCESS,
    // All 20 non-transformation masks (needed for the Fierce Deity's Mask).
    CAP_ALL_MASKS,
    CAP_COUNT
} GuideCap;

typedef struct GuideCaps {
    u32 bits[(CAP_COUNT + 31) / 32];
} GuideCaps;

#define GUIDE_CAP_HAS(caps, cap) (((caps)->bits[(cap) >> 5] >> ((cap) & 31)) & 1)
#define GUIDE_CAP_SET(caps, cap) ((caps)->bits[(cap) >> 5] |= (1u << ((cap) & 31)))

// A requirement is "any of up to GUIDE_REQ_ALTS alternatives, each alternative is all of its caps".
// An alternative is a zero-terminated list of (cap + 1) values, so 0 ends the list.
#define GUIDE_REQ_ALTS 3
#define GUIDE_REQ_TERMS 6
typedef struct GuideReq {
    u8 alt[GUIDE_REQ_ALTS][GUIDE_REQ_TERMS]; // all zero = no requirement (always reachable)
} GuideReq;
#define R(cap) ((cap) + 1)

// ---------------------------------------------------------------------------------------------
// Locations: every collectible check the guide tracks.
// ---------------------------------------------------------------------------------------------
typedef enum GuideLocKind {
    LOC_MASK, LOC_HEART_PIECE, LOC_HEART_CONTAINER, LOC_STRAY_FAIRY, LOC_GOLD_SKULLTULA, LOC_SONG,
    LOC_MAJOR_ITEM, LOC_BOTTLE, LOC_UPGRADE, LOC_CHEST, LOC_OTHER,
    LOC_KIND_COUNT
} GuideLocKind;

// How to tell if a location has been collected, read from the save (and the live scene for the
// current scene, since the game keeps current-scene flags in play->actorCtx.sceneFlags until exit).
typedef enum GuideCheckType {
    CHECK_NONE,          // not trackable from the save, shown without a tick
    CHECK_WEEKEVENTREG,  // flag = packed WEEKEVENTREG_* value from z64save.h
    CHECK_SCENE_CHEST,   // scene + flag = chest flag index
    CHECK_SCENE_COLLECT, // scene + flag = collectible flag index
    CHECK_SCENE_SWITCH,  // scene + flag = switch flag index (0..63)
    CHECK_INV_SLOT,      // flag = SLOT_* index, collected when not ITEM_NONE
    CHECK_QUEST_ITEM,    // flag = QUEST_* index
    CHECK_STRAY_FAIRY,   // flag = dungeon index 0..3; collected count compared against `count`
    CHECK_SKULL_COUNT,   // flag = 0 swamp / 1 ocean; uses the skulltula counters
    CHECK_CUSTOM,        // flag = id passed to guide_custom_collected()
} GuideCheckType;

typedef struct GuideLocation {
    const char* name;      // "Deku Mask", "Piece of Heart: Clock Town Bank (1000 rupees)"
    const char* area;      // human-readable area, used for grouping ("South Clock Town")
    const char* hint;      // one or two sentences: how to get it, when (day/time), what to bring
    u8 kind;               // GuideLocKind
    u8 checkType;          // GuideCheckType
    s16 sceneId;           // SCENE_* where it is obtained, -1 if not tied to one scene
    u16 flag;              // meaning depends on checkType
    u8 count;              // extra value for CHECK_STRAY_FAIRY etc.
    u8 persistsCycle;      // 1 if still collected after Song of Time, 0 if it resets
    s16 actorId;           // ACTOR_* that holds/gives it, -1 if none; used to find its position at runtime
    s16 actorParamsMask;   // params & mask == actorParamsValue identifies the exact actor (mask 0 = any)
    s16 actorParamsValue;
    GuideReq req;          // what you need to get it
} GuideLocation;

extern const GuideLocation gGuideLocations[];
extern const s32 gGuideLocationCount;

// ---------------------------------------------------------------------------------------------
// Quests: ordered main quest plus side quests (Bombers' Notebook, Anju & Kafei, ...).
// ---------------------------------------------------------------------------------------------
typedef struct GuideQuestStep {
    const char* title;     // "Get your Ocarina back from Skull Kid"
    const char* detail;    // what to do, in plain language
    s16 sceneId;           // where to go, -1 if anywhere
    s16 actorId;           // who/what to go to, -1 if none (resolved at runtime for markers)
    s16 actorParamsMask;
    s16 actorParamsValue;
    u8 doneCheckType;      // GuideCheckType used to decide the step is done
    u16 doneFlag;
    GuideReq req;          // what you need before this step can be done
} GuideQuestStep;

typedef struct GuideQuest {
    const char* name;      // "Main quest", "Anju and Kafei", ...
    const GuideQuestStep* steps;
    s32 stepCount;
} GuideQuest;

extern const GuideQuest gGuideQuests[];
extern const s32 gGuideQuestCount;

// ---- data team API (src/data) ----
void guide_compute_caps(PlayState* play, GuideCaps* out);              // from live save
bool guide_req_met(const GuideReq* req, const GuideCaps* caps);
bool guide_location_collected(PlayState* play, const GuideLocation* loc);
bool guide_step_done(PlayState* play, const GuideQuestStep* step);
// The part of a story step to do next, read from the live save (e.g. "Scoop hot spring water" before
// "Learn the Goron Lullaby"). False if the step has no sub-steps or the step itself is next.
typedef struct GuideSubStep {
    const char* title;
    const char* detail;
    s16 sceneId;
    s16 actorId;
    s16 pmask;
    s16 pval;
} GuideSubStep;
bool guide_step_substep(PlayState* play, const GuideQuestStep* step, GuideSubStep* out);
// Opening hours of places behind scheduled doors, from the EnDoor schedules: 0 = no schedule, 1 = open, 2 = closed.
s32 guide_place_hours(s16 sceneId, char* buf, s32 size, bool shortForm);
s32 guide_quest_current_step(PlayState* play, const GuideQuest* quest); // first not-done step, stepCount if finished
// Region gates on top of the per-location logic (icicles, fences, boulder, ...): src/data/guide_data.c.
bool guide_scene_open(s16 sceneId, const GuideCaps* caps);
s32 guide_scene_missing(s16 sceneId, const GuideCaps* caps, s16* out, s32 max);
const char* guide_scene_access_tip(s16 sceneId, const GuideCaps* caps);
const char* guide_scene_how_to_enter(s16 sceneId, const GuideCaps* caps); // tip until you have been there
bool guide_location_reachable(const GuideLocation* loc, const GuideCaps* caps); // region gate + requirements
bool guide_step_reachable(const GuideQuestStep* step, const GuideCaps* caps);
const char* guide_scene_name(s16 sceneId);                              // human name for a scene
// Time advice for a time-gated quest step title or location name (src/data/time_advice.c).
// Returns 0 = not time-gated, 1 = right time now, 2 = wait / play Double Time / Inverted Time, 3 = too late.
s32 guide_time_advice(const char* name, char* buf, s32 size, bool shortForm);
bool guide_custom_collected(PlayState* play, u16 id);

// ---------------------------------------------------------------------------------------------
// Tracking target: what the player chose to work on now. Set by the UI, used by markers.
// ---------------------------------------------------------------------------------------------
typedef enum GuideTargetType { TARGET_NONE, TARGET_LOCATION, TARGET_QUEST, TARGET_WORLD_OBJ } GuideTargetType;
// TARGET_WORLD_OBJ: index is an object found by the room scan in the current scene (see guide_world_list).
typedef struct GuideTarget {
    u8 type;    // GuideTargetType
    s16 index;  // location index, or quest index (current step is used)
} GuideTarget;
extern GuideTarget gGuideTarget;

// Settings (owned by ui team, saved via mod config where possible)
typedef struct GuideSettings {
    u8 showMarkers;        // 3D markers on/off
    u8 showNearby;         // markers on nearby uncollected locations, not just the target
    u8 reachableOnly;      // only show locations reachable now
    u8 showMapIcons;       // minimap icons
    u8 kindFilter[LOC_KIND_COUNT]; // per-kind visibility for markers
} GuideSettings;
extern GuideSettings gGuideSettings;

// ---- world team API (src/world) ----
void guide_world_init(void);
void guide_world_on_scene_start(PlayState* play);  // scan the loaded scene and rooms for tracked actors
void guide_world_update(PlayState* play);          // per frame
// Resolve where a location/step is in the current scene. Returns false if not in this scene or not found.
bool guide_world_find_actor_pos(PlayState* play, s16 actorId, s16 paramsMask, s16 paramsValue, Vec3f* outPos);

// ---- ui team API (src/ui) ----
void guide_ui_init(void);
void guide_ui_update(PlayState* play);             // per frame: input combos, pause-menu integration
void guide_ui_toggle(PlayState* play);

// ---- world team additions ----
// Short status of the current target for the UI: "<name> - 35m", "<name> - go to <scene>",
// "<name> - in this area", "<name>: done", "<quest>: complete", or "" when there is no target.
// Returns a static buffer updated by guide_world_update; never NULL.
const char* guide_world_target_status(PlayState* play);


// ---- objects found in the current scene by the room scan ("This area" tab) ----
typedef struct GuideWorldItem {
    u8 kind;        // GuideLocKind
    u8 collected;
    s8 room;
    s16 index;      // pass to ui_set_target(TARGET_WORLD_OBJ, index)
    s16 meters;     // distance from Link
    s16 dyMeters;   // height difference (positive = above Link)
    const char* where; // "in a pot", "in a bubble", "inside an enemy", ...
} GuideWorldItem;
// Fills up to max items: missing ones first, nearest first. Returns how many were written.
s32 guide_world_list(PlayState* play, GuideWorldItem* out, s32 max);
// Counts every object of a kind found in this scene, and how many are collected.
void guide_world_count(PlayState* play, u8 kind, s32* total, s32* collected);
bool guide_world_scan_done(void);
const char* guide_world_obj_name(s16 index); // "Stray fairy, in a pot"

// Capability that collecting this location gives (GuideCap), or -1 if none maps cleanly.
s32 guide_location_grants_cap(const GuideLocation* loc);

// ---- diagnostics (test builds) ----
extern u8 gGuideDebug;                                   // show the diagnostics line and a test marker
const char* guide_world_debug_text(PlayState* play);     // one-line world status, never NULL

#endif
