// Hero's Journal UI: entry points, input handling, freezing the game, settings sync.
//
// Opening the guide
//  - During gameplay: the combo from the mod's config ("open_combo"). The game is frozen with its own
//    frame-advance mechanism (play->frameAdvCtx.enabled, z_play.c Play_UpdateMain / z_pause.c), which skips the
//    whole world update and also stops the clock (z_kankyo.c Environment_UpdateTime checks FrameAdvance_IsEnabled).
//    Controller 2 is always zeroed (z_pause.c note), so frame advance never steps on its own.
//  - In the pause menu: L, shown by a prompt. The pause menu (z_kaleido_scope_NES.c) uses Start/B to close, A,
//    Z/R and D-Pad Left/Right to switch pages and the stick for the cursor; L is unused there (Map_Update only
//    toggles the minimap on L while pauseCtx.state <= PAUSE_STATE_OPENING_2).
//  - While the panel is shown its context captures input, so the game sees no buttons. When it closes, buttons
//    still held (e.g. the A that pressed "Close") are hidden from the game until released.

#include "ui_internal.h"

GuideSettings gGuideSettings = { 1, 1, 0, 1, { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 } };
UiExtraSettings gUiExtra = { 1, 1, 1 };

PlayState* gUiPlay = NULL;
GuideCaps gUiCaps;
bool gUiCapsValid = false;

static bool sInitialized = false;
static bool sFrozeGame = false;
static u16 sSwallowButtons = 0;
static u32 sFrame = 0;
u8 gGuideDebug = 0;

// ---------------------------------------------------------------------------------------------
// Settings: defaults come from the mod config (read-only from code). Each option is re-read every
// half second; when the player changes it in the mod menu the new value is applied. Toggles made in
// the guide's Settings tab last for the session (until the config value changes or the game restarts).
// ---------------------------------------------------------------------------------------------
typedef struct ConfigBinding {
    const char* key;
    u8* target;
    u32 last;
} ConfigBinding;

static ConfigBinding sConfig[] = {
    { "show_markers", &gGuideSettings.showMarkers, 0xFFFFFFFF },
    { "show_nearby", &gGuideSettings.showNearby, 0xFFFFFFFF },
    { "reachable_only", &gGuideSettings.reachableOnly, 0xFFFFFFFF },
    { "map_icons", &gGuideSettings.showMapIcons, 0xFFFFFFFF },
    { "hud_line", &gUiExtra.hudLine, 0xFFFFFFFF },
    { "pause_button", &gUiExtra.pausePrompt, 0xFFFFFFFF },
    { "debug_info", &gGuideDebug, 0xFFFFFFFF },
    { "auto_next", &gUiExtra.autoNext, 0xFFFFFFFF },
};

// All these options are enums whose first choice means "on" (index 0) and second "off" (index 1).
static bool sync_config(void) {
    bool changed = false;
    u32 i;
    for (i = 0; i < ARRAY_COUNT(sConfig); i++) {
        u32 v = recomp_get_config_u32(sConfig[i].key);
        if (v != sConfig[i].last) {
            sConfig[i].last = v;
            *sConfig[i].target = (v == 0) ? 1 : 0;
            changed = true;
        }
    }
    return changed;
}

// ---------------------------------------------------------------------------------------------
// Target
// ---------------------------------------------------------------------------------------------
// "  |  Double Time, from Night 1 00:00" when the target is time-gated.
static void ui_time_suffix(char* p, char* end, const char* name, s16 sceneId) {
    char adv[64];

    if (guide_time_advice(name, adv, sizeof(adv), true) != 0) {
        p = ui_str(p, end, "  |  ");
        p = ui_str(p, end, adv);
    }
    if ((sceneId >= 0) && (guide_place_hours(sceneId, adv, sizeof(adv), true) == 2)) {
        p = ui_str(p, end, "  |  ");
        ui_str(p, end, adv);
    }
}

bool ui_target_text(PlayState* play, char* buf, s32 size, bool withArea) {
    char* p = buf;
    char* end = buf + size;
    buf[0] = '\0';

    if (ui_next_auto_active()) {
        p = ui_str(p, end, "Next: ");
    }

    if (gGuideTarget.type == TARGET_LOCATION && gGuideTarget.index >= 0 && gGuideTarget.index < gGuideLocationCount) {
        const GuideLocation* loc = &gGuideLocations[gGuideTarget.index];
        p = ui_str(p, end, loc->name);
        if (withArea && loc->area != NULL && loc->area[0] != '\0') {
            p = ui_str(p, end, "  -  ");
            p = ui_str(p, end, loc->area);
        }
        if (play != NULL && guide_location_collected(play, loc)) {
            p = ui_str(p, end, "  (got it)");
        } else {
            ui_time_suffix(p, end, loc->name, loc->sceneId);
        }
        return true;
    }
    if (gGuideTarget.type == TARGET_QUEST && gGuideTarget.index >= 0 && gGuideTarget.index < gGuideQuestCount) {
        const GuideQuest* quest = &gGuideQuests[gGuideTarget.index];
        s32 step = (play != NULL) ? guide_quest_current_step(play, quest) : 0;
        if (quest->steps == NULL || step < 0 || step >= quest->stepCount) {
            p = ui_str(p, end, quest->name);
            p = ui_str(p, end, ": complete");
            return true;
        }
        {
            GuideSubStep ss;
            bool sub = (play != NULL) && guide_step_substep(play, &quest->steps[step], &ss);

            p = ui_str(p, end, sub ? ss.title : quest->steps[step].title);
            if (withArea) {
                p = ui_str(p, end, "  -  ");
                p = ui_str(p, end, ui_scene_or_anywhere(sub ? ss.sceneId : quest->steps[step].sceneId));
            }
            ui_time_suffix(p, end, quest->steps[step].title, sub ? ss.sceneId : quest->steps[step].sceneId);
        }
        return true;
    }
    if (gGuideTarget.type == TARGET_WORLD_OBJ) {
        p = ui_str(p, end, guide_world_obj_name(gGuideTarget.index));
        if (withArea) {
            p = ui_str(p, end, "  -  this area");
        }
        return true;
    }
    return false;
}

void ui_set_target(u8 type, s16 index) {
    if (type == TARGET_NONE) {
        ui_next_on_stop();
    } else {
        ui_next_on_manual_target();
    }
    gGuideTarget.type = type;
    gGuideTarget.index = (type == TARGET_NONE) ? -1 : index;
    ui_hud_mark_dirty();
}

// ---------------------------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------------------------
static u16 combo_buttons(void) {
    switch (recomp_get_config_u32("open_combo")) {
        case 1:
            return BTN_L | BTN_R;
        case 2:
            return BTN_DDOWN;
        case 0:
        default:
            return BTN_L | BTN_DUP;
    }
}

// True on the frame the combo completes (all held, at least one of them newly pressed).
static bool combo_pressed(Input* input, u16 combo) {
    return CHECK_BTN_ALL(input->cur.button, combo) && ((input->press.button & combo) != 0);
}

static void hide_buttons_from_game(Input* input, u16 mask) {
    input->cur.button &= ~mask;
    input->press.button &= ~mask;
}

static bool can_open_in_gameplay(PlayState* play) {
    return (gSaveContext.gameMode == GAMEMODE_NORMAL) && !IS_PAUSED(&play->pauseCtx) &&
           (play->transitionTrigger == TRANS_TRIGGER_OFF) && (play->transitionMode == TRANS_MODE_OFF) &&
           (play->gameOverCtx.state == GAMEOVER_INACTIVE);
}

static bool pause_menu_idle(PlayState* play) {
    PauseContext* pauseCtx = &play->pauseCtx;
    return (pauseCtx->state == PAUSE_STATE_MAIN) && (pauseCtx->mainState == PAUSE_MAIN_STATE_IDLE) &&
           !pauseCtx->itemDescriptionOn && (pauseCtx->debugEditor == DEBUG_EDITOR_NONE) &&
           !pauseCtx->bombersNotebookOpen;
}

static void open_panel(PlayState* play, bool fromPause) {
    if (ui_panel_is_open()) {
        return;
    }
    sFrozeGame = !fromPause;
    if (sFrozeGame) {
        play->frameAdvCtx.enabled = true;
    }
    ui_hud_hide();
    ui_panel_open(play);
    Audio_PlaySfx(NA_SE_SY_WIN_OPEN);
}

static void close_panel(PlayState* play, bool playSound) {
    if (!ui_panel_is_open()) {
        return;
    }
    ui_panel_close();
    if (sFrozeGame && play != NULL) {
        play->frameAdvCtx.enabled = false;
    }
    sFrozeGame = false;
    // Whatever is held right now (A on "Close", L, ...) must not reach the game as a new press.
    sSwallowButtons = 0xFFFF;
    ui_hud_mark_dirty();
    if (playSound) {
        Audio_PlaySfx(NA_SE_SY_WIN_CLOSE);
    }
}

// ---------------------------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------------------------
void guide_ui_init(void) {
    if (sInitialized) {
        return;
    }
    sync_config();
    ui_panel_init();
    ui_hud_init();
    sInitialized = true;
}

void guide_ui_toggle(PlayState* play) {
    if (!sInitialized || play == NULL) {
        return;
    }
    gUiPlay = play;
    if (ui_panel_is_open()) {
        close_panel(play, true);
    } else if (IS_PAUSED(&play->pauseCtx)) {
        if (pause_menu_idle(play)) {
            open_panel(play, true);
        }
    } else if (can_open_in_gameplay(play)) {
        open_panel(play, false);
    }
}

void guide_ui_update(PlayState* play) {
    Input* input;
    bool paused;
    bool promptWanted = false;

    if (!sInitialized || play == NULL) {
        return;
    }
    gUiPlay = play;
    input = CONTROLLER1(&play->state);
    sFrame++;

    if ((sFrame % 30) == 0 && sync_config()) {
        ui_hud_mark_dirty();
        if (ui_panel_is_open()) {
            recompui_open_context(gUiPanelCtx);
            ui_settings_refresh();
            recompui_close_context(gUiPanelCtx);
        }
    }

    if (ui_panel_is_open()) {
        if (ui_panel_close_requested()) {
            close_panel(play, true);
        } else if (sFrozeGame) {
            // Keep the world frozen (nothing else in the game turns this on).
            play->frameAdvCtx.enabled = true;
        }
        if (ui_panel_is_open()) {
            ui_hud_update(play, true, false);
            return;
        }
    }

    // Buttons held since the panel closed stay hidden from the game until released.
    if (sSwallowButtons != 0) {
        sSwallowButtons &= input->cur.button;
        hide_buttons_from_game(input, sSwallowButtons);
    }

    if (!IS_PAUSED(&play->pauseCtx)) {
        ui_next_update(play);
    }

    paused = IS_PAUSED(&play->pauseCtx);
    if (paused) {
        promptWanted = gUiExtra.pausePrompt && pause_menu_idle(play);
        if (promptWanted && CHECK_BTN_ALL(input->press.button, BTN_L)) {
            hide_buttons_from_game(input, BTN_L);
            open_panel(play, true);
        }
    } else {
        u16 combo = combo_buttons();
        if (combo_pressed(input, combo) && can_open_in_gameplay(play)) {
            hide_buttons_from_game(input, combo);
            open_panel(play, false);
        }
    }

    ui_hud_update(play, ui_panel_is_open(), promptWanted);
}

// Leaving gameplay (scene change goes through a new PlayState, reset, game over to title): close everything.
RECOMP_HOOK("Play_Destroy") void guide_ui_on_play_destroy(GameState* thisx) {
    PlayState* play = (PlayState*)thisx;
    if (!sInitialized) {
        return;
    }
    if (ui_panel_is_open()) {
        close_panel(play, false);
    }
    if (play != NULL) {
        play->frameAdvCtx.enabled = false;
    }
    sFrozeGame = false;
    ui_hud_hide();
    gUiPlay = NULL;
    gUiCapsValid = false;
}
