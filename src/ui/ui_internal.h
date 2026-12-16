// Hero's Journal UI: private interface shared by the files in src/ui.
//
// recompui rules this code follows (from Zelda64Recomp src/ui/core/ui_context.cpp and ui_api_events.cpp):
//  - Every element call needs its context opened on this thread; only one context may be open at a time.
//  - Element callbacks run from Graph_UpdateGame with their own context already opened, so callbacks never
//    open a context themselves and never touch another context (they set flags instead).
//  - Showing a shown context or hiding a hidden one is a fatal error, so shown state is tracked here.
//  - A shown context that captures input zeroes the game's controller input; that is what blocks the game
//    while the panel is open.

#ifndef UI_INTERNAL_H
#define UI_INTERNAL_H

#include "modding.h"
#include "global.h"
#include "recomputils.h"
#include "recompconfig.h"
#include "recompui.h"
#include "guide.h"

#define UI_USERDATA(i) ((void*)(u32)(i))
#define UI_FROM_USERDATA(p) ((s32)(u32)(p))

// ---- palette ----
extern const RecompuiColor kUiText;
extern const RecompuiColor kUiDim;
extern const RecompuiColor kUiAccent;
extern const RecompuiColor kUiGood;
extern const RecompuiColor kUiWarn;
extern const RecompuiColor kUiMuted;
extern const RecompuiColor kUiCard;
extern const RecompuiColor kUiCardHi;
extern const RecompuiColor kUiBorder;
extern const RecompuiColor kUiClear;

// ---- strings (no libc) ----
char* ui_str(char* dst, char* end, const char* src);
s32 ui_strlen(const char* s);
char* ui_int(char* dst, char* end, s32 value);
s32 ui_strcmp(const char* a, const char* b);
void ui_strcpy(char* dst, s32 size, const char* src);
const char* ui_kind_name(s32 kind);  // plural, for headers and filters
const char* ui_kind_short(s32 kind); // singular, for rows
const char* ui_cap_name(s32 cap);
// Writes "Needs: X, Y" (the missing caps of the closest alternative) or a "ready" text.
char* ui_req_text(char* dst, char* end, const GuideReq* req, const GuideCaps* caps);
const char* ui_scene_or_anywhere(s16 sceneId);

// ---- element helpers (context must be open) ----
RecompuiResource ui_label(RecompuiContext ctx, RecompuiResource parent, const char* text, RecompuiLabelStyle style,
                          const RecompuiColor* color);
RecompuiResource ui_row(RecompuiContext ctx, RecompuiResource parent, float gap);
RecompuiResource ui_col(RecompuiContext ctx, RecompuiResource parent, float gap);
RecompuiResource ui_card(RecompuiContext ctx, RecompuiResource parent);
RecompuiResource ui_button(RecompuiContext ctx, RecompuiResource parent, const char* text, RecompuiButtonStyle style,
                           RecompuiEventHandler* handler, void* userdata);
RecompuiResource ui_chip(RecompuiContext ctx, RecompuiResource parent, const char* text);
void ui_chip_set(RecompuiResource chip, const char* text, const RecompuiColor* color);
void ui_grow(RecompuiResource r);
void ui_scroll_area(RecompuiResource r);
void ui_set_shown(RecompuiResource r, bool shown, RecompuiDisplay display);
void ui_set_text_if_changed(RecompuiResource r, char* cache, s32 cacheSize, const char* text);

// ---- shared state ----
extern PlayState* gUiPlay;   // valid during gameplay frames, NULL once Play_Destroy ran
extern GuideCaps gUiCaps;    // computed when the panel opens
extern bool gUiCapsValid;

// Settings that are not in GuideSettings (UI only).
typedef struct UiExtraSettings {
    u8 hudLine;      // show the tracked objective line on screen
    u8 pausePrompt;  // show "L  Guide" in the pause menu and open on L
    u8 autoNext;     // follow the What next suggestions automatically when nothing is tracked
} UiExtraSettings;
extern UiExtraSettings gUiExtra;

// Objective text for the current gGuideTarget, e.g. "Find the Deku Princess  -  Woodfall Temple".
// Returns false when nothing is tracked.
bool ui_target_text(PlayState* play, char* buf, s32 size, bool withArea);
void ui_set_target(u8 type, s16 index); // safe from callbacks

// ---- panel (ui_panel.c) ----
void ui_panel_init(void);
void ui_panel_open(PlayState* play);   // context must be closed
void ui_panel_close(void);             // context must be closed
bool ui_panel_is_open(void);
bool ui_panel_close_requested(void);
void ui_panel_refresh_tracking(void);  // panel context must be open
extern RecompuiContext gUiPanelCtx;

// ---- pages ----
void ui_progress_build(RecompuiContext ctx, RecompuiResource page);
void ui_progress_refresh(PlayState* play);
void ui_quests_build(RecompuiContext ctx, RecompuiResource page);
void ui_quests_refresh(PlayState* play);
void ui_locations_build(RecompuiContext ctx, RecompuiResource page);
void ui_locations_refresh(PlayState* play);
void ui_locations_refresh_track_buttons(void);
void ui_next_build(RecompuiContext ctx, RecompuiResource page);
void ui_next_refresh(PlayState* play);
void ui_next_update(PlayState* play);
bool ui_next_auto_active(void);
void ui_next_on_manual_target(void);
void ui_next_on_stop(void);
RecompuiResource ui_next_first_control(void);
RecompuiResource ui_here_first_control(void);
RecompuiResource ui_locations_first_control(void);
// Chains Up/Down controller navigation through the visible buttons, starting below `first`.
void ui_nav_chain(RecompuiResource first, RecompuiResource* buttons, s32 count, RecompuiResource after);
void ui_here_build(RecompuiContext ctx, RecompuiResource page);
void ui_here_refresh(PlayState* play);
void ui_here_refresh_track_buttons(void);
void ui_settings_build(RecompuiContext ctx, RecompuiResource page);
void ui_settings_refresh(void);

// ---- on-screen line and pause prompt (ui_hud.c) ----
void ui_hud_init(void);
void ui_hud_update(PlayState* play, bool panelOpen, bool pausePromptWanted);
void ui_hud_mark_dirty(void);
void ui_hud_hide(void);

#endif
