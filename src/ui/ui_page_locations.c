// Hero's Journal UI: Locations tab.
//
// The table can have hundreds of entries, so the list is "virtual": a fixed pool of LOC_PAGE_SIZE row widgets
// is built once and filled from the filtered index list, a page at a time. Filtering only touches arrays;
// opening the panel computes collected/reachable once per location. Nothing is created or destroyed later.
#include "ui_internal.h"

#define LOC_PAGE_SIZE 12

enum { SHOW_ALL, SHOW_MISSING, SHOW_REACHABLE, SHOW_COUNT };
static const char* sShowNames[SHOW_COUNT] = { "Show: All", "Show: Missing", "Show: Reachable now" };
enum { GROUP_AREA, GROUP_KIND, GROUP_COUNT };
static const char* sGroupNames[GROUP_COUNT] = { "Group: Area", "Group: Type" };

typedef struct LocSlot {
    RecompuiResource header;
    RecompuiResource card;
    RecompuiResource chip;
    RecompuiResource name;
    RecompuiResource sub;
    RecompuiResource infoBtn;
    RecompuiResource trackBtn;
    RecompuiResource details;
    RecompuiResource hint;
    RecompuiResource needs;
    RecompuiResource resets;
    s16 loc;
} LocSlot;

static LocSlot sSlots[LOC_PAGE_SIZE];
static RecompuiResource sShowBtn;
static RecompuiResource sKindBtn;
static RecompuiResource sGroupBtn;
static RecompuiResource sSummary;
static RecompuiResource sEmpty;
static RecompuiResource sPrevBtn;
static RecompuiResource sNextBtn;
static RecompuiResource sPageLabel;

static s32 sCount = 0;
static s16* sOrder[GROUP_COUNT];
static s16* sAreaKey;  // index of the first location with the same area text
static s16* sFiltered;
static u8* sCollected;
static u8* sReachable;
static s32 sFilteredCount = 0;

static s32 sShow = SHOW_MISSING;
static s32 sKind = -1; // -1 = all types
static s32 sGroup = GROUP_AREA;
static s32 sPage = 0;
static s32 sExpanded = -1; // location index whose details are open

static s32 group_key(s32 loc) {
    return (sGroup == GROUP_AREA) ? sAreaKey[loc] : gGuideLocations[loc].kind;
}

static void apply_filter(void) {
    s32 i;
    sFilteredCount = 0;
    for (i = 0; i < sCount; i++) {
        s32 loc = sOrder[sGroup][i];
        const GuideLocation* l = &gGuideLocations[loc];
        if (sKind >= 0 && l->kind != sKind) {
            continue;
        }
        if (sShow == SHOW_MISSING && sCollected[loc]) {
            continue;
        }
        if (sShow == SHOW_REACHABLE && (sCollected[loc] || !sReachable[loc])) {
            continue;
        }
        sFiltered[sFilteredCount++] = (s16)loc;
    }
}

static s32 page_count(void) {
    s32 pages = (sFilteredCount + LOC_PAGE_SIZE - 1) / LOC_PAGE_SIZE;
    return (pages < 1) ? 1 : pages;
}

static void fill_track_button(LocSlot* slot) {
    bool tracked = (gGuideTarget.type == TARGET_LOCATION) && (gGuideTarget.index == slot->loc);
    recompui_set_text(slot->trackBtn, tracked ? "Tracking" : "Track");
    recompui_set_border_color(slot->card, tracked ? &kUiAccent : &kUiBorder);
    recompui_set_background_color(slot->card, tracked ? &kUiCardHi : &kUiCard);
}

static void fill_details(LocSlot* slot) {
    const GuideLocation* l = &gGuideLocations[slot->loc];
    char buf[256];
    bool open = (sExpanded == slot->loc);

    ui_set_shown(slot->details, open, DISPLAY_FLEX);
    recompui_set_text(slot->infoBtn, open ? "Hide" : "Info");
    if (!open) {
        return;
    }
    recompui_set_text(slot->hint, (l->hint != NULL && l->hint[0] != '\0') ? l->hint : "No hint yet.");
    if (sCollected[slot->loc]) {
        recompui_set_text(slot->needs, "Collected.");
        recompui_set_color(slot->needs, &kUiGood);
    } else if (gUiCapsValid) {
        ui_req_text(buf, buf + sizeof(buf), &l->req, &gUiCaps);
        recompui_set_text(slot->needs, buf);
        recompui_set_color(slot->needs, sReachable[slot->loc] ? &kUiGood : &kUiWarn);
    }
    ui_set_shown(slot->resets, !l->persistsCycle, DISPLAY_BLOCK);
}

static void fill_page(void) {
    char buf[192];
    char* end = buf + sizeof(buf);
    char* p;
    s32 pages = page_count();
    s32 i;
    s32 prevKey = -1;

    if (sPage >= pages) {
        sPage = pages - 1;
    }
    if (sPage < 0) {
        sPage = 0;
    }

    for (i = 0; i < LOC_PAGE_SIZE; i++) {
        LocSlot* slot = &sSlots[i];
        s32 idx = sPage * LOC_PAGE_SIZE + i;
        const GuideLocation* l;
        s32 key;

        if (idx >= sFilteredCount) {
            slot->loc = -1;
            ui_set_shown(slot->header, false, DISPLAY_BLOCK);
            ui_set_shown(slot->card, false, DISPLAY_FLEX);
            continue;
        }
        slot->loc = sFiltered[idx];
        l = &gGuideLocations[slot->loc];

        // Group header when the group changes (and on the first row of every page).
        key = group_key(slot->loc);
        if (i == 0 || key != prevKey) {
            recompui_set_text(slot->header, (sGroup == GROUP_AREA) ? ((l->area != NULL) ? l->area : "Other")
                                                                   : ui_kind_name(l->kind));
            ui_set_shown(slot->header, true, DISPLAY_BLOCK);
        } else {
            ui_set_shown(slot->header, false, DISPLAY_BLOCK);
        }
        prevKey = key;

        ui_set_shown(slot->card, true, DISPLAY_FLEX);
        recompui_set_text(slot->name, l->name);

        p = ui_str(buf, end, ui_kind_short(l->kind));
        if (l->area != NULL && l->area[0] != '\0') {
            p = ui_str(p, end, "  -  ");
            ui_str(p, end, l->area);
        }
        recompui_set_text(slot->sub, buf);

        if (l->checkType == CHECK_NONE) {
            ui_chip_set(slot->chip, "?", &kUiMuted);
        } else if (sCollected[slot->loc]) {
            ui_chip_set(slot->chip, "GOT", &kUiGood);
        } else if (sReachable[slot->loc]) {
            ui_chip_set(slot->chip, "GO", &kUiAccent);
        } else {
            ui_chip_set(slot->chip, "LOCKED", &kUiMuted);
        }
        recompui_set_color(slot->name, sCollected[slot->loc] ? &kUiDim : &kUiText);

        fill_track_button(slot);
        fill_details(slot);
    }

    ui_set_shown(sEmpty, sFilteredCount == 0, DISPLAY_BLOCK);
    {
        RecompuiResource btns[LOC_PAGE_SIZE];
        s32 nb = 0;
        for (i = 0; i < LOC_PAGE_SIZE; i++) {
            if (sSlots[i].loc >= 0) {
                btns[nb++] = sSlots[i].trackBtn;
                recompui_set_nav(sSlots[i].infoBtn, NAVDIRECTION_RIGHT, sSlots[i].trackBtn);
                recompui_set_nav(sSlots[i].trackBtn, NAVDIRECTION_LEFT, sSlots[i].infoBtn);
            }
        }
        recompui_set_nav(sShowBtn, NAVDIRECTION_RIGHT, sKindBtn);
        recompui_set_nav(sKindBtn, NAVDIRECTION_LEFT, sShowBtn);
        recompui_set_nav(sKindBtn, NAVDIRECTION_RIGHT, sGroupBtn);
        recompui_set_nav(sGroupBtn, NAVDIRECTION_LEFT, sKindBtn);
        ui_nav_chain(sShowBtn, btns, nb, sNextBtn);
        if (nb > 0) {
            recompui_set_nav(sKindBtn, NAVDIRECTION_DOWN, btns[0]);
            recompui_set_nav(sGroupBtn, NAVDIRECTION_DOWN, btns[0]);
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

static void update_summary(void) {
    char buf[192];
    char* end = buf + sizeof(buf);
    char* p;
    s32 i;
    s32 trackable = 0;
    s32 got = 0;
    s32 reachable = 0;

    for (i = 0; i < sCount; i++) {
        if (gGuideLocations[i].checkType != CHECK_NONE) {
            trackable++;
            if (sCollected[i]) {
                got++;
            }
        }
        if (!sCollected[i] && sReachable[i]) {
            reachable++;
        }
    }
    p = ui_int(buf, end, got);
    p = ui_str(p, end, " / ");
    p = ui_int(p, end, trackable);
    p = ui_str(p, end, " found,  ");
    p = ui_int(p, end, reachable);
    p = ui_str(p, end, " you can get now,  ");
    p = ui_int(p, end, sFilteredCount);
    ui_str(p, end, " listed");
    recompui_set_text(sSummary, buf);
}

static void refilter(void) {
    apply_filter();
    sPage = 0;
    sExpanded = -1;
    fill_page();
    update_summary();
}

static void on_show(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        sShow = (sShow + 1) % SHOW_COUNT;
        recompui_set_text(sShowBtn, sShowNames[sShow]);
        Audio_PlaySfx(NA_SE_SY_CURSOR);
        refilter();
    }
}

static void set_kind_button_text(void) {
    char buf[64];
    char* p = ui_str(buf, buf + sizeof(buf), "Type: ");
    ui_str(p, buf + sizeof(buf), (sKind < 0) ? "All" : ui_kind_name(sKind));
    recompui_set_text(sKindBtn, buf);
}

static void on_kind(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        sKind++;
        if (sKind >= LOC_KIND_COUNT) {
            sKind = -1;
        }
        set_kind_button_text();
        Audio_PlaySfx(NA_SE_SY_CURSOR);
        refilter();
    }
}

static void on_group(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        sGroup = (sGroup + 1) % GROUP_COUNT;
        recompui_set_text(sGroupBtn, sGroupNames[sGroup]);
        Audio_PlaySfx(NA_SE_SY_CURSOR);
        refilter();
    }
}

static void on_page(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 next = sPage + UI_FROM_USERDATA(userdata) - 1; // userdata 0 = prev, 2 = next
        if (next >= 0 && next < page_count()) {
            sPage = next;
            sExpanded = -1;
            Audio_PlaySfx(NA_SE_SY_CURSOR);
            fill_page();
        }
    }
}

static void on_info(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 i = UI_FROM_USERDATA(userdata);
        s32 j;
        if (i < 0 || i >= LOC_PAGE_SIZE || sSlots[i].loc < 0) {
            return;
        }
        sExpanded = (sExpanded == sSlots[i].loc) ? -1 : sSlots[i].loc;
        for (j = 0; j < LOC_PAGE_SIZE; j++) {
            if (sSlots[j].loc >= 0) {
                fill_details(&sSlots[j]);
            }
        }
        Audio_PlaySfx(NA_SE_SY_CURSOR);
    }
}

static void on_track(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 i = UI_FROM_USERDATA(userdata);
        s16 loc;
        if (i < 0 || i >= LOC_PAGE_SIZE || sSlots[i].loc < 0) {
            return;
        }
        loc = sSlots[i].loc;
        if (gGuideTarget.type == TARGET_LOCATION && gGuideTarget.index == loc) {
            ui_set_target(TARGET_NONE, -1);
            Audio_PlaySfx(NA_SE_SY_CANCEL);
        } else {
            ui_set_target(TARGET_LOCATION, loc);
            Audio_PlaySfx(NA_SE_SY_DECIDE);
        }
        ui_panel_refresh_tracking();
        ui_locations_refresh_track_buttons();
    }
}

void ui_locations_refresh_track_buttons(void) {
    s32 i;
    for (i = 0; i < LOC_PAGE_SIZE; i++) {
        if (sSlots[i].loc >= 0) {
            fill_track_button(&sSlots[i]);
        }
    }
}

// Orders: by area keeps the data table's order of first appearance of each area; by type follows GuideLocKind.
static void build_orders(void) {
    s32 i;
    s32 j;
    s32 n = 0;
    s32 k;

    for (i = 0; i < sCount; i++) {
        sAreaKey[i] = (s16)i;
        for (j = 0; j < i; j++) {
            if (sAreaKey[j] == j && ui_strcmp(gGuideLocations[i].area, gGuideLocations[j].area) == 0) {
                sAreaKey[i] = (s16)j;
                break;
            }
        }
    }
    for (i = 0; i < sCount; i++) {
        if (sAreaKey[i] != i) {
            continue;
        }
        for (j = i; j < sCount; j++) {
            if (sAreaKey[j] == i) {
                sOrder[GROUP_AREA][n++] = (s16)j;
            }
        }
    }

    n = 0;
    for (k = 0; k <= LOC_KIND_COUNT; k++) {
        for (i = 0; i < sCount; i++) {
            s32 kind = gGuideLocations[i].kind;
            if (kind >= LOC_KIND_COUNT) {
                kind = LOC_KIND_COUNT; // unknown kinds go last
            }
            if (kind == k) {
                sOrder[GROUP_KIND][n++] = (s16)i;
            }
        }
    }
}

void ui_locations_build(RecompuiContext ctx, RecompuiResource page) {
    RecompuiResource filterRow;
    RecompuiResource list;
    RecompuiResource pager;
    RecompuiResource spacer;
    s32 i;

    sCount = (gGuideLocationCount > 0) ? gGuideLocationCount : 0;
    if (sCount > 0x7FFF) {
        sCount = 0x7FFF;
    }
    {
        s32 n = (sCount > 0) ? sCount : 1;
        sOrder[GROUP_AREA] = recomp_alloc(sizeof(s16) * n);
        sOrder[GROUP_KIND] = recomp_alloc(sizeof(s16) * n);
        sAreaKey = recomp_alloc(sizeof(s16) * n);
        sFiltered = recomp_alloc(sizeof(s16) * n);
        sCollected = recomp_alloc(n);
        sReachable = recomp_alloc(n);
        for (i = 0; i < n; i++) {
            sCollected[i] = 0;
            sReachable[i] = 0;
        }
    }
    build_orders();

    filterRow = ui_row(ctx, page, 10.0f);
    recompui_set_flex_shrink(filterRow, 0.0f);
    sShowBtn = ui_button(ctx, filterRow, sShowNames[sShow], BUTTONSTYLE_SECONDARY, on_show, NULL);
    recompui_set_min_width(sShowBtn, 330.0f, UNIT_DP);
    sKindBtn = ui_button(ctx, filterRow, "Type: All", BUTTONSTYLE_SECONDARY, on_kind, NULL);
    recompui_set_min_width(sKindBtn, 330.0f, UNIT_DP);
    sGroupBtn = ui_button(ctx, filterRow, sGroupNames[sGroup], BUTTONSTYLE_SECONDARY, on_group, NULL);
    recompui_set_min_width(sGroupBtn, 240.0f, UNIT_DP);
    set_kind_button_text();

    sSummary = ui_label(ctx, page, " ", LABELSTYLE_SMALL, &kUiDim);
    recompui_set_flex_shrink(sSummary, 0.0f);

    list = ui_col(ctx, page, 8.0f);
    ui_scroll_area(list);
    recompui_set_padding_right(list, 8.0f, UNIT_DP);

    sEmpty = ui_label(ctx, list, "Nothing matches these filters.", LABELSTYLE_NORMAL, &kUiDim);
    recompui_set_display(sEmpty, DISPLAY_NONE);

    for (i = 0; i < LOC_PAGE_SIZE; i++) {
        LocSlot* slot = &sSlots[i];
        RecompuiResource row;
        RecompuiResource text;

        slot->loc = -1;
        slot->header = ui_label(ctx, list, " ", LABELSTYLE_ANNOTATION, NULL);
        recompui_set_margin_top(slot->header, 10.0f, UNIT_DP);
        recompui_set_flex_shrink(slot->header, 0.0f);

        slot->card = ui_col(ctx, list, 8.0f);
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
        slot->infoBtn = ui_button(ctx, row, "Info", BUTTONSTYLE_SECONDARY, on_info, UI_USERDATA(i));
        slot->trackBtn = ui_button(ctx, row, "Track", BUTTONSTYLE_PRIMARY, on_track, UI_USERDATA(i));
        recompui_set_min_width(slot->trackBtn, 180.0f, UNIT_DP);

        slot->details = ui_col(ctx, slot->card, 6.0f);
        recompui_set_padding_left(slot->details, 98.0f, UNIT_DP);
        recompui_set_padding_bottom(slot->details, 4.0f, UNIT_DP);
        slot->hint = ui_label(ctx, slot->details, " ", LABELSTYLE_SMALL, &kUiText);
        slot->needs = ui_label(ctx, slot->details, " ", LABELSTYLE_SMALL, &kUiWarn);
        slot->resets = ui_label(ctx, slot->details, "Resets when you play the Song of Time.", LABELSTYLE_SMALL,
                                &kUiDim);
        recompui_set_display(slot->details, DISPLAY_NONE);

        recompui_set_display(slot->header, DISPLAY_NONE);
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

void ui_locations_refresh(PlayState* play) {
    s32 i;
    if (!gUiCapsValid) {
        guide_compute_caps(play, &gUiCaps);
        gUiCapsValid = true;
    }
    for (i = 0; i < sCount; i++) {
        const GuideLocation* l = &gGuideLocations[i];
        sCollected[i] = (l->checkType != CHECK_NONE) && guide_location_collected(play, l);
        sReachable[i] = guide_location_reachable(l, &gUiCaps);
    }
    // Keep the page and the open row if the list is unchanged (e.g. reopening the guide).
    {
        s32 keepPage = sPage;
        s32 keepExpanded = sExpanded;
        apply_filter();
        sPage = keepPage;
        sExpanded = keepExpanded;
    }
    fill_page();
    update_summary();
}

RecompuiResource ui_locations_first_control(void) {
    return sShowBtn;
}
