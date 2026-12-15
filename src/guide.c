// Termina Guide: in-game progress tracker for Majora's Mask: Recompiled.
//
// Version 0.1 is the skeleton: a panel that opens with a button combo and shows
// progress read directly from the live save (gSaveContext). All flag meanings
// come from the zeldaret/mm decompilation headers (mm-decomp/include/z64save.h,
// z64item.h), so the numbers match what the game itself stores.

#include "modding.h"
#include "global.h"
#include "recomputils.h"
#include "recompconfig.h"
#include "recompui.h"

#define TEXT_BUF_SIZE 1024

static RecompuiContext sContext;
static RecompuiResource sRoot;
static RecompuiResource sPanel;
static RecompuiResource sBody;
#define MAX_LINES 48
static RecompuiResource sLines[MAX_LINES];
static RecompuiResource sCloseButton;
static bool sShown = false;
static char sText[TEXT_BUF_SIZE];

// Mask slots in the order they appear on the pause screen mask page.
static const struct {
    u8 slot;
    const char* name;
} sMasks[] = {
    { SLOT_MASK_POSTMAN, "Postman's Hat" },     { SLOT_MASK_ALL_NIGHT, "All-Night Mask" },
    { SLOT_MASK_BLAST, "Blast Mask" },          { SLOT_MASK_STONE, "Stone Mask" },
    { SLOT_MASK_GREAT_FAIRY, "Great Fairy's Mask" }, { SLOT_MASK_DEKU, "Deku Mask" },
    { SLOT_MASK_KEATON, "Keaton Mask" },        { SLOT_MASK_BREMEN, "Bremen Mask" },
    { SLOT_MASK_BUNNY, "Bunny Hood" },          { SLOT_MASK_DON_GERO, "Don Gero's Mask" },
    { SLOT_MASK_SCENTS, "Mask of Scents" },     { SLOT_MASK_GORON, "Goron Mask" },
    { SLOT_MASK_ROMANI, "Romani's Mask" },      { SLOT_MASK_CIRCUS_LEADER, "Circus Leader's Mask" },
    { SLOT_MASK_KAFEIS_MASK, "Kafei's Mask" },  { SLOT_MASK_COUPLE, "Couple's Mask" },
    { SLOT_MASK_TRUTH, "Mask of Truth" },       { SLOT_MASK_ZORA, "Zora Mask" },
    { SLOT_MASK_KAMARO, "Kamaro's Mask" },      { SLOT_MASK_GIBDO, "Gibdo Mask" },
    { SLOT_MASK_GARO, "Garo's Mask" },          { SLOT_MASK_CAPTAIN, "Captain's Hat" },
    { SLOT_MASK_GIANT, "Giant's Mask" },        { SLOT_MASK_FIERCE_DEITY, "Fierce Deity's Mask" },
};

static const struct {
    s32 quest;
    const char* name;
} sSongs[] = {
    { QUEST_SONG_TIME, "Song of Time" },     { QUEST_SONG_HEALING, "Song of Healing" },
    { QUEST_SONG_EPONA, "Epona's Song" },    { QUEST_SONG_SOARING, "Song of Soaring" },
    { QUEST_SONG_STORMS, "Song of Storms" }, { QUEST_SONG_SONATA, "Sonata of Awakening" },
    { QUEST_SONG_LULLABY, "Goron Lullaby" }, { QUEST_SONG_BOSSA_NOVA, "New Wave Bossa Nova" },
    { QUEST_SONG_ELEGY, "Elegy of Emptiness" }, { QUEST_SONG_OATH, "Oath to Order" },
};

static const char* sRemainNames[] = { "Odolwa", "Goht", "Gyorg", "Twinmold" };
static const char* sTempleNames[] = { "Woodfall", "Snowhead", "Great Bay", "Stone Tower" };

// Small helpers, since mods are built without a C standard library.
static char* append_str(char* dst, char* end, const char* src) {
    while (*src != '\0' && dst < end - 1) {
        *dst++ = *src++;
    }
    *dst = '\0';
    return dst;
}

static char* append_int(char* dst, char* end, s32 value) {
    char tmp[12];
    s32 n = 0;
    if (value < 0) {
        dst = append_str(dst, end, "-");
        value = -value;
    }
    do {
        tmp[n++] = '0' + (value % 10);
        value /= 10;
    } while (value != 0 && n < (s32)sizeof(tmp));
    while (n > 0 && dst < end - 1) {
        *dst++ = tmp[--n];
    }
    *dst = '\0';
    return dst;
}

static void build_progress_text(void) {
    char* p = sText;
    char* end = sText + TEXT_BUF_SIZE;
    s32 i;
    s32 count;

    // Day and time. CURRENT_TIME is 0x0000-0xFFFF across 24 hours.
    s32 minutes = (s32)((u32)CURRENT_TIME * (24 * 60) / 0x10000);
    p = append_str(p, end, "Day ");
    p = append_int(p, end, CURRENT_DAY);
    p = append_str(p, end, ", ");
    p = append_int(p, end, minutes / 60);
    p = append_str(p, end, (minutes % 60) < 10 ? ":0" : ":");
    p = append_int(p, end, minutes % 60);
    p = append_str(p, end, "\n\n");

    // Boss remains.
    count = 0;
    for (i = 0; i < 4; i++) {
        if (CHECK_QUEST_ITEM(QUEST_REMAINS_ODOLWA + i)) {
            count++;
        }
    }
    p = append_str(p, end, "Boss remains: ");
    p = append_int(p, end, count);
    p = append_str(p, end, "/4");
    if (count < 4) {
        p = append_str(p, end, "  (missing:");
        for (i = 0; i < 4; i++) {
            if (!CHECK_QUEST_ITEM(QUEST_REMAINS_ODOLWA + i)) {
                p = append_str(p, end, " ");
                p = append_str(p, end, sRemainNames[i]);
            }
        }
        p = append_str(p, end, ")");
    }
    p = append_str(p, end, "\n");

    // Masks.
    count = 0;
    for (i = 0; i < ARRAY_COUNT(sMasks); i++) {
        if (gSaveContext.save.saveInfo.inventory.items[sMasks[i].slot] != ITEM_NONE) {
            count++;
        }
    }
    p = append_str(p, end, "Masks: ");
    p = append_int(p, end, count);
    p = append_str(p, end, "/24\n");

    // Songs.
    count = 0;
    for (i = 0; i < ARRAY_COUNT(sSongs); i++) {
        if (CHECK_QUEST_ITEM(sSongs[i].quest)) {
            count++;
        }
    }
    p = append_str(p, end, "Songs: ");
    p = append_int(p, end, count);
    p = append_str(p, end, "/10\n");

    // Pieces of heart currently held toward the next container (0-3).
    p = append_str(p, end, "Heart pieces toward next heart: ");
    p = append_int(p, end, (s32)GET_QUEST_HEART_PIECE_COUNT);
    p = append_str(p, end, "/4\n\n");

    // Stray fairies per temple. Indices 0-3 are Woodfall, Snowhead, Great Bay, Stone Tower.
    p = append_str(p, end, "Stray fairies:\n");
    for (i = 0; i < 4; i++) {
        p = append_str(p, end, "  ");
        p = append_str(p, end, sTempleNames[i]);
        p = append_str(p, end, ": ");
        p = append_int(p, end, gSaveContext.save.saveInfo.inventory.strayFairies[i]);
        p = append_str(p, end, "/15\n");
    }

    // Missing masks, so the panel already answers "what's left?".
    p = append_str(p, end, "\nMasks still missing:\n");
    for (i = 0; i < ARRAY_COUNT(sMasks); i++) {
        if (gSaveContext.save.saveInfo.inventory.items[sMasks[i].slot] == ITEM_NONE) {
            p = append_str(p, end, "  ");
            p = append_str(p, end, sMasks[i].name);
            p = append_str(p, end, "\n");
        }
    }
}

// The UI is HTML-like and collapses newlines, so each line of text gets its own label.
static void apply_text_to_lines(void) {
    char line[128];
    char* src = sText;
    s32 i;
    for (i = 0; i < MAX_LINES; i++) {
        s32 n = 0;
        if (*src == '\0') {
            recompui_set_display(sLines[i], DISPLAY_NONE);
            continue;
        }
        while (*src != '\0' && *src != '\n' && n < (s32)sizeof(line) - 1) {
            line[n++] = *src++;
        }
        while (*src != '\0' && *src != '\n') {
            src++;
        }
        if (*src == '\n') {
            src++;
        }
        line[n] = '\0';
        // Blank lines become a single space so the label keeps its height.
        recompui_set_text(sLines[i], n == 0 ? " " : line);
        recompui_set_display(sLines[i], DISPLAY_BLOCK);
    }
}

static void show_guide(void) {
    build_progress_text();
    recompui_open_context(sContext);
    apply_text_to_lines();
    recompui_close_context(sContext);
    recompui_show_context(sContext);
    sShown = true;
}

static void hide_guide(void) {
    recompui_hide_context(sContext);
    sShown = false;
}

static void on_close_pressed(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        hide_guide();
    }
}

RECOMP_CALLBACK("*", recomp_on_init)
void guide_on_init(void) {
    RecompuiColor dim = { 0, 0, 0, 0.4f * 255 };
    RecompuiColor panel_bg = { 8, 7, 13, 0.92f * 255 };
    RecompuiColor border = { 255, 255, 255, 0.2f * 255 };
    RecompuiColor text_color = { 242, 242, 242, 255 };

    sContext = recompui_create_context();
    recompui_open_context(sContext);

    sRoot = recompui_context_root(sContext);
    recompui_set_position(sRoot, POSITION_ABSOLUTE);
    recompui_set_top(sRoot, 0, UNIT_DP);
    recompui_set_right(sRoot, 0, UNIT_DP);
    recompui_set_bottom(sRoot, 0, UNIT_DP);
    recompui_set_left(sRoot, 0, UNIT_DP);
    recompui_set_width_auto(sRoot);
    recompui_set_height_auto(sRoot);
    recompui_set_padding(sRoot, 48.0f, UNIT_DP);
    recompui_set_background_color(sRoot, &dim);
    recompui_set_flex_direction(sRoot, FLEX_DIRECTION_COLUMN);
    recompui_set_justify_content(sRoot, JUSTIFY_CONTENT_CENTER);
    recompui_set_align_items(sRoot, ALIGN_ITEMS_CENTER);

    sPanel = recompui_create_element(sContext, sRoot);
    recompui_set_display(sPanel, DISPLAY_FLEX);
    recompui_set_flex_direction(sPanel, FLEX_DIRECTION_COLUMN);
    recompui_set_width(sPanel, 100.0f, UNIT_PERCENT);
    recompui_set_max_width(sPanel, 900.0f, UNIT_DP);
    recompui_set_height(sPanel, 100.0f, UNIT_PERCENT);
    recompui_set_padding(sPanel, 24.0f, UNIT_DP);
    recompui_set_gap(sPanel, 16.0f, UNIT_DP);
    recompui_set_border_width(sPanel, 1.1f, UNIT_DP);
    recompui_set_border_radius(sPanel, 16.0f, UNIT_DP);
    recompui_set_border_color(sPanel, &border);
    recompui_set_background_color(sPanel, &panel_bg);

    recompui_create_label(sContext, sPanel, "Termina Guide", LABELSTYLE_LARGE);

    // Scrollable body holding one label per line of text.
    sBody = recompui_create_element(sContext, sPanel);
    recompui_set_display(sBody, DISPLAY_FLEX);
    recompui_set_flex_direction(sBody, FLEX_DIRECTION_COLUMN);
    recompui_set_flex_grow(sBody, 1.0f);
    recompui_set_overflow_y(sBody, OVERFLOW_SCROLL);
    for (s32 i = 0; i < MAX_LINES; i++) {
        sLines[i] = recompui_create_label(sContext, sBody, " ", LABELSTYLE_NORMAL);
        recompui_set_color(sLines[i], &text_color);
        recompui_set_display(sLines[i], DISPLAY_NONE);
    }

    sCloseButton = recompui_create_button(sContext, sPanel, "Close", BUTTONSTYLE_SECONDARY);
    recompui_set_text_align(sCloseButton, TEXT_ALIGN_CENTER);
    recompui_register_callback(sCloseButton, on_close_pressed, NULL);

    recompui_close_context(sContext);
}

static bool combo_pressed(PlayState* play) {
    Input* input = CONTROLLER1(&play->state);
    switch (recomp_get_config_u32("open_combo")) {
        case 1: // L + R
            return CHECK_BTN_ALL(input->cur.button, BTN_L | BTN_R) &&
                   (CHECK_BTN_ALL(input->press.button, BTN_L) || CHECK_BTN_ALL(input->press.button, BTN_R));
        case 2: // D-Pad Down
            return CHECK_BTN_ALL(input->press.button, BTN_DDOWN);
        case 0: // L + D-Pad Up
        default:
            return CHECK_BTN_ALL(input->cur.button, BTN_L) && CHECK_BTN_ALL(input->press.button, BTN_DUP);
    }
}

RECOMP_HOOK("Play_UpdateMain") void guide_on_play_update(PlayState* play) {
    if (combo_pressed(play)) {
        if (sShown) {
            hide_guide();
        } else {
            show_guide();
        }
    }
}
