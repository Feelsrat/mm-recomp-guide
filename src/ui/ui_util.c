// Hero's Journal UI: small helpers (strings, colors, element shortcuts, names).
#include "ui_internal.h"

const RecompuiColor kUiText = { 242, 242, 242, 255 };
const RecompuiColor kUiDim = { 170, 170, 185, 255 };
const RecompuiColor kUiAccent = { 23, 214, 232, 255 };
const RecompuiColor kUiGood = { 110, 220, 120, 255 };
const RecompuiColor kUiWarn = { 245, 190, 80, 255 };
const RecompuiColor kUiMuted = { 120, 120, 135, 255 };
const RecompuiColor kUiCard = { 255, 255, 255, 10 };
const RecompuiColor kUiCardHi = { 23, 214, 232, 28 };
const RecompuiColor kUiBorder = { 255, 255, 255, 51 };
const RecompuiColor kUiClear = { 0, 0, 0, 0 };

s32 ui_strlen(const char* s) {
    s32 n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

char* ui_str(char* dst, char* end, const char* src) {
    if (src == NULL) {
        src = "";
    }
    while (*src != '\0' && dst < end - 1) {
        *dst++ = *src++;
    }
    *dst = '\0';
    return dst;
}

char* ui_int(char* dst, char* end, s32 value) {
    char tmp[12];
    s32 n = 0;
    u32 v;

    if (value < 0) {
        dst = ui_str(dst, end, "-");
        v = (u32)(-value);
    } else {
        v = (u32)value;
    }
    do {
        tmp[n++] = '0' + (v % 10);
        v /= 10;
    } while (v != 0 && n < (s32)sizeof(tmp));
    while (n > 0 && dst < end - 1) {
        *dst++ = tmp[--n];
    }
    *dst = '\0';
    return dst;
}

s32 ui_strcmp(const char* a, const char* b) {
    if (a == b) {
        return 0;
    }
    if (a == NULL) {
        return -1;
    }
    if (b == NULL) {
        return 1;
    }
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return (s32)(u8)*a - (s32)(u8)*b;
}

void ui_strcpy(char* dst, s32 size, const char* src) {
    ui_str(dst, dst + size, src);
}

static const char* sKindNames[LOC_KIND_COUNT] = {
    [LOC_MASK] = "Masks",
    [LOC_HEART_PIECE] = "Pieces of Heart",
    [LOC_HEART_CONTAINER] = "Heart Containers",
    [LOC_STRAY_FAIRY] = "Stray Fairies",
    [LOC_GOLD_SKULLTULA] = "Gold Skulltulas",
    [LOC_SONG] = "Songs",
    [LOC_MAJOR_ITEM] = "Major items",
    [LOC_BOTTLE] = "Bottles",
    [LOC_UPGRADE] = "Upgrades",
    [LOC_CHEST] = "Chests",
    [LOC_OTHER] = "Other",
};

static const char* sKindShort[LOC_KIND_COUNT] = {
    [LOC_MASK] = "Mask",
    [LOC_HEART_PIECE] = "Heart piece",
    [LOC_HEART_CONTAINER] = "Heart container",
    [LOC_STRAY_FAIRY] = "Stray fairy",
    [LOC_GOLD_SKULLTULA] = "Skulltula",
    [LOC_SONG] = "Song",
    [LOC_MAJOR_ITEM] = "Item",
    [LOC_BOTTLE] = "Bottle",
    [LOC_UPGRADE] = "Upgrade",
    [LOC_CHEST] = "Chest",
    [LOC_OTHER] = "Other",
};

const char* ui_kind_name(s32 kind) {
    if (kind < 0 || kind >= LOC_KIND_COUNT || sKindNames[kind] == NULL) {
        return "Other";
    }
    return sKindNames[kind];
}

const char* ui_kind_short(s32 kind) {
    if (kind < 0 || kind >= LOC_KIND_COUNT || sKindShort[kind] == NULL) {
        return "Other";
    }
    return sKindShort[kind];
}

static const char* sCapNames[CAP_COUNT] = {
    [CAP_DEKU] = "Deku Mask",
    [CAP_GORON] = "Goron Mask",
    [CAP_ZORA] = "Zora Mask",
    [CAP_FIERCE_DEITY] = "Fierce Deity's Mask",
    [CAP_SWORD] = "a sword",
    [CAP_GILDED_SWORD] = "Gilded Sword",
    [CAP_MIRROR_SHIELD] = "Mirror Shield",
    [CAP_BOW] = "Hero's Bow",
    [CAP_FIRE_ARROW] = "Fire Arrows",
    [CAP_ICE_ARROW] = "Ice Arrows",
    [CAP_LIGHT_ARROW] = "Light Arrows",
    [CAP_BOMBS] = "Bomb Bag",
    [CAP_BOMBCHU] = "Bombchus",
    [CAP_DEKU_STICK] = "Deku Sticks",
    [CAP_DEKU_NUT] = "Deku Nuts",
    [CAP_MAGIC_BEANS] = "Magic Beans",
    [CAP_POWDER_KEG] = "Powder Kegs",
    [CAP_PICTOGRAPH] = "Pictograph Box",
    [CAP_LENS] = "Lens of Truth",
    [CAP_HOOKSHOT] = "Hookshot",
    [CAP_GREAT_FAIRY_SWORD] = "Great Fairy's Sword",
    [CAP_BOTTLE] = "an empty bottle",
    [CAP_MAGIC] = "magic",
    [CAP_DOUBLE_MAGIC] = "double magic",
    [CAP_DOUBLE_DEFENSE] = "double defense",
    [CAP_ROOM_KEY] = "Room Key",
    [CAP_LETTER_TO_KAFEI] = "Letter to Kafei",
    [CAP_PENDANT] = "Pendant of Memories",
    [CAP_MOON_TEAR] = "Moon's Tear",
    [CAP_LAND_DEED] = "Land Title Deed",
    [CAP_SWAMP_DEED] = "Swamp Title Deed",
    [CAP_MOUNTAIN_DEED] = "Mountain Title Deed",
    [CAP_OCEAN_DEED] = "Ocean Title Deed",
    [CAP_BOMBERS_NOTEBOOK] = "Bombers' Notebook",
    [CAP_ADULT_WALLET] = "Adult's Wallet",
    [CAP_GIANT_WALLET] = "Giant's Wallet",
    [CAP_RED_POTION] = "Red Potion",
    [CAP_BLUE_POTION] = "Blue Potion",
    [CAP_HOT_SPRING_WATER] = "Hot Spring Water",
    [CAP_ZORA_EGG] = "a Zora Egg",
    [CAP_GOLD_DUST] = "Gold Dust",
    [CAP_SEAHORSE] = "the Seahorse",
    [CAP_MYSTERY_MILK] = "Mystery Milk",
    [CAP_DEKU_PRINCESS] = "the Deku Princess (bottled)",
    [CAP_BIG_POE] = "a Big Poe",
    [CAP_SPRING_WATER] = "Spring Water",
    [CAP_BUGS] = "bugs",
    [CAP_FISH] = "a fish",
    [CAP_SONG_TIME] = "Song of Time",
    [CAP_SONG_HEALING] = "Song of Healing",
    [CAP_SONG_EPONA] = "Epona's Song",
    [CAP_SONG_SOARING] = "Song of Soaring",
    [CAP_SONG_STORMS] = "Song of Storms",
    [CAP_SONATA] = "Sonata of Awakening",
    [CAP_LULLABY] = "Goron Lullaby",
    [CAP_BOSSA_NOVA] = "New Wave Bossa Nova",
    [CAP_ELEGY] = "Elegy of Emptiness",
    [CAP_OATH] = "Oath to Order",
    [CAP_MASK_BUNNY] = "Bunny Hood",
    [CAP_MASK_BLAST] = "Blast Mask",
    [CAP_MASK_STONE] = "Stone Mask",
    [CAP_MASK_GREAT_FAIRY] = "Great Fairy's Mask",
    [CAP_MASK_KEATON] = "Keaton Mask",
    [CAP_MASK_BREMEN] = "Bremen Mask",
    [CAP_MASK_DON_GERO] = "Don Gero's Mask",
    [CAP_MASK_SCENTS] = "Mask of Scents",
    [CAP_MASK_ROMANI] = "Romani's Mask",
    [CAP_MASK_CIRCUS_LEADER] = "Circus Leader's Mask",
    [CAP_MASK_KAFEI] = "Kafei's Mask",
    [CAP_MASK_COUPLE] = "Couple's Mask",
    [CAP_MASK_TRUTH] = "Mask of Truth",
    [CAP_MASK_KAMARO] = "Kamaro's Mask",
    [CAP_MASK_GIBDO] = "Gibdo Mask",
    [CAP_MASK_GARO] = "Garo's Mask",
    [CAP_MASK_CAPTAIN] = "Captain's Hat",
    [CAP_MASK_GIANT] = "Giant's Mask",
    [CAP_MASK_POSTMAN] = "Postman's Hat",
    [CAP_MASK_ALL_NIGHT] = "All-Night Mask",
    [CAP_WOODFALL_CLEARED] = "Woodfall cleared",
    [CAP_SNOWHEAD_CLEARED] = "Snowhead cleared",
    [CAP_GREAT_BAY_CLEARED] = "Great Bay cleared",
    [CAP_STONE_TOWER_CLEARED] = "Stone Tower cleared",
    [CAP_IKANA_CANYON_ACCESS] = "access to Ikana Canyon",
    [CAP_STONE_TOWER_INVERTED_ACCESS] = "Inverted Stone Tower",
};

const char* ui_cap_name(s32 cap) {
    if (cap < 0 || cap >= CAP_COUNT || sCapNames[cap] == NULL) {
        return "?";
    }
    return sCapNames[cap];
}

char* ui_req_text(char* dst, char* end, const GuideReq* req, const GuideCaps* caps) {
    s32 a;
    s32 t;
    s32 best = -1;
    s32 bestMissing = 99;
    s32 altCount = 0;

    for (a = 0; a < GUIDE_REQ_ALTS; a++) {
        s32 missing = 0;
        if (req->alt[a][0] == 0) {
            continue;
        }
        altCount++;
        for (t = 0; t < GUIDE_REQ_TERMS && req->alt[a][t] != 0; t++) {
            if (!GUIDE_CAP_HAS(caps, req->alt[a][t] - 1)) {
                missing++;
            }
        }
        if (missing < bestMissing) {
            bestMissing = missing;
            best = a;
        }
    }

    if (altCount == 0) {
        return ui_str(dst, end, "No items needed.");
    }
    if (bestMissing == 0) {
        return ui_str(dst, end, "You have what you need.");
    }

    dst = ui_str(dst, end, "Needs: ");
    {
        bool first = true;
        for (t = 0; t < GUIDE_REQ_TERMS && req->alt[best][t] != 0; t++) {
            s32 cap = req->alt[best][t] - 1;
            if (!GUIDE_CAP_HAS(caps, cap)) {
                if (!first) {
                    dst = ui_str(dst, end, ", ");
                }
                dst = ui_str(dst, end, ui_cap_name(cap));
                first = false;
            }
        }
    }
    if (altCount > 1) {
        dst = ui_str(dst, end, " (or another way)");
    }
    return ui_str(dst, end, ".");
}

const char* ui_scene_or_anywhere(s16 sceneId) {
    const char* name;
    if (sceneId < 0) {
        return "Anywhere";
    }
    name = guide_scene_name(sceneId);
    return (name != NULL) ? name : "?";
}

// ---------------------------------------------------------------------------------------------
// Element helpers
// ---------------------------------------------------------------------------------------------

RecompuiResource ui_label(RecompuiContext ctx, RecompuiResource parent, const char* text, RecompuiLabelStyle style,
                          const RecompuiColor* color) {
    RecompuiResource r = recompui_create_label(ctx, parent, (text != NULL && text[0] != '\0') ? text : " ", style);
    if (color != NULL) {
        recompui_set_color(r, color);
    }
    return r;
}

RecompuiResource ui_row(RecompuiContext ctx, RecompuiResource parent, float gap) {
    RecompuiResource r = recompui_create_element(ctx, parent);
    recompui_set_display(r, DISPLAY_FLEX);
    recompui_set_flex_direction(r, FLEX_DIRECTION_ROW);
    recompui_set_align_items(r, ALIGN_ITEMS_CENTER);
    recompui_set_gap(r, gap, UNIT_DP);
    return r;
}

RecompuiResource ui_col(RecompuiContext ctx, RecompuiResource parent, float gap) {
    RecompuiResource r = recompui_create_element(ctx, parent);
    recompui_set_display(r, DISPLAY_FLEX);
    recompui_set_flex_direction(r, FLEX_DIRECTION_COLUMN);
    recompui_set_gap(r, gap, UNIT_DP);
    return r;
}

RecompuiResource ui_card(RecompuiContext ctx, RecompuiResource parent) {
    RecompuiResource r = ui_col(ctx, parent, 8.0f);
    recompui_set_padding(r, 16.0f, UNIT_DP);
    recompui_set_border_width(r, 1.1f, UNIT_DP);
    recompui_set_border_radius(r, 12.0f, UNIT_DP);
    recompui_set_border_color(r, &kUiBorder);
    recompui_set_background_color(r, &kUiCard);
    recompui_set_flex_shrink(r, 0.0f);
    return r;
}

// Buttons: recompui's default button is 23dp padding / 28dp text (~76dp tall). Rows use a slightly
// smaller one (~62dp) which is still a comfortable touch target.
RecompuiResource ui_button(RecompuiContext ctx, RecompuiResource parent, const char* text, RecompuiButtonStyle style,
                           RecompuiEventHandler* handler, void* userdata) {
    RecompuiResource r = recompui_create_button(ctx, parent, text, style);
    recompui_set_text_align(r, TEXT_ALIGN_CENTER);
    recompui_set_padding_top(r, 16.0f, UNIT_DP);
    recompui_set_padding_bottom(r, 16.0f, UNIT_DP);
    recompui_set_padding_left(r, 20.0f, UNIT_DP);
    recompui_set_padding_right(r, 20.0f, UNIT_DP);
    recompui_set_flex_shrink(r, 0.0f);
    recompui_set_min_width(r, 120.0f, UNIT_DP);
    if (handler != NULL) {
        recompui_register_callback(r, handler, userdata);
    }
    return r;
}

RecompuiResource ui_chip(RecompuiContext ctx, RecompuiResource parent, const char* text) {
    RecompuiResource r = recompui_create_label(ctx, parent, text, LABELSTYLE_SMALL);
    recompui_set_padding_top(r, 6.0f, UNIT_DP);
    recompui_set_padding_bottom(r, 6.0f, UNIT_DP);
    recompui_set_padding_left(r, 10.0f, UNIT_DP);
    recompui_set_padding_right(r, 10.0f, UNIT_DP);
    recompui_set_border_width(r, 1.1f, UNIT_DP);
    recompui_set_border_radius(r, 8.0f, UNIT_DP);
    recompui_set_min_width(r, 84.0f, UNIT_DP);
    recompui_set_text_align(r, TEXT_ALIGN_CENTER);
    recompui_set_flex_shrink(r, 0.0f);
    recompui_set_font_weight(r, 700);
    return r;
}

void ui_chip_set(RecompuiResource chip, const char* text, const RecompuiColor* color) {
    recompui_set_text(chip, text);
    recompui_set_color(chip, color);
    recompui_set_border_color(chip, color);
}

void ui_grow(RecompuiResource r) {
    recompui_set_flex_grow(r, 1.0f);
    recompui_set_flex_shrink(r, 1.0f);
    recompui_set_flex_basis(r, 0.0f, UNIT_DP);
    recompui_set_min_width(r, 0.0f, UNIT_DP);
}

// A vertical area that fills the remaining height of a flex column and scrolls.
void ui_scroll_area(RecompuiResource r) {
    recompui_set_flex_grow(r, 1.0f);
    recompui_set_flex_shrink(r, 1.0f);
    recompui_set_flex_basis(r, 0.0f, UNIT_DP);
    recompui_set_min_height(r, 0.0f, UNIT_DP);
    recompui_set_overflow_y(r, OVERFLOW_SCROLL);
}

void ui_set_shown(RecompuiResource r, bool shown, RecompuiDisplay display) {
    recompui_set_display(r, shown ? display : DISPLAY_NONE);
}

void ui_set_text_if_changed(RecompuiResource r, char* cache, s32 cacheSize, const char* text) {
    if (ui_strcmp(cache, text) != 0) {
        ui_strcpy(cache, cacheSize, text);
        recompui_set_text(r, (text[0] != '\0') ? text : " ");
    }
}

// Controller navigation: RmlUi's automatic spatial navigation gets lost in scrolled lists with hidden
// rows, so lists wire their visible buttons explicitly: first <-> buttons[0] <-> ... <-> buttons[n-1] <-> after.
void ui_nav_chain(RecompuiResource first, RecompuiResource* buttons, s32 count, RecompuiResource after) {
    s32 k;

    if (count <= 0) {
        if (first != 0 && after != 0) {
            recompui_set_nav(first, NAVDIRECTION_DOWN, after);
            recompui_set_nav(after, NAVDIRECTION_UP, first);
        }
        return;
    }
    if (first != 0) {
        recompui_set_nav(first, NAVDIRECTION_DOWN, buttons[0]);
        recompui_set_nav(buttons[0], NAVDIRECTION_UP, first);
    }
    for (k = 0; k + 1 < count; k++) {
        recompui_set_nav(buttons[k], NAVDIRECTION_DOWN, buttons[k + 1]);
        recompui_set_nav(buttons[k + 1], NAVDIRECTION_UP, buttons[k]);
    }
    if (after != 0) {
        recompui_set_nav(buttons[count - 1], NAVDIRECTION_DOWN, after);
        recompui_set_nav(after, NAVDIRECTION_UP, buttons[count - 1]);
    }
}
