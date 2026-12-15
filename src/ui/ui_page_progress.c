// Hero's Journal UI: Progress tab. Everything is read from the live save (gSaveContext), field meanings from
// mm-decomp/include/z64save.h and z64item.h.
#include "ui_internal.h"

static const struct {
    u8 slot;
    const char* name;
} sMasks[] = {
    { SLOT_MASK_POSTMAN, "Postman's Hat" },          { SLOT_MASK_ALL_NIGHT, "All-Night Mask" },
    { SLOT_MASK_BLAST, "Blast Mask" },               { SLOT_MASK_STONE, "Stone Mask" },
    { SLOT_MASK_GREAT_FAIRY, "Great Fairy's Mask" }, { SLOT_MASK_DEKU, "Deku Mask" },
    { SLOT_MASK_KEATON, "Keaton Mask" },             { SLOT_MASK_BREMEN, "Bremen Mask" },
    { SLOT_MASK_BUNNY, "Bunny Hood" },               { SLOT_MASK_DON_GERO, "Don Gero's Mask" },
    { SLOT_MASK_SCENTS, "Mask of Scents" },          { SLOT_MASK_GORON, "Goron Mask" },
    { SLOT_MASK_ROMANI, "Romani's Mask" },           { SLOT_MASK_CIRCUS_LEADER, "Circus Leader's Mask" },
    { SLOT_MASK_KAFEIS_MASK, "Kafei's Mask" },       { SLOT_MASK_COUPLE, "Couple's Mask" },
    { SLOT_MASK_TRUTH, "Mask of Truth" },            { SLOT_MASK_ZORA, "Zora Mask" },
    { SLOT_MASK_KAMARO, "Kamaro's Mask" },           { SLOT_MASK_GIBDO, "Gibdo Mask" },
    { SLOT_MASK_GARO, "Garo's Mask" },               { SLOT_MASK_CAPTAIN, "Captain's Hat" },
    { SLOT_MASK_GIANT, "Giant's Mask" },             { SLOT_MASK_FIERCE_DEITY, "Fierce Deity's Mask" },
};

static const struct {
    s32 quest;
    const char* name;
} sSongs[] = {
    { QUEST_SONG_TIME, "Song of Time" },        { QUEST_SONG_HEALING, "Song of Healing" },
    { QUEST_SONG_EPONA, "Epona's Song" },       { QUEST_SONG_SOARING, "Song of Soaring" },
    { QUEST_SONG_STORMS, "Song of Storms" },    { QUEST_SONG_SONATA, "Sonata of Awakening" },
    { QUEST_SONG_LULLABY, "Goron Lullaby" },    { QUEST_SONG_BOSSA_NOVA, "New Wave Bossa Nova" },
    { QUEST_SONG_ELEGY, "Elegy of Emptiness" }, { QUEST_SONG_OATH, "Oath to Order" },
};

static const char* sRemainNames[] = { "Odolwa", "Goht", "Gyorg", "Twinmold" };
static const char* sTempleNames[] = { "Woodfall", "Snowhead", "Great Bay", "Stone Tower" };

enum { TILE_TIME, TILE_REMAINS, TILE_MASKS, TILE_HEARTS, TILE_SONGS, TILE_FAIRIES, TILE_SKULLS, TILE_CHECKS, TILE_COUNT };
static const char* sTileCaptions[TILE_COUNT] = {
    "Day and time", "Boss remains", "Masks", "Hearts", "Songs", "Stray fairies", "Skulltulas", "Guide checks found",
};

static RecompuiResource sTileValue[TILE_COUNT];
static RecompuiResource sTileSub[TILE_COUNT];
static RecompuiResource sFairyLines[4];
static RecompuiResource sMissingMasks;
static RecompuiResource sMissingSongs;
static RecompuiResource sMissingRemains;

void ui_progress_build(RecompuiContext ctx, RecompuiResource page) {
    RecompuiResource scroll = ui_col(ctx, page, 12.0f);
    RecompuiResource rows[2];
    RecompuiResource card;
    s32 i;

    ui_scroll_area(scroll);
    recompui_set_padding_right(scroll, 8.0f, UNIT_DP);

    rows[0] = ui_row(ctx, scroll, 12.0f);
    rows[1] = ui_row(ctx, scroll, 12.0f);
    for (i = 0; i < TILE_COUNT; i++) {
        RecompuiResource tile = ui_card(ctx, rows[i / 4]);
        ui_grow(tile);
        recompui_set_min_height(tile, 128.0f, UNIT_DP);
        ui_label(ctx, tile, sTileCaptions[i], LABELSTYLE_ANNOTATION, NULL);
        sTileValue[i] = ui_label(ctx, tile, "-", LABELSTYLE_LARGE, &kUiText);
        sTileSub[i] = ui_label(ctx, tile, " ", LABELSTYLE_SMALL, &kUiDim);
    }

    card = ui_card(ctx, scroll);
    ui_label(ctx, card, "Stray fairies by temple", LABELSTYLE_ANNOTATION, NULL);
    for (i = 0; i < 4; i++) {
        sFairyLines[i] = ui_label(ctx, card, " ", LABELSTYLE_SMALL, &kUiText);
    }

    card = ui_card(ctx, scroll);
    ui_label(ctx, card, "Masks still missing", LABELSTYLE_ANNOTATION, NULL);
    sMissingMasks = ui_label(ctx, card, " ", LABELSTYLE_SMALL, &kUiText);

    card = ui_card(ctx, scroll);
    ui_label(ctx, card, "Songs still missing", LABELSTYLE_ANNOTATION, NULL);
    sMissingSongs = ui_label(ctx, card, " ", LABELSTYLE_SMALL, &kUiText);

    card = ui_card(ctx, scroll);
    ui_label(ctx, card, "Boss remains still missing", LABELSTYLE_ANNOTATION, NULL);
    sMissingRemains = ui_label(ctx, card, " ", LABELSTYLE_SMALL, &kUiText);
}

static void set_tile(s32 tile, const char* value, const char* sub) {
    recompui_set_text(sTileValue[tile], value);
    recompui_set_text(sTileSub[tile], (sub != NULL && sub[0] != '\0') ? sub : " ");
}

static void set_count_tile(s32 tile, s32 have, s32 total, const char* sub) {
    char buf[32];
    char* p = ui_int(buf, buf + sizeof(buf), have);
    p = ui_str(p, buf + sizeof(buf), " / ");
    ui_int(p, buf + sizeof(buf), total);
    set_tile(tile, buf, sub);
    recompui_set_color(sTileValue[tile], (have >= total) ? &kUiGood : &kUiText);
}

static char* append_list_item(char* p, char* end, bool* first, const char* name) {
    if (!*first) {
        p = ui_str(p, end, ",  ");
    }
    *first = false;
    return ui_str(p, end, name);
}

void ui_progress_refresh(PlayState* play) {
    char buf[512];
    char sub[96];
    char* end = buf + sizeof(buf);
    char* p;
    s32 i;
    s32 count;
    bool first;

    // Day, time, and how long until the moon falls (dawn of the fourth day, 72 in-game hours after the
    // first day's 6:00). CURRENT_TIME spans 0x0000-0xFFFF over 24 hours.
    {
        s32 minutes = (s32)((u32)CURRENT_TIME * (24 * 60) / 0x10000);
        s32 day = CURRENT_DAY;
        p = ui_str(buf, end, "Day ");
        p = ui_int(p, end, day);
        p = ui_str(p, end, ",  ");
        p = ui_int(p, end, minutes / 60);
        p = ui_str(p, end, (minutes % 60) < 10 ? ":0" : ":");
        ui_int(p, end, minutes % 60);
        sub[0] = '\0';
        if (day >= 1 && day <= 3) {
            s32 elapsed = (day - 1) * 24 * 60 + ((minutes - 6 * 60 + 24 * 60) % (24 * 60));
            s32 left = 3 * 24 * 60 - elapsed;
            if (left < 0) {
                left = 0;
            }
            p = ui_str(sub, sub + sizeof(sub), "Moon falls in ");
            p = ui_int(p, sub + sizeof(sub), left / 60);
            p = ui_str(p, sub + sizeof(sub), "h ");
            p = ui_int(p, sub + sizeof(sub), left % 60);
            ui_str(p, sub + sizeof(sub), "m (game time)");
        }
        set_tile(TILE_TIME, buf, sub);
    }

    // Boss remains.
    count = 0;
    p = buf;
    first = true;
    for (i = 0; i < 4; i++) {
        if (CHECK_QUEST_ITEM(QUEST_REMAINS_ODOLWA + i)) {
            count++;
        } else {
            p = append_list_item(p, end, &first, sRemainNames[i]);
        }
    }
    recompui_set_text(sMissingRemains, first ? "None. All four remains are yours." : buf);
    set_count_tile(TILE_REMAINS, count, 4, NULL);

    // Masks.
    count = 0;
    p = buf;
    first = true;
    for (i = 0; i < ARRAY_COUNT(sMasks); i++) {
        if (gSaveContext.save.saveInfo.inventory.items[sMasks[i].slot] != ITEM_NONE) {
            count++;
        } else {
            p = append_list_item(p, end, &first, sMasks[i].name);
        }
    }
    recompui_set_text(sMissingMasks, first ? "None. You have every mask." : buf);
    set_count_tile(TILE_MASKS, count, ARRAY_COUNT(sMasks), NULL);

    // Songs.
    count = 0;
    p = buf;
    first = true;
    for (i = 0; i < ARRAY_COUNT(sSongs); i++) {
        if (CHECK_QUEST_ITEM(sSongs[i].quest)) {
            count++;
        } else {
            p = append_list_item(p, end, &first, sSongs[i].name);
        }
    }
    recompui_set_text(sMissingSongs, first ? "None. You know every song." : buf);
    set_count_tile(TILE_SONGS, count, ARRAY_COUNT(sSongs), NULL);

    // Hearts: health capacity is in 1/16 heart units; pieces held toward the next heart are 0-3.
    {
        s32 hearts = gSaveContext.save.saveInfo.playerData.healthCapacity / 0x10;
        p = ui_int(buf, end, hearts);
        ui_str(p, end, " / 20");
        p = ui_str(sub, sub + sizeof(sub), "Pieces toward the next: ");
        p = ui_int(p, sub + sizeof(sub), (s32)GET_QUEST_HEART_PIECE_COUNT);
        ui_str(p, sub + sizeof(sub), " / 4");
        set_tile(TILE_HEARTS, buf, sub);
        recompui_set_color(sTileValue[TILE_HEARTS], (hearts >= 20) ? &kUiGood : &kUiText);
    }

    // Stray fairies. Indices 0-3 are Woodfall, Snowhead, Great Bay, Stone Tower; 15 each.
    count = 0;
    for (i = 0; i < 4; i++) {
        s32 n = gSaveContext.save.saveInfo.inventory.strayFairies[i];
        count += n;
        p = ui_str(buf, end, sTempleNames[i]);
        p = ui_str(p, end, ":  ");
        p = ui_int(p, end, n);
        ui_str(p, end, " / 15");
        recompui_set_text(sFairyLines[i], buf);
        recompui_set_color(sFairyLines[i], (n >= 15) ? &kUiGood : &kUiText);
    }
    set_count_tile(TILE_FAIRIES, count, 60, "All four temples");

    // Gold Skulltulas: upper 16 bits Swamp Spider House, lower 16 bits Ocean (z_inventory.c).
    {
        s32 swamp = (s32)((gSaveContext.save.saveInfo.skullTokenCount & 0xFFFF0000) >> 16);
        s32 ocean = (s32)(gSaveContext.save.saveInfo.skullTokenCount & 0xFFFF);
        p = ui_str(sub, sub + sizeof(sub), "Swamp ");
        p = ui_int(p, sub + sizeof(sub), swamp);
        p = ui_str(p, sub + sizeof(sub), "/30,  Ocean ");
        p = ui_int(p, sub + sizeof(sub), ocean);
        ui_str(p, sub + sizeof(sub), "/30");
        set_count_tile(TILE_SKULLS, swamp + ocean, 60, sub);
    }

    // Checks from the guide's location list.
    {
        s32 got = 0;
        s32 total = 0;
        for (i = 0; i < gGuideLocationCount; i++) {
            if (gGuideLocations[i].checkType == CHECK_NONE) {
                continue;
            }
            total++;
            if (guide_location_collected(play, &gGuideLocations[i])) {
                got++;
            }
        }
        set_count_tile(TILE_CHECKS, got, total, "See the Locations tab");
    }
}
