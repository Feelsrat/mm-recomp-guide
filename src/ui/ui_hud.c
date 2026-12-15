// Hero's Journal UI: the on-screen objective line and the "L  Guide" prompt in the pause menu.
//
// Its own recompui context that captures neither input nor mouse, so the game keeps all controls (and touch
// controls keep working). The line sits at the top centre: the MM HUD uses the top-left (hearts, magic),
// top-right (B/C/A buttons), bottom-left (rupees, keys), bottom-right (minimap) and bottom-centre (clock).
// The context is only shown while something in it is visible, and hidden for cutscenes, textboxes,
// transitions, the pause menu and while the guide panel is open.
#include "ui_internal.h"

static RecompuiContext sCtx;
static RecompuiResource sLine;
static RecompuiResource sLineText;
static RecompuiResource sPrompt;
static bool sShown = false;
static bool sLineShown = false;
static bool sPromptShown = false;
static bool sDirty = true;
static u32 sTimer = 0;
static char sCache[160];
static RecompuiResource sDebugPill;
static RecompuiResource sDebugText;
static bool sDebugShown = false;
static u32 sDebugTimer = 0;

void ui_hud_init(void) {
    const RecompuiColor pillBg = { 8, 7, 13, 190 };
    RecompuiResource root;
    RecompuiResource tag;

    sCtx = recompui_create_context();
    recompui_open_context(sCtx);
    recompui_set_context_captures_input(sCtx, 0);
    recompui_set_context_captures_mouse(sCtx, 0);

    root = recompui_context_root(sCtx);
    recompui_set_position(root, POSITION_ABSOLUTE);
    recompui_set_top(root, 0, UNIT_DP);
    recompui_set_right(root, 0, UNIT_DP);
    recompui_set_bottom(root, 0, UNIT_DP);
    recompui_set_left(root, 0, UNIT_DP);
    recompui_set_width_auto(root);
    recompui_set_height_auto(root);
    recompui_set_display(root, DISPLAY_FLEX);
    recompui_set_flex_direction(root, FLEX_DIRECTION_COLUMN);
    recompui_set_align_items(root, ALIGN_ITEMS_CENTER);
    recompui_set_padding_top(root, 22.0f, UNIT_DP);

    // Objective pill, top centre, at most a third of the screen wide so it stays clear of hearts and buttons.
    sLine = ui_row(sCtx, root, 12.0f);
    recompui_set_max_width(sLine, 34.0f, UNIT_PERCENT);
    recompui_set_padding_top(sLine, 8.0f, UNIT_DP);
    recompui_set_padding_bottom(sLine, 8.0f, UNIT_DP);
    recompui_set_padding_left(sLine, 14.0f, UNIT_DP);
    recompui_set_padding_right(sLine, 16.0f, UNIT_DP);
    recompui_set_border_radius(sLine, 12.0f, UNIT_DP);
    recompui_set_border_left_width(sLine, 4.0f, UNIT_DP);
    recompui_set_border_left_color(sLine, &kUiAccent);
    recompui_set_background_color(sLine, &pillBg);
    tag = ui_label(sCtx, sLine, ">", LABELSTYLE_SMALL, &kUiAccent);
    recompui_set_font_weight(tag, 700);
    recompui_set_flex_shrink(tag, 0.0f);
    sLineText = ui_label(sCtx, sLine, " ", LABELSTYLE_SMALL, &kUiText);
    recompui_set_min_width(sLineText, 0.0f, UNIT_DP);
    recompui_set_display(sLine, DISPLAY_NONE);
    sCache[0] = '\0';

    // Pause prompt, top-left, to the right of the Android touch overlay's L button (which sits in the corner,
    // 16dp + 100dp wide in touchcontrol_overlay.xml) and left of the pause screen's 4:3 area.
    sPrompt = ui_row(sCtx, root, 10.0f);
    recompui_set_position(sPrompt, POSITION_ABSOLUTE);
    recompui_set_left(sPrompt, 14.0f, UNIT_PERCENT);
    recompui_set_top(sPrompt, 4.0f, UNIT_PERCENT);
    recompui_set_padding_top(sPrompt, 8.0f, UNIT_DP);
    recompui_set_padding_bottom(sPrompt, 8.0f, UNIT_DP);
    recompui_set_padding_left(sPrompt, 12.0f, UNIT_DP);
    recompui_set_padding_right(sPrompt, 16.0f, UNIT_DP);
    recompui_set_border_radius(sPrompt, 12.0f, UNIT_DP);
    recompui_set_background_color(sPrompt, &pillBg);
    {
        RecompuiResource key = ui_chip(sCtx, sPrompt, "L");
        recompui_set_min_width(key, 44.0f, UNIT_DP);
        ui_chip_set(key, "L", &kUiAccent);
        ui_label(sCtx, sPrompt, "Guide", LABELSTYLE_NORMAL, &kUiText);
    }
    recompui_set_display(sPrompt, DISPLAY_NONE);

    // Diagnostics line, bottom-left above the touch controls.
    sDebugPill = ui_row(sCtx, root, 6.0f);
    recompui_set_position(sDebugPill, POSITION_ABSOLUTE);
    recompui_set_left(sDebugPill, 2.0f, UNIT_PERCENT);
    recompui_set_bottom(sDebugPill, 2.0f, UNIT_PERCENT);
    recompui_set_padding(sDebugPill, 6.0f, UNIT_DP);
    recompui_set_border_radius(sDebugPill, 8.0f, UNIT_DP);
    recompui_set_background_color(sDebugPill, &pillBg);
    sDebugText = ui_label(sCtx, sDebugPill, " ", LABELSTYLE_ANNOTATION, &kUiText);
    recompui_set_display(sDebugPill, DISPLAY_NONE);

    recompui_close_context(sCtx);
}

void ui_hud_mark_dirty(void) {
    sDirty = true;
}

void ui_hud_hide(void) {
    sDirty = true;
    if (sShown) {
        recompui_hide_context(sCtx);
        sShown = false;
    }
}

static bool gameplay_is_clear(PlayState* play) {
    return (gSaveContext.gameMode == GAMEMODE_NORMAL) && !IS_PAUSED(&play->pauseCtx) &&
           (play->msgCtx.msgMode == MSGMODE_NONE) && !Play_InCsMode(play) &&
           (CutsceneManager_GetCurrentCsId() == CS_ID_NONE) && (play->transitionTrigger == TRANS_TRIGGER_OFF) &&
           (play->transitionMode == TRANS_MODE_OFF) && (play->gameOverCtx.state == GAMEOVER_INACTIVE) &&
           (gSaveContext.hudVisibility != HUD_VISIBILITY_NONE) &&
           (gSaveContext.hudVisibility != HUD_VISIBILITY_NONE_ALT);
}

void ui_hud_update(PlayState* play, bool panelOpen, bool pausePromptWanted) {
    char buf[160];
    bool hasTarget = false;
    bool wantLine;
    bool wantPrompt;
    bool textChanged = false;

    if (panelOpen) {
        ui_hud_hide();
        sDirty = true;
        return;
    }

    // Diagnostics: refreshed four times a second, independent of the objective line.
    {
        bool wantDebug = gGuideDebug && (gSaveContext.gameMode == GAMEMODE_NORMAL);
        if (wantDebug && (++sDebugTimer >= 15 || !sDebugShown)) {
            sDebugTimer = 0;
            recompui_open_context(sCtx);
            recompui_set_text(sDebugText, guide_world_debug_text(play));
            if (!sDebugShown) {
                ui_set_shown(sDebugPill, true, DISPLAY_FLEX);
                sDebugShown = true;
            }
            recompui_close_context(sCtx);
            if (!sShown) {
                recompui_show_context(sCtx);
                sShown = true;
            }
        } else if (!wantDebug && sDebugShown) {
            recompui_open_context(sCtx);
            ui_set_shown(sDebugPill, false, DISPLAY_FLEX);
            recompui_close_context(sCtx);
            sDebugShown = false;
        }
    }

    wantLine = gUiExtra.hudLine && (gGuideTarget.type != TARGET_NONE) && gameplay_is_clear(play);
    wantPrompt = pausePromptWanted;

    // The objective text needs the data API (quest step, collected state); refresh it twice a second.
    if (wantLine && (sDirty || ++sTimer >= 20)) {
        sTimer = 0;
        sDirty = false;
        hasTarget = ui_target_text(play, buf, sizeof(buf), true);
        if (!hasTarget) {
            wantLine = false;
        } else if (ui_strcmp(buf, sCache) != 0) {
            textChanged = true;
        }
    } else if (wantLine && sCache[0] == '\0') {
        wantLine = false;
    }

    if (!textChanged && wantLine == sLineShown && wantPrompt == sPromptShown &&
        sShown == (wantLine || wantPrompt || sDebugShown)) {
        return;
    }

    if (sShown && !wantLine && !wantPrompt && !sDebugShown) {
        sLineShown = false;
        sPromptShown = false;
        recompui_open_context(sCtx);
        recompui_set_display(sLine, DISPLAY_NONE);
        recompui_set_display(sPrompt, DISPLAY_NONE);
        recompui_close_context(sCtx);
        ui_hud_hide();
        return;
    }

    recompui_open_context(sCtx);
    if (textChanged) {
        ui_strcpy(sCache, sizeof(sCache), buf);
        recompui_set_text(sLineText, buf);
    }
    if (wantLine != sLineShown) {
        ui_set_shown(sLine, wantLine, DISPLAY_FLEX);
        sLineShown = wantLine;
    }
    if (wantPrompt != sPromptShown) {
        ui_set_shown(sPrompt, wantPrompt, DISPLAY_FLEX);
        sPromptShown = wantPrompt;
    }
    recompui_close_context(sCtx);

    if (!sShown && (wantLine || wantPrompt)) {
        recompui_show_context(sCtx);
        sShown = true;
    }
}
