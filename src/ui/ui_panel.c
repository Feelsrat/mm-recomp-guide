// Hero's Journal UI: the guide panel frame (tabs, tracking bar, close button).
// Everything is built once at init; opening only refreshes texts and visibility.
#include "ui_internal.h"

enum { TAB_NEXT, TAB_PROGRESS, TAB_QUESTS, TAB_HERE, TAB_LOCATIONS, TAB_SETTINGS, TAB_COUNT };

static const char* sTabNames[TAB_COUNT] = { "What next", "Progress", "Quests", "This area", "Locations", "Settings" };

RecompuiContext gUiPanelCtx;
static RecompuiResource sTabButtons[TAB_COUNT];
static RecompuiResource sTabBars[TAB_COUNT];
static RecompuiResource sPages[TAB_COUNT];
static RecompuiResource sTrackText;
static RecompuiResource sTrackStop;
static char sTrackCache[160];
static s32 sCurTab = TAB_NEXT;
static RecompuiResource sCloseBtn;
static bool sOpen = false;
static bool sCloseRequested = false;

static void refresh_tab(s32 tab) {
    PlayState* play = gUiPlay;
    if (play == NULL) {
        return;
    }
    switch (tab) {
        case TAB_NEXT:
            ui_next_refresh(play);
            break;
        case TAB_PROGRESS:
            ui_progress_refresh(play);
            break;
        case TAB_QUESTS:
            ui_quests_refresh(play);
            break;
        case TAB_HERE:
            ui_here_refresh(play);
            break;
        case TAB_LOCATIONS:
            ui_locations_refresh(play);
            break;
        case TAB_SETTINGS:
            ui_settings_refresh();
            break;
    }
}

static RecompuiResource page_first_control(s32 tab) {
    switch (tab) {
        case TAB_NEXT:
            return ui_next_first_control();
        case TAB_HERE:
            return ui_here_first_control();
        case TAB_LOCATIONS:
            return ui_locations_first_control();
        default:
            return 0;
    }
}

static void select_tab(s32 tab) {
    s32 i;
    RecompuiResource first;
    sCurTab = tab;
    for (i = 0; i < TAB_COUNT; i++) {
        recompui_set_background_color(sTabBars[i], (i == tab) ? &kUiAccent : &kUiClear);
        ui_set_shown(sPages[i], i == tab, DISPLAY_FLEX);
    }
    refresh_tab(tab);
    // Controller: Down from any tab goes into the open page, Up from the page's first control comes back.
    first = page_first_control(tab);
    for (i = 0; i < TAB_COUNT; i++) {
        if (first != 0) {
            recompui_set_nav(sTabButtons[i], NAVDIRECTION_DOWN, first);
        } else {
            recompui_set_nav_auto(sTabButtons[i], NAVDIRECTION_DOWN);
        }
    }
    if (first != 0) {
        recompui_set_nav(first, NAVDIRECTION_UP, sTabButtons[tab]);
    }
}

static void on_tab(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 tab = UI_FROM_USERDATA(userdata);
        if (tab != sCurTab) {
            Audio_PlaySfx(NA_SE_SY_CURSOR);
            select_tab(tab);
        }
    }
}

static void on_close(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        // Closing changes game state (unfreeze, input), so it is done from guide_ui_update.
        sCloseRequested = true;
    }
}

static void on_stop_tracking(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        ui_set_target(TARGET_NONE, -1);
        Audio_PlaySfx(NA_SE_SY_CANCEL);
        ui_panel_refresh_tracking();
        if (sCurTab == TAB_NEXT && gUiPlay != NULL) {
            ui_next_refresh(gUiPlay);
        }
        ui_locations_refresh_track_buttons();
        ui_here_refresh_track_buttons();
        if (sCurTab == TAB_QUESTS && gUiPlay != NULL) {
            ui_quests_refresh(gUiPlay);
        }
    }
}

void ui_panel_refresh_tracking(void) {
    char buf[160];
    bool tracking = ui_target_text(gUiPlay, buf, sizeof(buf), true);
    if (!tracking) {
        ui_strcpy(buf, sizeof(buf), "Nothing yet. Pick a quest or a location and press Track.");
    }
    ui_set_text_if_changed(sTrackText, sTrackCache, sizeof(sTrackCache), buf);
    recompui_set_color(sTrackText, tracking ? &kUiText : &kUiDim);
    ui_set_shown(sTrackStop, tracking, DISPLAY_BLOCK);
}

void ui_panel_init(void) {
    const RecompuiColor dim = { 0, 0, 0, 150 };
    const RecompuiColor panelBg = { 8, 7, 13, 240 };
    RecompuiResource root;
    RecompuiResource panel;
    RecompuiResource topRow;
    RecompuiResource trackRow;
    RecompuiResource spacer;
    RecompuiResource title;
    s32 i;

    gUiPanelCtx = recompui_create_context();
    recompui_open_context(gUiPanelCtx);
    recompui_set_context_captures_input(gUiPanelCtx, 1);
    recompui_set_context_captures_mouse(gUiPanelCtx, 1);

    root = recompui_context_root(gUiPanelCtx);
    recompui_set_position(root, POSITION_ABSOLUTE);
    recompui_set_top(root, 0, UNIT_DP);
    recompui_set_right(root, 0, UNIT_DP);
    recompui_set_bottom(root, 0, UNIT_DP);
    recompui_set_left(root, 0, UNIT_DP);
    recompui_set_width_auto(root);
    recompui_set_height_auto(root);
    recompui_set_padding(root, 32.0f, UNIT_DP);
    recompui_set_background_color(root, &dim);
    recompui_set_display(root, DISPLAY_FLEX);
    recompui_set_flex_direction(root, FLEX_DIRECTION_COLUMN);
    recompui_set_justify_content(root, JUSTIFY_CONTENT_CENTER);
    recompui_set_align_items(root, ALIGN_ITEMS_CENTER);

    panel = recompui_create_element(gUiPanelCtx, root);
    recompui_set_display(panel, DISPLAY_FLEX);
    recompui_set_flex_direction(panel, FLEX_DIRECTION_COLUMN);
    // 74% wide keeps the panel clear of the Android touch overlay, whose buttons sit in the outer ~13% on
    // each side (L top-left, R/Z top-right, stick and D-pad bottom-left, A/B cluster bottom-right).
    recompui_set_width(panel, 74.0f, UNIT_PERCENT);
    recompui_set_max_width(panel, 1700.0f, UNIT_DP);
    recompui_set_height(panel, 100.0f, UNIT_PERCENT);
    recompui_set_padding(panel, 20.0f, UNIT_DP);
    recompui_set_gap(panel, 12.0f, UNIT_DP);
    recompui_set_border_width(panel, 1.1f, UNIT_DP);
    recompui_set_border_radius(panel, 16.0f, UNIT_DP);
    recompui_set_border_color(panel, &kUiBorder);
    recompui_set_background_color(panel, &panelBg);

    // Top row: tabs first so a controller starts on "Progress" (recompui focuses the first focusable element),
    // then the title and the close button on the right.
    topRow = ui_row(gUiPanelCtx, panel, 10.0f);
    recompui_set_flex_shrink(topRow, 0.0f);
    for (i = 0; i < TAB_COUNT; i++) {
        RecompuiResource tabCol = ui_col(gUiPanelCtx, topRow, 4.0f);
        sTabButtons[i] = ui_button(gUiPanelCtx, tabCol, sTabNames[i], BUTTONSTYLE_SECONDARY, on_tab, UI_USERDATA(i));
        recompui_set_min_width(sTabButtons[i], 130.0f, UNIT_DP);
        sTabBars[i] = recompui_create_element(gUiPanelCtx, tabCol);
        recompui_set_height(sTabBars[i], 5.0f, UNIT_DP);
        recompui_set_border_radius(sTabBars[i], 3.0f, UNIT_DP);
        recompui_set_background_color(sTabBars[i], &kUiClear);
    }
    spacer = recompui_create_element(gUiPanelCtx, topRow);
    ui_grow(spacer);
    title = ui_label(gUiPanelCtx, topRow, "HERO'S JOURNAL", LABELSTYLE_ANNOTATION, NULL);
    recompui_set_flex_shrink(title, 0.0f);
    sCloseBtn = ui_button(gUiPanelCtx, topRow, "Close", BUTTONSTYLE_PRIMARY, on_close, NULL);
    // Controller: Left/Right walks the tabs and ends on Close; Up from a tab also reaches Close.
    for (i = 0; i < TAB_COUNT; i++) {
        if (i > 0) {
            recompui_set_nav(sTabButtons[i], NAVDIRECTION_LEFT, sTabButtons[i - 1]);
        }
        recompui_set_nav(sTabButtons[i], NAVDIRECTION_RIGHT, (i + 1 < TAB_COUNT) ? sTabButtons[i + 1] : sCloseBtn);
        recompui_set_nav(sTabButtons[i], NAVDIRECTION_UP, sCloseBtn);
    }
    recompui_set_nav(sCloseBtn, NAVDIRECTION_LEFT, sTabButtons[TAB_COUNT - 1]);
    recompui_set_nav(sCloseBtn, NAVDIRECTION_DOWN, sTabButtons[TAB_COUNT - 1]);

    // Tracking bar.
    trackRow = ui_row(gUiPanelCtx, panel, 12.0f);
    recompui_set_flex_shrink(trackRow, 0.0f);
    recompui_set_padding_left(trackRow, 16.0f, UNIT_DP);
    recompui_set_padding_right(trackRow, 8.0f, UNIT_DP);
    recompui_set_padding_top(trackRow, 6.0f, UNIT_DP);
    recompui_set_padding_bottom(trackRow, 6.0f, UNIT_DP);
    recompui_set_border_radius(trackRow, 12.0f, UNIT_DP);
    recompui_set_background_color(trackRow, &kUiCardHi);
    recompui_set_min_height(trackRow, 64.0f, UNIT_DP);
    {
        RecompuiResource tag = ui_label(gUiPanelCtx, trackRow, "TRACKING", LABELSTYLE_ANNOTATION, &kUiAccent);
        recompui_set_flex_shrink(tag, 0.0f);
    }
    sTrackText = ui_label(gUiPanelCtx, trackRow, " ", LABELSTYLE_SMALL, &kUiText);
    ui_grow(sTrackText);
    sTrackCache[0] = '\0';
    sTrackStop = ui_button(gUiPanelCtx, trackRow, "Stop", BUTTONSTYLE_SECONDARY, on_stop_tracking, NULL);

    // Pages: each fills the rest of the panel. Hidden ones use display:none.
    for (i = 0; i < TAB_COUNT; i++) {
        sPages[i] = ui_col(gUiPanelCtx, panel, 12.0f);
        recompui_set_flex_grow(sPages[i], 1.0f);
        recompui_set_flex_shrink(sPages[i], 1.0f);
        recompui_set_flex_basis(sPages[i], 0.0f, UNIT_DP);
        recompui_set_min_height(sPages[i], 0.0f, UNIT_DP);
        recompui_set_display(sPages[i], DISPLAY_NONE);
    }
    ui_next_build(gUiPanelCtx, sPages[TAB_NEXT]);
    ui_progress_build(gUiPanelCtx, sPages[TAB_PROGRESS]);
    ui_quests_build(gUiPanelCtx, sPages[TAB_QUESTS]);
    ui_here_build(gUiPanelCtx, sPages[TAB_HERE]);
    ui_locations_build(gUiPanelCtx, sPages[TAB_LOCATIONS]);
    ui_settings_build(gUiPanelCtx, sPages[TAB_SETTINGS]);

    for (i = 0; i < TAB_COUNT; i++) {
        recompui_set_background_color(sTabBars[i], (i == sCurTab) ? &kUiAccent : &kUiClear);
        ui_set_shown(sPages[i], i == sCurTab, DISPLAY_FLEX);
    }

    recompui_close_context(gUiPanelCtx);
}

void ui_panel_open(PlayState* play) {
    if (sOpen) {
        return;
    }
    guide_compute_caps(play, &gUiCaps);
    gUiCapsValid = true;
    sCloseRequested = false;

    recompui_open_context(gUiPanelCtx);
    ui_panel_refresh_tracking();
    select_tab(sCurTab); // refreshes the visible page only; other pages refresh when selected
    recompui_close_context(gUiPanelCtx);

    recompui_show_context(gUiPanelCtx);
    sOpen = true;
}

void ui_panel_close(void) {
    if (!sOpen) {
        return;
    }
    recompui_hide_context(gUiPanelCtx);
    sOpen = false;
    sCloseRequested = false;
}

bool ui_panel_is_open(void) {
    return sOpen;
}

bool ui_panel_close_requested(void) {
    return sCloseRequested;
}
