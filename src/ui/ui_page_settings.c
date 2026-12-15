// Hero's Journal UI: Settings tab. Toggles act on gGuideSettings (read by the world team's markers) and on the
// UI's own options. Defaults come from the mod config; see ui_main.c for how they are synced.
#include "ui_internal.h"

typedef struct ToggleRow {
    const char* name;
    const char* desc;
    u8* value;
    RecompuiResource button;
} ToggleRow;

static ToggleRow sToggles[] = {
    { "On-screen objective", "Shows what you are tracking at the top of the screen.", &gUiExtra.hudLine, 0 },
    { "Open from pause menu", "Press L in the pause menu to open the guide.", &gUiExtra.pausePrompt, 0 },
    { "3D markers", "Marks the tracked objective in the world.", &gGuideSettings.showMarkers, 0 },
    { "Nearby markers", "Also marks other uncollected things near you.", &gGuideSettings.showNearby, 0 },
    { "Reachable only", "Nearby markers only for things you can get now.", &gGuideSettings.reachableOnly, 0 },
    { "Map icons", "Shows icons on the minimap.", &gGuideSettings.showMapIcons, 0 },
};

static RecompuiResource sKindButtons[LOC_KIND_COUNT];

static void set_toggle_text(RecompuiResource button, bool on) {
    recompui_set_text(button, on ? "ON" : "OFF");
    recompui_set_color(button, on ? &kUiGood : &kUiMuted);
}

static void set_kind_text(s32 kind) {
    char buf[64];
    char* p = ui_str(buf, buf + sizeof(buf), ui_kind_name(kind));
    ui_str(p, buf + sizeof(buf), gGuideSettings.kindFilter[kind] ? ": ON" : ": OFF");
    recompui_set_text(sKindButtons[kind], buf);
    recompui_set_color(sKindButtons[kind], gGuideSettings.kindFilter[kind] ? &kUiText : &kUiMuted);
}

static void on_toggle(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 i = UI_FROM_USERDATA(userdata);
        if (i >= 0 && i < ARRAY_COUNT(sToggles)) {
            *sToggles[i].value = !*sToggles[i].value;
            set_toggle_text(sToggles[i].button, *sToggles[i].value);
            ui_hud_mark_dirty();
            Audio_PlaySfx(NA_SE_SY_DECIDE);
        }
    }
}

static void on_kind(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 k = UI_FROM_USERDATA(userdata);
        if (k >= 0 && k < LOC_KIND_COUNT) {
            gGuideSettings.kindFilter[k] = !gGuideSettings.kindFilter[k];
            set_kind_text(k);
            Audio_PlaySfx(NA_SE_SY_DECIDE);
        }
    }
}

void ui_settings_build(RecompuiContext ctx, RecompuiResource page) {
    RecompuiResource scroll = ui_col(ctx, page, 10.0f);
    RecompuiResource card;
    RecompuiResource row = 0;
    s32 i;

    ui_scroll_area(scroll);
    recompui_set_padding_right(scroll, 8.0f, UNIT_DP);

    card = ui_card(ctx, scroll);
    for (i = 0; i < ARRAY_COUNT(sToggles); i++) {
        RecompuiResource line = ui_row(ctx, card, 16.0f);
        RecompuiResource text = ui_col(ctx, line, 4.0f);
        ui_grow(text);
        ui_label(ctx, text, sToggles[i].name, LABELSTYLE_NORMAL, &kUiText);
        ui_label(ctx, text, sToggles[i].desc, LABELSTYLE_SMALL, &kUiDim);
        sToggles[i].button = ui_button(ctx, line, "ON", BUTTONSTYLE_SECONDARY, on_toggle, UI_USERDATA(i));
        recompui_set_min_width(sToggles[i].button, 160.0f, UNIT_DP);
    }

    card = ui_card(ctx, scroll);
    ui_label(ctx, card, "Marker types", LABELSTYLE_ANNOTATION, NULL);
    ui_label(ctx, card, "Which kinds of locations get markers and map icons.", LABELSTYLE_SMALL, &kUiDim);
    for (i = 0; i < LOC_KIND_COUNT; i++) {
        RecompuiResource b;
        if ((i % 3) == 0) {
            row = ui_row(ctx, card, 10.0f);
        }
        b = ui_button(ctx, row, ui_kind_name(i), BUTTONSTYLE_SECONDARY, on_kind, UI_USERDATA(i));
        ui_grow(b);
        recompui_set_padding_left(b, 8.0f, UNIT_DP);
        recompui_set_padding_right(b, 8.0f, UNIT_DP);
        recompui_set_letter_spacing(b, 0.0f, UNIT_DP);
        recompui_set_font_size(b, 24.0f, UNIT_DP);
        sKindButtons[i] = b;
    }
    // Keep the last row's buttons the same width as full rows.
    for (i = LOC_KIND_COUNT; (i % 3) != 0; i++) {
        RecompuiResource pad = recompui_create_element(ctx, row);
        ui_grow(pad);
    }

    card = ui_card(ctx, scroll);
    ui_label(ctx, card, "About these settings", LABELSTYLE_ANNOTATION, NULL);
    ui_label(ctx, card,
             "Changes here last until you close the game. To keep a setting, change it in the Mods menu "
             "(Hero's Journal options), which is also where the open combo is chosen.",
             LABELSTYLE_SMALL, &kUiDim);
}

void ui_settings_refresh(void) {
    s32 i;
    for (i = 0; i < ARRAY_COUNT(sToggles); i++) {
        set_toggle_text(sToggles[i].button, *sToggles[i].value);
    }
    for (i = 0; i < LOC_KIND_COUNT; i++) {
        set_kind_text(i);
    }
}
