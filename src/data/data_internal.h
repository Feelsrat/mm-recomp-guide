// Internal declarations shared by the data team's files (src/data). Not part of the public guide.h interface.
#ifndef GUIDE_DATA_INTERNAL_H
#define GUIDE_DATA_INTERNAL_H

#include "guide.h"

// ---------------------------------------------------------------------------------------------
// CHECK_CUSTOM ids. Values below CUSTOM_LEARN_BASE are computed from the save directly.
// Values from CUSTOM_LEARN_BASE up index gGuideCustomLearn[] (flags read from the room's actor list).
// ---------------------------------------------------------------------------------------------
typedef enum GuideCustomId {
    CUSTOM_NONE,
    CUSTOM_SWORD_RAZOR,        // sword is Razor or Gilded (the Razor Sword reverts to Kokiri on a cycle reset)
    CUSTOM_SWORD_GILDED,       // sword is Gilded
    CUSTOM_SHIELD_MIRROR,      // shield is the Mirror Shield
    CUSTOM_MAGIC,              // playerData.isMagicAcquired
    CUSTOM_DOUBLE_MAGIC,       // playerData.isDoubleMagicAcquired
    CUSTOM_DOUBLE_DEFENSE,     // playerData.doubleDefense
    CUSTOM_WALLET_ADULT,       // UPG_WALLET >= 1
    CUSTOM_WALLET_GIANT,       // UPG_WALLET >= 2
    CUSTOM_QUIVER_40,          // UPG_QUIVER >= 2
    CUSTOM_QUIVER_50,          // UPG_QUIVER >= 3
    CUSTOM_BOMB_BAG_20,        // UPG_BOMB_BAG >= 1
    CUSTOM_BOMB_BAG_30,        // UPG_BOMB_BAG >= 2
    CUSTOM_BOMB_BAG_40,        // UPG_BOMB_BAG >= 3
    CUSTOM_DEED_LAND,          // trade chain reached the Land Title Deed this cycle
    CUSTOM_DEED_SWAMP,         // ... Swamp Title Deed
    CUSTOM_DEED_MOUNTAIN,      // ... Mountain Title Deed
    CUSTOM_DEED_OCEAN,         // ... Ocean Title Deed
    CUSTOM_LETTER_TO_KAFEI,    // holds the Letter to Kafei, or posted it this cycle
    CUSTOM_PENDANT,            // holds the Pendant of Memories, or delivered it this cycle
    CUSTOM_COUNT,
    CUSTOM_LEARN_BASE = 0x100
} GuideCustomId;

// How the flag of a learned check is read from the matching ActorEntry of the current room.
typedef enum GuideLearnKind {
    LEARN_CHEST_COLLECTIBLE, // En_Box holding a Piece of Heart / bottle: collectible flag = spawn rot.x & 0x7F (z_en_box.c)
    LEARN_ITEM00_COLLECTIBLE, // En_Item00: collectible flag = (params & 0x7F00) >> 8 (ENITEM00_GET_7F00, z64actor.h)
    LEARN_TAKARAYA_GORON,    // En_Takaraya: switch flag = ((params >> 8) & 0xFF) + PLAYER_FORM_GORON (z_en_takaraya.c)
} GuideLearnKind;

typedef struct GuideCustomLearn {
    s16 sceneId;
    s16 actorId;
    s16 paramsMask;
    s16 paramsValue;
    u8 kind; // GuideLearnKind
} GuideCustomLearn;

extern const GuideCustomLearn gGuideCustomLearn[];
extern const s32 gGuideCustomLearnCount;

// Derived caps: cap is set when any alternative (all of its caps, zero-terminated list of cap+1) holds.
#define GUIDE_DERIVED_ALTS 8
#define GUIDE_DERIVED_TERMS 12
typedef struct GuideDerivedCap {
    u8 cap;
    u8 alt[GUIDE_DERIVED_ALTS][GUIDE_DERIVED_TERMS];
} GuideDerivedCap;

extern const GuideDerivedCap gGuideDerivedCaps[];
extern const s32 gGuideDerivedCapCount;

// Time windows (time_rules.c). T(day, h, m): minutes since Day 1 06:00; times after midnight belong to the
// night of `day` (Night 1 02:30 = T(1, 2, 30)). The cycle ends at T(4, 6, 0) = 4320.
#define T(day, h, m) ((u16)(((day) - 1) * 1440 + ((((h) * 60 + (m)) + 1440 - 360) % 1440)))
#define T_END 4320
typedef struct GuideTimeWindow {
    u16 start; // be there / start from this time
    u16 end;   // exclusive: too late from this time
} GuideTimeWindow;
typedef struct GuideTimeRule {
    const char* name;     // exact quest step title or location name
    GuideTimeWindow w[3];
    u8 count;
    const char* note;     // why this time, plain words
} GuideTimeRule;
extern const GuideTimeRule gGuideTimeRules[];
extern const s32 gGuideTimeRuleCount;

// Scene names indexed by SCENE_* id.
extern const char* const gGuideSceneNames[];
extern const s32 gGuideSceneNameCount;

#endif
