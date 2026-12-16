// Hero's Journal, data team runtime: capabilities, requirement evaluation, collected/done checks, scene names.
//
// Every save field and macro used here is from the zeldaret/mm decompilation (see docs/DATA_SOURCES.md):
//   include/z64save.h     SaveContext / SaveInfo layout, CHECK_WEEKEVENTREG, CHECK_QUEST_ITEM, GET_CUR_EQUIP_VALUE,
//                         GET_CUR_UPG_VALUE, WEEKEVENTREG_* flags
//   include/z64item.h     SLOT_*, ITEM_*, QUEST_*, EQUIP_*, UPG_*
//   include/z64actor.h    ActorContextSceneFlags (play->actorCtx.sceneFlags), ENITEM00_GET_7F00
//   src/code/z_play.c     Play_GetOriginalSceneId, Play_SaveCycleSceneFlags (where scene flags live between scenes)
//   src/code/z_actor.c    Flags_Get*, Actor_InitContext, Actor_SpawnEntry (ActorEntry rotation decoding)
#include "global.h"
#include "data_internal.h"

#define SAVE_INFO (gSaveContext.save.saveInfo)
#define INV_ITEM(slot) (SAVE_INFO.inventory.items[(slot)])

// ---------------------------------------------------------------------------------------------
// Capabilities
// ---------------------------------------------------------------------------------------------

static bool guide_bottle_holds(u8 item) {
    s32 slot;

    for (slot = SLOT_BOTTLE_1; slot <= SLOT_BOTTLE_6; slot++) {
        if (INV_ITEM(slot) == item) {
            return true;
        }
    }
    return false;
}

static bool guide_alt_holds(const u8* terms, s32 count, const GuideCaps* caps) {
    s32 i;

    for (i = 0; i < count; i++) {
        if (terms[i] == 0) {
            break;
        }
        if (!GUIDE_CAP_HAS(caps, terms[i] - 1)) {
            return false;
        }
    }
    return true;
}

typedef struct {
    u8 cap;
    u8 slot;
    u8 item;
} GuideSlotCap;

// Items whose cap simply means "this inventory slot holds this item". (SLOT_* / ITEM_* from z64item.h)
static const GuideSlotCap sSlotCaps[] = {
    { CAP_DEKU, SLOT_MASK_DEKU, ITEM_MASK_DEKU },
    { CAP_GORON, SLOT_MASK_GORON, ITEM_MASK_GORON },
    { CAP_ZORA, SLOT_MASK_ZORA, ITEM_MASK_ZORA },
    { CAP_FIERCE_DEITY, SLOT_MASK_FIERCE_DEITY, ITEM_MASK_FIERCE_DEITY },
    { CAP_BOW, SLOT_BOW, ITEM_BOW },
    { CAP_FIRE_ARROW, SLOT_ARROW_FIRE, ITEM_ARROW_FIRE },
    { CAP_ICE_ARROW, SLOT_ARROW_ICE, ITEM_ARROW_ICE },
    { CAP_LIGHT_ARROW, SLOT_ARROW_LIGHT, ITEM_ARROW_LIGHT },
    { CAP_BOMBCHU, SLOT_BOMBCHU, ITEM_BOMBCHU },
    { CAP_DEKU_STICK, SLOT_DEKU_STICK, ITEM_DEKU_STICK },
    { CAP_DEKU_NUT, SLOT_DEKU_NUT, ITEM_DEKU_NUT },
    { CAP_MAGIC_BEANS, SLOT_MAGIC_BEANS, ITEM_MAGIC_BEANS },
    { CAP_POWDER_KEG, SLOT_POWDER_KEG, ITEM_POWDER_KEG },
    { CAP_PICTOGRAPH, SLOT_PICTOGRAPH_BOX, ITEM_PICTOGRAPH_BOX },
    { CAP_LENS, SLOT_LENS_OF_TRUTH, ITEM_LENS_OF_TRUTH },
    { CAP_HOOKSHOT, SLOT_HOOKSHOT, ITEM_HOOKSHOT },
    { CAP_GREAT_FAIRY_SWORD, SLOT_SWORD_GREAT_FAIRY, ITEM_SWORD_GREAT_FAIRY },
    // Trade items (gItemSlots in src/code/z_inventory.c puts each of these in the slot used here)
    { CAP_ROOM_KEY, SLOT_TRADE_KEY_MAMA, ITEM_ROOM_KEY },
    { CAP_LETTER_TO_KAFEI, SLOT_TRADE_COUPLE, ITEM_LETTER_TO_KAFEI },
    { CAP_PENDANT, SLOT_TRADE_COUPLE, ITEM_PENDANT_OF_MEMORIES },
    { CAP_MOON_TEAR, SLOT_TRADE_DEED, ITEM_MOONS_TEAR },
    { CAP_LAND_DEED, SLOT_TRADE_DEED, ITEM_DEED_LAND },
    { CAP_SWAMP_DEED, SLOT_TRADE_DEED, ITEM_DEED_SWAMP },
    { CAP_MOUNTAIN_DEED, SLOT_TRADE_DEED, ITEM_DEED_MOUNTAIN },
    { CAP_OCEAN_DEED, SLOT_TRADE_DEED, ITEM_DEED_OCEAN },
    // Masks
    { CAP_MASK_BUNNY, SLOT_MASK_BUNNY, ITEM_MASK_BUNNY },
    { CAP_MASK_BLAST, SLOT_MASK_BLAST, ITEM_MASK_BLAST },
    { CAP_MASK_STONE, SLOT_MASK_STONE, ITEM_MASK_STONE },
    { CAP_MASK_GREAT_FAIRY, SLOT_MASK_GREAT_FAIRY, ITEM_MASK_GREAT_FAIRY },
    { CAP_MASK_KEATON, SLOT_MASK_KEATON, ITEM_MASK_KEATON },
    { CAP_MASK_BREMEN, SLOT_MASK_BREMEN, ITEM_MASK_BREMEN },
    { CAP_MASK_DON_GERO, SLOT_MASK_DON_GERO, ITEM_MASK_DON_GERO },
    { CAP_MASK_SCENTS, SLOT_MASK_SCENTS, ITEM_MASK_SCENTS },
    { CAP_MASK_ROMANI, SLOT_MASK_ROMANI, ITEM_MASK_ROMANI },
    { CAP_MASK_CIRCUS_LEADER, SLOT_MASK_CIRCUS_LEADER, ITEM_MASK_CIRCUS_LEADER },
    { CAP_MASK_KAFEI, SLOT_MASK_KAFEIS_MASK, ITEM_MASK_KAFEIS_MASK },
    { CAP_MASK_COUPLE, SLOT_MASK_COUPLE, ITEM_MASK_COUPLE },
    { CAP_MASK_TRUTH, SLOT_MASK_TRUTH, ITEM_MASK_TRUTH },
    { CAP_MASK_KAMARO, SLOT_MASK_KAMARO, ITEM_MASK_KAMARO },
    { CAP_MASK_GIBDO, SLOT_MASK_GIBDO, ITEM_MASK_GIBDO },
    { CAP_MASK_GARO, SLOT_MASK_GARO, ITEM_MASK_GARO },
    { CAP_MASK_CAPTAIN, SLOT_MASK_CAPTAIN, ITEM_MASK_CAPTAIN },
    { CAP_MASK_GIANT, SLOT_MASK_GIANT, ITEM_MASK_GIANT },
    { CAP_MASK_POSTMAN, SLOT_MASK_POSTMAN, ITEM_MASK_POSTMAN },
    { CAP_MASK_ALL_NIGHT, SLOT_MASK_ALL_NIGHT, ITEM_MASK_ALL_NIGHT },
};

typedef struct {
    u8 cap;
    u8 item;
} GuideBottleCap;

// Bottle contents (ITEM_* values stored in SLOT_BOTTLE_1..6). CAP_MYSTERY_MILK is intentionally not computed:
// the decomp names no item "Mystery Milk", so we cannot say which ITEM_* value it is.
static const GuideBottleCap sBottleCaps[] = {
    { CAP_RED_POTION, ITEM_POTION_RED },       { CAP_BLUE_POTION, ITEM_POTION_BLUE },
    { CAP_HOT_SPRING_WATER, ITEM_HOT_SPRING_WATER }, { CAP_ZORA_EGG, ITEM_ZORA_EGG },
    { CAP_GOLD_DUST, ITEM_GOLD_DUST },         { CAP_SEAHORSE, ITEM_SEAHORSE },
    { CAP_DEKU_PRINCESS, ITEM_DEKU_PRINCESS }, { CAP_BIG_POE, ITEM_BIG_POE },
    { CAP_SPRING_WATER, ITEM_SPRING_WATER },   { CAP_BUGS, ITEM_BUG },
    { CAP_FISH, ITEM_FISH },
};

typedef struct {
    u8 cap;
    u8 quest;
} GuideQuestCap;

static const GuideQuestCap sQuestCaps[] = {
    { CAP_SONG_TIME, QUEST_SONG_TIME },       { CAP_SONG_HEALING, QUEST_SONG_HEALING },
    { CAP_SONG_EPONA, QUEST_SONG_EPONA },     { CAP_SONG_SOARING, QUEST_SONG_SOARING },
    { CAP_SONG_STORMS, QUEST_SONG_STORMS },   { CAP_SONATA, QUEST_SONG_SONATA },
    { CAP_LULLABY, QUEST_SONG_LULLABY },      { CAP_BOSSA_NOVA, QUEST_SONG_BOSSA_NOVA },
    { CAP_ELEGY, QUEST_SONG_ELEGY },          { CAP_OATH, QUEST_SONG_OATH },
    { CAP_BOMBERS_NOTEBOOK, QUEST_BOMBERS_NOTEBOOK },
    { CAP_REMAINS_ODOLWA, QUEST_REMAINS_ODOLWA }, { CAP_REMAINS_GOHT, QUEST_REMAINS_GOHT },
    { CAP_REMAINS_GYORG, QUEST_REMAINS_GYORG }, { CAP_REMAINS_TWINMOLD, QUEST_REMAINS_TWINMOLD },
};

typedef struct {
    u8 cap;
    u16 flag;
} GuideFlagCap;

// Per-cycle milestones. Set sites: Dm_Char01 (Woodfall), Dm_Char06 / Door_Warp1 (Snowhead),
// Door_Warp1 / z_demo.c (Great Bay, Stone Tower). None of these are in sPersistentCycleWeekEventRegs, so they
// reset with the Song of Time, just like the regions they describe.
static const GuideFlagCap sFlagCaps[] = {
    { CAP_WOODFALL_CLEARED, WEEKEVENTREG_CLEARED_WOODFALL_TEMPLE },
    { CAP_SNOWHEAD_CLEARED, WEEKEVENTREG_CLEARED_SNOWHEAD_TEMPLE },
    { CAP_GREAT_BAY_CLEARED, WEEKEVENTREG_CLEARED_GREAT_BAY_TEMPLE },
    { CAP_STONE_TOWER_CLEARED, WEEKEVENTREG_CLEARED_STONE_TOWER_TEMPLE },
};

void guide_compute_caps(PlayState* play, GuideCaps* out) {
    u32 i;
    s32 pass;
    s32 masks;

    bzero(out, sizeof(*out));

    for (i = 0; i < ARRAY_COUNT(sSlotCaps); i++) {
        if (INV_ITEM(sSlotCaps[i].slot) == sSlotCaps[i].item) {
            GUIDE_CAP_SET(out, sSlotCaps[i].cap);
        }
    }
    for (i = 0; i < ARRAY_COUNT(sBottleCaps); i++) {
        if (guide_bottle_holds(sBottleCaps[i].item)) {
            GUIDE_CAP_SET(out, sBottleCaps[i].cap);
        }
    }
    for (i = 0; i < ARRAY_COUNT(sQuestCaps); i++) {
        if (CHECK_QUEST_ITEM(sQuestCaps[i].quest)) {
            GUIDE_CAP_SET(out, sQuestCaps[i].cap);
        }
    }
    for (i = 0; i < ARRAY_COUNT(sFlagCaps); i++) {
        if (CHECK_WEEKEVENTREG(sFlagCaps[i].flag)) {
            GUIDE_CAP_SET(out, sFlagCaps[i].cap);
        }
    }

    for (i = SLOT_BOTTLE_1; i <= SLOT_BOTTLE_6; i++) {
        if (INV_ITEM(i) != ITEM_NONE) {
            GUIDE_CAP_SET(out, CAP_BOTTLE);
        }
    }

    // Equipment (EQUIP_TYPE_* / EQUIP_VALUE_* from z64item.h). GET_CUR_EQUIP_VALUE reads the saved equipment,
    // which also covers the sword while Link is transformed.
    if (GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) >= EQUIP_VALUE_SWORD_KOKIRI) {
        GUIDE_CAP_SET(out, CAP_SWORD);
    }
    if (GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) == EQUIP_VALUE_SWORD_GILDED) {
        GUIDE_CAP_SET(out, CAP_GILDED_SWORD);
    }
    if (GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD) == EQUIP_VALUE_SHIELD_MIRROR) {
        GUIDE_CAP_SET(out, CAP_MIRROR_SHIELD);
    }

    // Upgrades (UPG_* from z64item.h): bomb bag level 1+ means Link can carry bombs.
    if (GET_CUR_UPG_VALUE(UPG_BOMB_BAG) >= 1) {
        GUIDE_CAP_SET(out, CAP_BOMBS);
    }
    if (GET_CUR_UPG_VALUE(UPG_WALLET) >= 1) {
        GUIDE_CAP_SET(out, CAP_ADULT_WALLET);
    }
    if (GET_CUR_UPG_VALUE(UPG_WALLET) >= 2) {
        GUIDE_CAP_SET(out, CAP_GIANT_WALLET);
    }

    // Magic and defense (SavePlayerData fields)
    if (SAVE_INFO.playerData.isMagicAcquired || SAVE_INFO.playerData.isDoubleMagicAcquired) {
        GUIDE_CAP_SET(out, CAP_MAGIC);
    }
    if (SAVE_INFO.playerData.isDoubleMagicAcquired) {
        GUIDE_CAP_SET(out, CAP_DOUBLE_MAGIC);
    }
    if (SAVE_INFO.playerData.doubleDefense) {
        GUIDE_CAP_SET(out, CAP_DOUBLE_DEFENSE);
    }

    // All 20 masks that are not transformation masks (slots SLOT_MASK_POSTMAN..SLOT_MASK_FIERCE_DEITY).
    masks = 0;
    for (i = SLOT_MASK_POSTMAN; i <= SLOT_MASK_FIERCE_DEITY; i++) {
        if ((i == SLOT_MASK_DEKU) || (i == SLOT_MASK_GORON) || (i == SLOT_MASK_ZORA) || (i == SLOT_MASK_FIERCE_DEITY)) {
            continue;
        }
        if (INV_ITEM(i) != ITEM_NONE) {
            masks++;
        }
    }
    if (masks == 20) {
        GUIDE_CAP_SET(out, CAP_ALL_MASKS);
    }

    // Derived caps may depend on each other (e.g. Stone Tower needs Ikana Canyon access): settle in a few passes.
    for (pass = 0; pass < 4; pass++) {
        s32 changed = false;
        s32 d;

        for (d = 0; d < gGuideDerivedCapCount; d++) {
            const GuideDerivedCap* dc = &gGuideDerivedCaps[d];
            s32 a;

            if (GUIDE_CAP_HAS(out, dc->cap)) {
                continue;
            }
            for (a = 0; a < GUIDE_DERIVED_ALTS; a++) {
                if (dc->alt[a][0] == 0) {
                    break;
                }
                if (guide_alt_holds(dc->alt[a], GUIDE_DERIVED_TERMS, out)) {
                    GUIDE_CAP_SET(out, dc->cap);
                    changed = true;
                    break;
                }
            }
        }
        if (!changed) {
            break;
        }
    }
}

// DNF: no alternatives at all (all zero) = no requirement. Otherwise any alternative whose caps are all present.
bool guide_req_met(const GuideReq* req, const GuideCaps* caps) {
    s32 a;
    bool any = false;

    for (a = 0; a < GUIDE_REQ_ALTS; a++) {
        if (req->alt[a][0] == 0) {
            continue;
        }
        any = true;
        if (guide_alt_holds(req->alt[a], GUIDE_REQ_TERMS, caps)) {
            return true;
        }
    }
    return !any;
}

// ---------------------------------------------------------------------------------------------
// Scene flags. The current scene's flags live in play->actorCtx.sceneFlags; every other scene's in
// gSaveContext.cycleSceneFlags[Play_GetOriginalSceneId(id)] (copied there by Play_SaveCycleSceneFlags on exit).
// saveInfo.permanentSceneFlags is only a copy written when the game is saved, so it is not used here.
// ---------------------------------------------------------------------------------------------

typedef enum { SFLAG_CHEST, SFLAG_COLLECT, SFLAG_SWITCH } GuideSceneFlagType;

// Same mapping as Play_GetOriginalSceneId (src/code/z_play.c).
static s16 guide_original_scene(s16 sceneId) {
    switch (sceneId) {
        case SCENE_INISIE_R:
            return SCENE_INISIE_N;
        case SCENE_20SICHITAI2:
            return SCENE_20SICHITAI;
        case SCENE_10YUKIYAMANOMURA2:
            return SCENE_10YUKIYAMANOMURA;
        case SCENE_11GORONNOSATO2:
            return SCENE_11GORONNOSATO;
        case SCENE_17SETUGEN2:
            return SCENE_17SETUGEN;
        case SCENE_F41:
            return SCENE_F40;
        default:
            return sceneId;
    }
}

static bool guide_in_scene(PlayState* play, s16 sceneId) {
    return (play != NULL) && (guide_original_scene(play->sceneId) == guide_original_scene(sceneId));
}

static bool guide_scene_flag(PlayState* play, s16 sceneId, s32 type, s32 flag) {
    s16 orig;

    if ((sceneId < 0) || (sceneId >= SCENE_MAX) || (flag < 0)) {
        return false;
    }

    // Inverted Stone Tower Temple shares everything with Stone Tower Temple except collectibles (Play_SaveCycleSceneFlags).
    if (guide_in_scene(play, sceneId) &&
        !((type == SFLAG_COLLECT) && ((play->sceneId == SCENE_INISIE_R) != (sceneId == SCENE_INISIE_R)))) {
        ActorContextSceneFlags* sf = &play->actorCtx.sceneFlags;

        switch (type) {
            case SFLAG_CHEST:
                return (flag < 32) && ((sf->chest >> flag) & 1);
            case SFLAG_COLLECT:
                return (flag < 0x80) && ((sf->collectible[flag >> 5] >> (flag & 0x1F)) & 1);
            default:
                return (flag < 0x80) && ((sf->switches[flag >> 5] >> (flag & 0x1F)) & 1);
        }
    }

    // Only the first 32 collectible flags and 64 switch flags are kept outside the current scene.
    orig = guide_original_scene(sceneId);
    switch (type) {
        case SFLAG_CHEST:
            return (flag < 32) && ((gSaveContext.cycleSceneFlags[orig].chest >> flag) & 1);
        case SFLAG_COLLECT:
            if (sceneId == SCENE_INISIE_R) { // Inverted Stone Tower Temple keeps its own collectibles
                orig = SCENE_INISIE_R;
            }
            return (flag < 32) && ((gSaveContext.cycleSceneFlags[orig].collectible >> flag) & 1);
        default:
            if (flag < 32) {
                return (gSaveContext.cycleSceneFlags[orig].switch0 >> flag) & 1;
            }
            return (flag < 64) && ((gSaveContext.cycleSceneFlags[orig].switch1 >> (flag - 32)) & 1);
    }
}

// ---------------------------------------------------------------------------------------------
// Learned flags: for chests and freestanding items the flag index is part of the scene data (not in the decomp).
// While the player is in the room that holds the item, we read it from the room's ActorEntry list, decoded the
// same way the game does, and remember it for this session.
// ---------------------------------------------------------------------------------------------

#define GUIDE_LEARN_MAX 64
static s16 sLearnedFlag[GUIDE_LEARN_MAX]; // 0 = unknown, otherwise flag + 1
static u8 sLearnedType[GUIDE_LEARN_MAX];

static bool guide_entry_matches(const ActorEntry* entry, const GuideCustomLearn* learn) {
    if ((entry->id & 0x1FFF) != learn->actorId) {
        return false;
    }
    return (entry->params & learn->paramsMask) == (learn->paramsValue & learn->paramsMask);
}

// Same decoding as Actor_SpawnEntry (src/code/z_actor.c) for the X rotation.
static s16 guide_entry_rot_x(const ActorEntry* entry) {
    s16 rotX = (entry->rot.x >> 7) & 0x1FF;

    if (!(entry->id & 0x4000)) {
        rotX = DEG_TO_BINANG(rotX);
    } else if (rotX > 180) {
        rotX -= 360;
    }
    return rotX;
}

static void guide_learn_from_room(PlayState* play, s32 index) {
    const GuideCustomLearn* learn = &gGuideCustomLearn[index];
    s32 count;
    s32 i;

    if ((play == NULL) || (play->setupActorList == NULL) || !guide_in_scene(play, learn->sceneId)) {
        return;
    }

    // numSetupActors is negated once the room's actors have been spawned (Actor_SpawnSetupActors).
    count = play->numSetupActors;
    if (count < 0) {
        count = -count;
    }

    for (i = 0; i < count; i++) {
        const ActorEntry* entry = &play->setupActorList[i];

        if (!guide_entry_matches(entry, learn)) {
            continue;
        }
        switch (learn->kind) {
            case LEARN_CHEST_COLLECTIBLE: {
                // z_en_box.c EnBox_Init: collectableFlag = rot.x & 0x7F, or 0 when rot.x == 180. Opening a chest
                // holding GI_HEART_PIECE / GI_BOTTLE sets that collectible flag, and the chest checks it to give a
                // recovery heart instead the next time.
                s16 rotX = guide_entry_rot_x(entry);

                sLearnedFlag[index] = ((rotX == 180) ? 0 : (rotX & 0x7F)) + 1;
                sLearnedType[index] = SFLAG_COLLECT;
                break;
            }
            case LEARN_ITEM00_COLLECTIBLE:
                sLearnedFlag[index] = ((entry->params & 0x7F00) >> 8) + 1;
                sLearnedType[index] = SFLAG_COLLECT;
                break;
            case LEARN_TAKARAYA_GORON:
                sLearnedFlag[index] = (((entry->params >> 8) & 0xFF) + PLAYER_FORM_GORON) + 1;
                sLearnedType[index] = SFLAG_SWITCH;
                break;
            default:
                break;
        }
        return;
    }
}

static bool guide_learned_collected(PlayState* play, s32 index) {
    const GuideCustomLearn* learn;

    if ((index < 0) || (index >= gGuideCustomLearnCount) || (index >= GUIDE_LEARN_MAX)) {
        return false;
    }
    learn = &gGuideCustomLearn[index];
    if (sLearnedFlag[index] == 0) {
        guide_learn_from_room(play, index);
    }
    if (sLearnedFlag[index] == 0) {
        return false; // not seen yet this session: shown as not collected
    }
    return guide_scene_flag(play, learn->sceneId, sLearnedType[index], sLearnedFlag[index] - 1);
}

bool guide_custom_collected(PlayState* play, u16 id) {
    u8 deed = INV_ITEM(SLOT_TRADE_DEED);

    if (id >= CUSTOM_LEARN_BASE) {
        return guide_learned_collected(play, id - CUSTOM_LEARN_BASE);
    }

    switch (id) {
        case CUSTOM_SWORD_RAZOR:
            return GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) >= EQUIP_VALUE_SWORD_RAZOR;
        case CUSTOM_SWORD_GILDED:
            return GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) == EQUIP_VALUE_SWORD_GILDED;
        case CUSTOM_SHIELD_MIRROR:
            return GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD) == EQUIP_VALUE_SHIELD_MIRROR;
        case CUSTOM_MAGIC:
            return SAVE_INFO.playerData.isMagicAcquired;
        case CUSTOM_DOUBLE_MAGIC:
            return SAVE_INFO.playerData.isDoubleMagicAcquired;
        case CUSTOM_DOUBLE_DEFENSE:
            return SAVE_INFO.playerData.doubleDefense != 0;
        case CUSTOM_WALLET_ADULT:
            return GET_CUR_UPG_VALUE(UPG_WALLET) >= 1;
        case CUSTOM_WALLET_GIANT:
            return GET_CUR_UPG_VALUE(UPG_WALLET) >= 2;
        case CUSTOM_QUIVER_40:
            return GET_CUR_UPG_VALUE(UPG_QUIVER) >= 2;
        case CUSTOM_QUIVER_50:
            return GET_CUR_UPG_VALUE(UPG_QUIVER) >= 3;
        case CUSTOM_BOMB_BAG_20:
            return GET_CUR_UPG_VALUE(UPG_BOMB_BAG) >= 1;
        case CUSTOM_BOMB_BAG_30:
            return GET_CUR_UPG_VALUE(UPG_BOMB_BAG) >= 2;
        case CUSTOM_BOMB_BAG_40:
            return GET_CUR_UPG_VALUE(UPG_BOMB_BAG) >= 3;
        // Trade chain: ITEM_MOONS_TEAR..ITEM_DEED_OCEAN are consecutive (z64item.h) and share SLOT_TRADE_DEED.
        // An empty slot after picking up the Moon's Tear (WEEKEVENTREG_74_40, set in z_obj_moon_stone.c) means the
        // Ocean Title Deed was already traded away this cycle.
        case CUSTOM_DEED_LAND:
        case CUSTOM_DEED_SWAMP:
        case CUSTOM_DEED_MOUNTAIN:
        case CUSTOM_DEED_OCEAN: {
            u8 want = ITEM_DEED_LAND + (id - CUSTOM_DEED_LAND);

            if ((deed >= want) && (deed <= ITEM_DEED_OCEAN)) {
                return true;
            }
            return (deed == ITEM_NONE) && CHECK_WEEKEVENTREG(WEEKEVENTREG_74_40);
        }
        case CUSTOM_LETTER_TO_KAFEI:
            return (INV_ITEM(SLOT_TRADE_COUPLE) == ITEM_LETTER_TO_KAFEI) ||
                   CHECK_WEEKEVENTREG(WEEKEVENTREG_DEPOSITED_LETTER_TO_KAFEI_SOUTH_UPPER_CLOCKTOWN) ||
                   CHECK_WEEKEVENTREG(WEEKEVENTREG_DEPOSITED_LETTER_TO_KAFEI_NORTH_CLOCKTOWN) ||
                   CHECK_WEEKEVENTREG(WEEKEVENTREG_DEPOSITED_LETTER_TO_KAFEI_EAST_UPPER_CLOCKTOWN) ||
                   CHECK_WEEKEVENTREG(WEEKEVENTREG_DEPOSITED_LETTER_TO_KAFEI_EAST_LOWER_CLOCKTOWN) ||
                   CHECK_WEEKEVENTREG(WEEKEVENTREG_DEPOSITED_LETTER_TO_KAFEI_SOUTH_LOWER_CLOCKTOWN);
        case CUSTOM_PENDANT:
            return (INV_ITEM(SLOT_TRADE_COUPLE) == ITEM_PENDANT_OF_MEMORIES) ||
                   CHECK_WEEKEVENTREG(WEEKEVENTREG_RECEIVED_PENDANT_OF_MEMORIES);
        default:
            return false;
    }
}

// ---------------------------------------------------------------------------------------------
// Collected / done
// ---------------------------------------------------------------------------------------------

static bool guide_check(PlayState* play, u8 type, s16 sceneId, u16 flag, u8 count) {
    switch (type) {
        case CHECK_WEEKEVENTREG:
            return CHECK_WEEKEVENTREG(flag) != 0;
        case CHECK_SCENE_CHEST:
            return guide_scene_flag(play, sceneId, SFLAG_CHEST, flag);
        case CHECK_SCENE_COLLECT:
            return guide_scene_flag(play, sceneId, SFLAG_COLLECT, flag);
        case CHECK_SCENE_SWITCH:
            return guide_scene_flag(play, sceneId, SFLAG_SWITCH, flag);
        case CHECK_INV_SLOT:
            return (flag < ARRAY_COUNT(SAVE_INFO.inventory.items)) && (INV_ITEM(flag) != ITEM_NONE);
        case CHECK_QUEST_ITEM:
            return (flag < 32) && (CHECK_QUEST_ITEM(flag) != 0);
        case CHECK_STRAY_FAIRY:
            // inventory.strayFairies[] is indexed by DUNGEON_SCENE_INDEX_* (z_en_elforg.c increments it).
            return (flag < 4) && (SAVE_INFO.inventory.strayFairies[flag] >= count);
        case CHECK_SKULL_COUNT:
            // Inventory_GetSkullTokenCount (z_inventory.c): Swamp in the high 16 bits, Ocean in the low 16 bits.
            if (flag == 0) {
                return ((SAVE_INFO.skullTokenCount & 0xFFFF0000) >> 16) >= count;
            }
            return (SAVE_INFO.skullTokenCount & 0xFFFF) >= count;
        case CHECK_CUSTOM:
            return guide_custom_collected(play, flag);
        case CHECK_NONE:
        default:
            return false;
    }
}

bool guide_location_collected(PlayState* play, const GuideLocation* loc) {
    if (loc == NULL) {
        return false;
    }
    return guide_check(play, loc->checkType, loc->sceneId, loc->flag, loc->count);
}

bool guide_step_done(PlayState* play, const GuideQuestStep* step) {
    if (step == NULL) {
        return false;
    }
    return guide_check(play, step->doneCheckType, step->sceneId, step->doneFlag, 0);
}

s32 guide_quest_current_step(PlayState* play, const GuideQuest* quest) {
    s32 i;

    if ((quest == NULL) || (quest->steps == NULL)) {
        return 0;
    }
    for (i = 0; i < quest->stepCount; i++) {
        if (!guide_step_done(play, &quest->steps[i])) {
            return i;
        }
    }
    return quest->stepCount;
}

const char* guide_scene_name(s16 sceneId) {
    if ((sceneId < 0) || (sceneId >= gGuideSceneNameCount) || (gGuideSceneNames[sceneId] == NULL)) {
        return "Unknown area";
    }
    return gGuideSceneNames[sceneId];
}

// Which capability collecting this location gives, or -1. Only inventory-slot items (not trade slots, which
// hold several items over time) and quest items (songs, remains, notebook) map cleanly to one cap.
s32 guide_location_grants_cap(const GuideLocation* loc) {
    u32 i;

    if (loc == NULL) {
        return -1;
    }
    if (loc->checkType == CHECK_INV_SLOT) {
        for (i = 0; i < ARRAY_COUNT(sSlotCaps); i++) {
            if (sSlotCaps[i].slot == loc->flag) {
                if ((loc->flag == SLOT_TRADE_DEED) || (loc->flag == SLOT_TRADE_KEY_MAMA) || (loc->flag == SLOT_TRADE_COUPLE)) {
                    return -1;
                }
                return sSlotCaps[i].cap;
            }
        }
    } else if (loc->checkType == CHECK_QUEST_ITEM) {
        for (i = 0; i < ARRAY_COUNT(sQuestCaps); i++) {
            if (sQuestCaps[i].quest == loc->flag) {
                return sQuestCaps[i].cap;
            }
        }
    }
    return -1;
}

// ---------------------------------------------------------------------------------------------
// Region gates. The reduced randomizer logic assumes things a first playthrough cannot rely on (for
// example Song of Soaring to an owl statue you never activated), so getting INTO a region is checked here
// on top of each location's own requirements, the vanilla way. An activated owl statue in the region
// (owlActivationFlags, persists across cycles) also counts as access.
// ---------------------------------------------------------------------------------------------
typedef enum GuideRegion {
    REG_NONE,
    REG_MOUNTAIN,     // icicles on Termina Field's north path: Hero's Bow
    REG_SNOWHEAD,     // the giant Goron on the Path to Snowhead: Goron Lullaby
    REG_GREAT_BAY,    // fence at Termina Field's west exit: Epona
    REG_IKANA_ROAD,   // fence at Termina Field's east exit: Epona
    REG_IKANA_CANYON, // Garo's Mask + Hookshot at the cliff on the Road to Ikana
    REG_RANCH,        // boulder on Milk Road: Powder Keg
    REG_WOODFALL,     // poisoned swamp to Woodfall and the Deku Palace: Deku Mask
    REG_COUNT
} GuideRegion;

typedef struct GuideRegionGate {
    s8 parent;
    s8 owl[2]; // OWL_WARP_* that also give access, -1 none
    s16 caps[5]; // all needed, -1 = end
    const char* tip;
} GuideRegionGate;

static const GuideRegionGate sRegionGates[REG_COUNT] = {
    [REG_NONE] = { REG_NONE, { -1, -1 }, { -1 }, NULL },
    [REG_MOUNTAIN] = { REG_NONE, { OWL_WARP_MOUNTAIN_VILLAGE, OWL_WARP_SNOWHEAD }, { CAP_BOW, -1 },
                       "To reach the mountains, shoot down the icicles blocking Termina Field's north path with the "
                       "Hero's Bow (Woodfall Temple)." },
    [REG_SNOWHEAD] = { REG_MOUNTAIN, { OWL_WARP_SNOWHEAD, -1 }, { CAP_GORON, CAP_LULLABY, -1 },
                       "The Snowhead blizzard is a giant Goron blowing at you: as Goron Link, play the full Goron "
                       "Lullaby on the drums (no need to reach him) to put him to sleep." },
    [REG_GREAT_BAY] = { REG_NONE, { OWL_WARP_GREAT_BAY_COAST, OWL_WARP_ZORA_CAPE }, { CAP_SONG_EPONA, -1 },
                        "A fence blocks Termina Field's west exit to Great Bay: jump it on Epona (Epona's Song, "
                        "Romani Ranch)." },
    [REG_IKANA_ROAD] = { REG_NONE, { OWL_WARP_IKANA_CANYON, OWL_WARP_STONE_TOWER }, { CAP_SONG_EPONA, -1 },
                         "A fence blocks Termina Field's east exit to Ikana: jump it on Epona (Epona's Song, Romani "
                         "Ranch)." },
    [REG_IKANA_CANYON] = { REG_IKANA_ROAD, { OWL_WARP_IKANA_CANYON, OWL_WARP_STONE_TOWER },
                           { CAP_HOOKSHOT, CAP_MASK_GARO, -1 },
                           "To enter Ikana Canyon, wear Garo's Mask at the big cliff on the Road to Ikana and hookshot "
                           "up the tree it reveals. Inside, freeze the Octoroks with Ice Arrows to climb the river." },
    [REG_RANCH] = { REG_NONE, { -1, -1 }, { CAP_POWDER_KEG, -1 },
                    "A boulder blocks Milk Road: blow it up with a Powder Keg (Goron Link, Goron Village)." },
    [REG_WOODFALL] = { REG_NONE, { OWL_WARP_WOODFALL, -1 }, { CAP_DEKU, -1 },
                       "The swamp water is poisoned: cross to Woodfall and the Deku Palace as Deku Link (lily pads "
                       "and Deku flowers)." },
};

static s32 guide_scene_region(s16 sceneId) {
    switch (sceneId) {
        case SCENE_13HUBUKINOMITI:
        case SCENE_10YUKIYAMANOMURA:
        case SCENE_10YUKIYAMANOMURA2:
        case SCENE_11GORONNOSATO:
        case SCENE_11GORONNOSATO2:
        case SCENE_17SETUGEN:
        case SCENE_17SETUGEN2:
        case SCENE_16GORON_HOUSE:
        case SCENE_GORONSHOP:
        case SCENE_KAJIYA:
        case SCENE_GORON_HAKA:
        case SCENE_GORONRACE:
            return REG_MOUNTAIN;
        case SCENE_14YUKIDAMANOMITI:
        case SCENE_12HAKUGINMAE:
        case SCENE_HAKUGIN:
        case SCENE_HAKUGIN_BS:
            return REG_SNOWHEAD;
        case SCENE_30GYOSON:
        case SCENE_31MISAKI:
        case SCENE_33ZORACITY:
        case SCENE_35TAKI:
        case SCENE_BANDROOM:
        case SCENE_FISHERMAN:
        case SCENE_KAIZOKU:
        case SCENE_PIRATE:
        case SCENE_TORIDE:
        case SCENE_LABO:
        case SCENE_SEA:
        case SCENE_SEA_BS:
        case SCENE_SINKAI:
        case SCENE_KINDAN2:
            return REG_GREAT_BAY;
        case SCENE_IKANAMAE:
        case SCENE_BOTI:
        case SCENE_HAKASHITA:
        case SCENE_DANPEI2TEST:
            return REG_IKANA_ROAD;
        case SCENE_IKANA:
        case SCENE_CASTLE:
        case SCENE_IKNINSIDE:
        case SCENE_SECOM:
        case SCENE_REDEAD:
        case SCENE_MUSICHOUSE:
        case SCENE_TOUGITES:
        case SCENE_F40:
        case SCENE_F41:
        case SCENE_INISIE_N:
        case SCENE_INISIE_R:
        case SCENE_INISIE_BS:
            return REG_IKANA_CANYON;
        case SCENE_F01:
        case SCENE_OMOYA:
        case SCENE_F01_B:
        case SCENE_F01C:
            return REG_RANCH;
        case SCENE_21MITURINMAE:
        case SCENE_MITURIN:
        case SCENE_MITURIN_BS:
        case SCENE_22DEKUCITY:
        case SCENE_DEKU_KING:
        case SCENE_DANPEI:
        case SCENE_KINSTA1:
            return REG_WOODFALL;
        default:
            return REG_NONE;
    }
}

static bool guide_region_owl(s32 r) {
    s32 i;

    for (i = 0; i < 2; i++) {
        s8 owl = sRegionGates[r].owl[i];
        if ((owl >= 0) && GET_OWL_STATUE_ACTIVATED(owl)) {
            return true;
        }
    }
    return false;
}

static bool guide_region_own_caps(s32 r, const GuideCaps* caps) {
    s32 i;

    for (i = 0; (i < 5) && (sRegionGates[r].caps[i] >= 0); i++) {
        if (!GUIDE_CAP_HAS(caps, sRegionGates[r].caps[i])) {
            return false;
        }
    }
    return true;
}

static bool guide_region_open(s32 r, const GuideCaps* caps) {
    if (r == REG_NONE) {
        return true;
    }
    if (guide_region_owl(r)) {
        return true;
    }
    return guide_region_own_caps(r, caps) && guide_region_open(sRegionGates[r].parent, caps);
}

bool guide_scene_open(s16 sceneId, const GuideCaps* caps) {
    return guide_region_open(guide_scene_region(sceneId), caps);
}

// Caps still missing to get into the scene's region (outer gates first). Returns how many were written.
s32 guide_scene_missing(s16 sceneId, const GuideCaps* caps, s16* out, s32 max) {
    s32 chain[4];
    s32 depth = 0;
    s32 r = guide_scene_region(sceneId);
    s32 n = 0;
    s32 i;
    s32 k;

    while ((r != REG_NONE) && (depth < 4) && !guide_region_owl(r)) {
        chain[depth++] = r;
        r = sRegionGates[r].parent;
    }
    for (i = depth - 1; i >= 0; i--) {
        for (k = 0; (k < 5) && (sRegionGates[chain[i]].caps[k] >= 0) && (n < max); k++) {
            s16 c = sRegionGates[chain[i]].caps[k];
            if (!GUIDE_CAP_HAS(caps, c)) {
                out[n++] = c;
            }
        }
    }
    return n;
}

// How to get into the region of the scene, or NULL if it is open or ungated.
const char* guide_scene_access_tip(s16 sceneId, const GuideCaps* caps) {
    s32 r = guide_scene_region(sceneId);
    s32 last = REG_NONE;

    // Report the outermost gate that is still closed.
    while (r != REG_NONE) {
        if (guide_region_owl(r)) {
            break;
        }
        if (!guide_region_own_caps(r, caps)) {
            last = r;
        }
        r = sRegionGates[r].parent;
    }
    return (last != REG_NONE) ? sRegionGates[last].tip : NULL;
}

bool guide_location_reachable(const GuideLocation* loc, const GuideCaps* caps) {
    return guide_scene_open(loc->sceneId, caps) && guide_req_met(&loc->req, caps);
}

bool guide_step_reachable(const GuideQuestStep* step, const GuideCaps* caps) {
    return guide_scene_open(step->sceneId, caps) && guide_req_met(&step->req, caps);
}

// How to get into the scene's region for someone who has not been there yet (no owl statue activated in
// it), or NULL. Regions without an owl statue (the ranch) only get a tip while their gate is closed.
const char* guide_scene_how_to_enter(s16 sceneId, const GuideCaps* caps) {
    s32 r = guide_scene_region(sceneId);
    s32 last = REG_NONE;

    while (r != REG_NONE) {
        if (guide_region_owl(r)) {
            break;
        }
        if ((sRegionGates[r].owl[0] >= 0) || !guide_region_own_caps(r, caps)) {
            last = r;
        }
        r = sRegionGates[r].parent;
    }
    return (last != REG_NONE) ? sRegionGates[last].tip : NULL;
}
