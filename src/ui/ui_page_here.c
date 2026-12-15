// Hero's Journal UI: "This area" tab.
//
// Lists every fairy, Gold Skulltula, chest and freestanding heart piece the room scan found in the
// current scene (all rooms, read from the game's own room data), with GOT/MISSING, how far and how high
// it is, and a Track button. Missing ones come first, nearest first. A fixed pool of rows is paged.
#include "ui_internal.h"

#define HERE_PAGE_SIZE 8
#define HERE_MAX 320

enum { HSHOW_MISSING, HSHOW_ALL, HSHOW_COUNT };
static const char* sShowNames[HSHOW_COUNT] = { "Show: Missing", "Show: All" };
enum { HKIND_ALL, HKIND_FAIRY, HKIND_SKULL, HKIND_CHEST, HKIND_COUNT };
static const char* sKindNames[HKIND_COUNT] = { "Type: All", "Type: Stray fairies", "Type: Gold Skulltulas",
                                               "Type: Chests and hearts" };

typedef struct HereSlot {
    RecompuiResource card;
    RecompuiResource chip;
    RecompuiResource name;
    RecompuiResource sub;
    RecompuiResource trackBtn;
    s16 item; // index into sFiltered
} HereSlot;

static HereSlot sSlots[HERE_PAGE_SIZE];
static GuideWorldItem* sItems;
static s16* sFiltered;
static s32 sItemCount = 0;
static s32 sFilteredCount = 0;
static s32 sShow = HSHOW_MISSING;
static s32 sKind = HKIND_ALL;
static s32 sPage = 0;
static RecompuiResource sShowBtn;
static RecompuiResource sKindBtn;
static RecompuiResource sSummary;
static RecompuiResource sEmpty;
static RecompuiResource sPrevBtn;
static RecompuiResource sNextBtn;
static RecompuiResource sPageLabel;

static bool kind_matches(u8 kind) {
    switch (sKind) {
        case HKIND_FAIRY:
            return kind == LOC_STRAY_FAIRY;
        case HKIND_SKULL:
            return kind == LOC_GOLD_SKULLTULA;
        case HKIND_CHEST:
            return (kind != LOC_STRAY_FAIRY) && (kind != LOC_GOLD_SKULLTULA);
        default:
            return true;
    }
}

static void apply_filter(void) {
    s32 i;
    sFilteredCount = 0;
    for (i = 0; i < sItemCount; i++) {
        if (!kind_matches(sItems[i].kind)) {
            continue;
        }
        if (sShow == HSHOW_MISSING && sItems[i].collected) {
            continue;
        }
        sFiltered[sFilteredCount++] = (s16)i;
    }
}

static s32 page_count(void) {
    s32 pages = (sFilteredCount + HERE_PAGE_SIZE - 1) / HERE_PAGE_SIZE;
    return (pages < 1) ? 1 : pages;
}

static void fill_track(HereSlot* slot) {
    bool tracked = (slot->item >= 0) && (gGuideTarget.type == TARGET_WORLD_OBJ) &&
                   (gGuideTarget.index == sItems[sFiltered[slot->item]].index);
    recompui_set_text(slot->trackBtn, tracked ? "Tracking" : "Track");
    recompui_set_border_color(slot->card, tracked ? &kUiAccent : &kUiBorder);
    recompui_set_background_color(slot->card, tracked ? &kUiCardHi : &kUiCard);
}

static void fill_page(void) {
    char buf[160];
    char* end = buf + sizeof(buf);
    char* p;
    s32 pages = page_count();
    s32 i;

    if (sPage >= pages) {
        sPage = pages - 1;
    }
    if (sPage < 0) {
        sPage = 0;
    }
    for (i = 0; i < HERE_PAGE_SIZE; i++) {
        HereSlot* slot = &sSlots[i];
        s32 idx = sPage * HERE_PAGE_SIZE + i;
        GuideWorldItem* it;

        if (idx >= sFilteredCount) {
            slot->item = -1;
            ui_set_shown(slot->card, false, DISPLAY_FLEX);
            continue;
        }
        slot->item = (s16)idx;
        it = &sItems[sFiltered[idx]];
        ui_set_shown(slot->card, true, DISPLAY_FLEX);
        recompui_set_text(slot->name, guide_world_obj_name(it->index));
        recompui_set_color(slot->name, it->collected ? &kUiDim : &kUiText);
        ui_chip_set(slot->chip, it->collected ? "GOT" : "MISSING", it->collected ? &kUiGood : &kUiAccent);

        p = ui_int(buf, end, it->meters);
        p = ui_str(p, end, "m away");
        if (it->dyMeters > 2) {
            p = ui_str(p, end, ",  ");
            p = ui_int(p, end, it->dyMeters);
            p = ui_str(p, end, "m above you");
        } else if (it->dyMeters < -2) {
            p = ui_str(p, end, ",  ");
            p = ui_int(p, end, -it->dyMeters);
            p = ui_str(p, end, "m below you");
        }
        p = ui_str(p, end, "  -  room ");
        ui_int(p, end, it->room);
        recompui_set_text(slot->sub, buf);
        ui_set_shown(slot->trackBtn, !it->collected, DISPLAY_BLOCK);
        fill_track(slot);
    }
    ui_set_shown(sEmpty, sFilteredCount == 0, DISPLAY_BLOCK);
    {
        RecompuiResource btns[HERE_PAGE_SIZE];
        s32 nb = 0;
        for (i = 0; i < HERE_PAGE_SIZE; i++) {
            if (sSlots[i].item >= 0 && !sItems[sFiltered[sSlots[i].item]].collected) {
                btns[nb++] = sSlots[i].trackBtn;
            }
        }
        recompui_set_nav(sShowBtn, NAVDIRECTION_RIGHT, sKindBtn);
        recompui_set_nav(sKindBtn, NAVDIRECTION_LEFT, sShowBtn);
        ui_nav_chain(sShowBtn, btns, nb, sNextBtn);
        if (nb > 0) {
            recompui_set_nav(sKindBtn, NAVDIRECTION_DOWN, btns[0]);
        }
        recompui_set_nav(sPrevBtn, NAVDIRECTION_RIGHT, sNextBtn);
        recompui_set_nav(sNextBtn, NAVDIRECTION_LEFT, sPrevBtn);
        recompui_set_nav(sPrevBtn, NAVDIRECTION_UP, (nb > 0) ? btns[nb - 1] : sShowBtn);
    }

    p = ui_str(buf, end, "Page ");
    p = ui_int(p, end, sPage + 1);
    p = ui_str(p, end, " / ");
    ui_int(p, end, pages);
    recompui_set_text(sPageLabel, buf);
    recompui_set_opacity(sPrevBtn, (sPage > 0) ? 1.0f : 0.35f);
    recompui_set_opacity(sNextBtn, (sPage + 1 < pages) ? 1.0f : 0.35f);
}

static void update_summary(PlayState* play) {
    char buf[200];
    char* end = buf + sizeof(buf);
    char* p = buf;
    s32 total, got;

    buf[0] = '\0';
    if (!guide_world_scan_done()) {
        recompui_set_text(sSummary, "Still reading this area's rooms. Reopen the guide in a moment.");
        return;
    }
    guide_world_count(play, LOC_STRAY_FAIRY, &total, &got);
    if (total > 0) {
        p = ui_str(p, end, "Stray fairies here: ");
        p = ui_int(p, end, got);
        p = ui_str(p, end, " / ");
        p = ui_int(p, end, total);
        p = ui_str(p, end, " found.   ");
    }
    guide_world_count(play, LOC_GOLD_SKULLTULA, &total, &got);
    if (total > 0) {
        p = ui_str(p, end, "Gold Skulltulas here: ");
        p = ui_int(p, end, got);
        p = ui_str(p, end, " / ");
        p = ui_int(p, end, total);
        p = ui_str(p, end, ".");
    }
    if (buf[0] == '\0') {
        ui_str(buf, end, "Everything the game places in this area, read from its room data.");
    }
    recompui_set_text(sSummary, buf);
}

static void on_show(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        sShow = (sShow + 1) % HSHOW_COUNT;
        recompui_set_text(sShowBtn, sShowNames[sShow]);
        Audio_PlaySfx(NA_SE_SY_CURSOR);
        apply_filter();
        sPage = 0;
        fill_page();
    }
}

static void on_kind(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        sKind = (sKind + 1) % HKIND_COUNT;
        recompui_set_text(sKindBtn, sKindNames[sKind]);
        Audio_PlaySfx(NA_SE_SY_CURSOR);
        apply_filter();
        sPage = 0;
        fill_page();
    }
}

static void on_page(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 next = sPage + UI_FROM_USERDATA(userdata) - 1;
        if (next >= 0 && next < page_count()) {
            sPage = next;
            Audio_PlaySfx(NA_SE_SY_CURSOR);
            fill_page();
        }
    }
}

static void on_track(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 i = UI_FROM_USERDATA(userdata);
        s16 objIndex;
        s32 j;

        if (i < 0 || i >= HERE_PAGE_SIZE || sSlots[i].item < 0) {
            return;
        }
        objIndex = sItems[sFiltered[sSlots[i].item]].index;
        if (gGuideTarget.type == TARGET_WORLD_OBJ && gGuideTarget.index == objIndex) {
            ui_set_target(TARGET_NONE, -1);
            Audio_PlaySfx(NA_SE_SY_CANCEL);
        } else {
            ui_set_target(TARGET_WORLD_OBJ, objIndex);
            Audio_PlaySfx(NA_SE_SY_DECIDE);
        }
        ui_panel_refresh_tracking();
        for (j = 0; j < HERE_PAGE_SIZE; j++) {
            if (sSlots[j].item >= 0) {
                fill_track(&sSlots[j]);
            }
        }
        ui_locations_refresh_track_buttons();
    }
}

void ui_here_refresh_track_buttons(void) {
    s32 j;
    for (j = 0; j < HERE_PAGE_SIZE; j++) {
        if (sSlots[j].item >= 0) {
            fill_track(&sSlots[j]);
        }
    }
}

void ui_here_build(RecompuiContext ctx, RecompuiResource page) {
    RecompuiResource filterRow;
    RecompuiResource list;
    RecompuiResource pager;
    RecompuiResource spacer;
    s32 i;

    sItems = recomp_alloc(sizeof(GuideWorldItem) * HERE_MAX);
    sFiltered = recomp_alloc(sizeof(s16) * HERE_MAX);

    filterRow = ui_row(ctx, page, 10.0f);
    recompui_set_flex_shrink(filterRow, 0.0f);
    sShowBtn = ui_button(ctx, filterRow, sShowNames[sShow], BUTTONSTYLE_SECONDARY, on_show, NULL);
    recompui_set_min_width(sShowBtn, 300.0f, UNIT_DP);
    sKindBtn = ui_button(ctx, filterRow, sKindNames[sKind], BUTTONSTYLE_SECONDARY, on_kind, NULL);
    recompui_set_min_width(sKindBtn, 400.0f, UNIT_DP);

    sSummary = ui_label(ctx, page, " ", LABELSTYLE_SMALL, &kUiDim);
    recompui_set_flex_shrink(sSummary, 0.0f);

    list = ui_col(ctx, page, 8.0f);
    ui_scroll_area(list);
    recompui_set_padding_right(list, 8.0f, UNIT_DP);

    sEmpty = ui_label(ctx, list, "Nothing left to find here with these filters.", LABELSTYLE_NORMAL, &kUiDim);
    recompui_set_display(sEmpty, DISPLAY_NONE);

    for (i = 0; i < HERE_PAGE_SIZE; i++) {
        HereSlot* slot = &sSlots[i];
        RecompuiResource row;
        RecompuiResource text;

        slot->item = -1;
        slot->card = ui_col(ctx, list, 6.0f);
        recompui_set_flex_shrink(slot->card, 0.0f);
        recompui_set_padding(slot->card, 10.0f, UNIT_DP);
        recompui_set_padding_left(slot->card, 14.0f, UNIT_DP);
        recompui_set_border_width(slot->card, 1.1f, UNIT_DP);
        recompui_set_border_radius(slot->card, 12.0f, UNIT_DP);
        recompui_set_border_color(slot->card, &kUiBorder);
        recompui_set_background_color(slot->card, &kUiCard);

        row = ui_row(ctx, slot->card, 14.0f);
        slot->chip = ui_chip(ctx, row, "-");
        text = ui_col(ctx, row, 4.0f);
        ui_grow(text);
        slot->name = ui_label(ctx, text, " ", LABELSTYLE_SMALL, &kUiText);
        recompui_set_font_size(slot->name, 24.0f, UNIT_DP);
        recompui_set_line_height(slot->name, 28.0f, UNIT_DP);
        recompui_set_font_weight(slot->name, 700);
        slot->sub = ui_label(ctx, text, " ", LABELSTYLE_SMALL, &kUiDim);
        slot->trackBtn = ui_button(ctx, row, "Track", BUTTONSTYLE_PRIMARY, on_track, UI_USERDATA(i));
        recompui_set_min_width(slot->trackBtn, 180.0f, UNIT_DP);
        recompui_set_display(slot->card, DISPLAY_NONE);
    }

    pager = ui_row(ctx, page, 12.0f);
    recompui_set_flex_shrink(pager, 0.0f);
    sPrevBtn = ui_button(ctx, pager, "Previous", BUTTONSTYLE_SECONDARY, on_page, UI_USERDATA(0));
    spacer = recompui_create_element(ctx, pager);
    ui_grow(spacer);
    sPageLabel = ui_label(ctx, pager, "Page 1 / 1", LABELSTYLE_SMALL, &kUiDim);
    recompui_set_flex_shrink(sPageLabel, 0.0f);
    spacer = recompui_create_element(ctx, pager);
    ui_grow(spacer);
    sNextBtn = ui_button(ctx, pager, "Next", BUTTONSTYLE_SECONDARY, on_page, UI_USERDATA(2));
}

void ui_here_refresh(PlayState* play) {
    if (sItems == NULL || sFiltered == NULL) {
        return;
    }
    sItemCount = guide_world_list(play, sItems, HERE_MAX);
    apply_filter();
    fill_page();
    update_summary(play);
}

RecompuiResource ui_here_first_control(void) {
    return sShowBtn;
}
