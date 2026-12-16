// Hero's Journal UI: "What next" tab and the automatic "follow suggestions" target.
//
// Recommends what to do now to progress, from the live save, in this order:
//   1. the next main-quest step, if you can do it now;
//   2. otherwise the items/songs you are missing for it, where you can get them now;
//   3. things that give a new ability which opens up more checks (most unlocks first);
//   4. re-clearing a temple this cycle, only when that opens something you have not done yet;
//   5. what is left in the area you are standing in (fairies, skulltulas, chests);
//   6. side-quest steps you can do now;
//   7. other checks you can get now, nearest area first.
// Nothing already collected is suggested. Things that reset with the Song of Time (temple fairies, trade
// items) are only suggested when they still lead to a reward you do not have.
#include "ui_internal.h"

#define NEXT_MAX 8

enum {
    WHY_MAIN,
    WHY_FOR_MAIN,
    WHY_UNLOCKS,
    WHY_RECLEAR,
    WHY_HERE,
    WHY_SIDE,
    WHY_ITEM,
};

typedef struct NextRec {
    u8 why;
    u8 type;     // GuideTargetType to track, TARGET_NONE if not trackable
    s16 index;
    s16 count;   // unlock count / things left
    s16 cap;     // cap given or missing
    s16 extra;   // quest index for WHY_FOR_MAIN/WHY_SIDE, location for WHY_RECLEAR
} NextRec;

static NextRec sRecs[NEXT_MAX];
static s32 sRecCount = 0;
static u8* sCollected = NULL;
static u8* sReachable = NULL;
static GuideCaps sCaps;

// Auto-follow state
static bool sAutoActive = false;     // current target was set by the suggestions
static bool sAutoSuppressed = false; // player pressed Stop; resume via the button on this tab
static u32 sAutoTimer = 0;

// ---- UI ----
typedef struct NextCard {
    RecompuiResource card;
    RecompuiResource chip;
    RecompuiResource title;
    RecompuiResource detail;
    RecompuiResource why;
    RecompuiResource trackBtn;
} NextCard;

static NextCard sCards[NEXT_MAX];
static RecompuiResource sAutoBtn;
static RecompuiResource sHeader;
static RecompuiResource sEmpty;

// ------------------------------------------------------------------------------------------------
// Helpers
// ------------------------------------------------------------------------------------------------
static bool str_contains(const char* hay, const char* needle) {
    s32 i, j;
    if (hay == NULL || needle == NULL) {
        return false;
    }
    for (i = 0; hay[i] != '\0'; i++) {
        for (j = 0; needle[j] != '\0' && hay[i + j] == needle[j]; j++) {
        }
        if (needle[j] == '\0') {
            return true;
        }
    }
    return false;
}

static bool rec_exists(u8 type, s16 index) {
    s32 i;
    for (i = 0; i < sRecCount; i++) {
        if (sRecs[i].type == type && sRecs[i].index == index && type != TARGET_NONE) {
            return true;
        }
    }
    return false;
}

static NextRec* rec_add(u8 why, u8 type, s16 index) {
    NextRec* r;
    if (sRecCount >= NEXT_MAX || rec_exists(type, index)) {
        return NULL;
    }
    r = &sRecs[sRecCount++];
    r->why = why;
    r->type = type;
    r->index = index;
    r->count = 0;
    r->cap = -1;
    r->extra = -1;
    return r;
}

// Number of not-collected locations that are not reachable now but would be with `cap` added.
static s32 unlock_count(s32 cap, s16* firstOut) {
    GuideCaps with = sCaps;
    s32 i, n = 0;

    GUIDE_CAP_SET(&with, cap);
    for (i = 0; i < gGuideLocationCount; i++) {
        if (sCollected[i] || sReachable[i]) {
            continue;
        }
        if (guide_location_reachable(&gGuideLocations[i], &with)) {
            if (n == 0 && firstOut != NULL) {
                *firstOut = (s16)i;
            }
            n++;
        }
    }
    return n;
}

// Temple fairy summaries reset each cycle: only worth doing while the Great Fairy reward is missing.
static bool fairy_summary_still_useful(const GuideLocation* l) {
    s32 i;
    for (i = 0; i < gGuideLocationCount; i++) {
        const GuideLocation* r = &gGuideLocations[i];
        if (r->checkType != CHECK_STRAY_FAIRY && r->hint != NULL && str_contains(r->hint, "Return all 15") &&
            l->area != NULL && str_contains(r->hint, l->area)) {
            return !sCollected[i];
        }
    }
    return true;
}

// A time-gated thing whose last window this cycle has passed is not worth suggesting until the next cycle.
static bool too_late(const char* name) {
    char tmp[8];
    return guide_time_advice(name, tmp, sizeof(tmp), true) == 3;
}

static bool worth_suggesting(s32 i) {
    const GuideLocation* l = &gGuideLocations[i];
    if (sCollected[i] || !sReachable[i] || l->checkType == CHECK_NONE || too_late(l->name)) {
        return false;
    }
    if (l->checkType == CHECK_STRAY_FAIRY) {
        return fairy_summary_still_useful(l);
    }
    if (l->checkType == CHECK_SKULL_COUNT) {
        s32 k;
        for (k = 0; k < gGuideLocationCount; k++) {
            const GuideLocation* r = &gGuideLocations[k];
            if (k != i && r->sceneId == l->sceneId && r->checkType != CHECK_SKULL_COUNT && r->persistsCycle &&
                r->hint != NULL && str_contains(r->hint, "Gold Skulltulas")) {
                return !sCollected[k];
            }
        }
    }
    return true;
}

static s32 missing_caps_for(const GuideReq* req, s16* out, s32 max) {
    // Missing caps of the alternative with the fewest missing caps.
    s32 a, t, best = -1, bestMissing = 99, n = 0;
    for (a = 0; a < GUIDE_REQ_ALTS; a++) {
        s32 missing = 0;
        if (req->alt[a][0] == 0) {
            if (a == 0) {
                return 0;
            }
            continue;
        }
        for (t = 0; t < GUIDE_REQ_TERMS && req->alt[a][t] != 0; t++) {
            if (!GUIDE_CAP_HAS(&sCaps, req->alt[a][t] - 1)) {
                missing++;
            }
        }
        if (missing < bestMissing) {
            bestMissing = missing;
            best = a;
        }
    }
    if (best < 0) {
        return 0;
    }
    for (t = 0; t < GUIDE_REQ_TERMS && req->alt[best][t] != 0 && n < max; t++) {
        if (!GUIDE_CAP_HAS(&sCaps, req->alt[best][t] - 1)) {
            out[n++] = req->alt[best][t] - 1;
        }
    }
    return n;
}

static bool rec_has(u8 why, s16 index) {
    s32 i;
    for (i = 0; i < sRecCount; i++) {
        if (sRecs[i].why == why && sRecs[i].index == index) {
            return true;
        }
    }
    return false;
}

// Suggest where to get `cap` for the main quest. If that place cannot be reached yet, suggest what opens it
// instead (a few levels deep), so the list never points at somewhere you cannot get into.
static void suggest_for_cap(s16 cap, s16 step, s32 depth) {
    s32 i;

    if (depth > 3 || GUIDE_CAP_HAS(&sCaps, cap)) {
        return;
    }
    for (i = 0; i < gGuideLocationCount; i++) {
        const GuideLocation* l = &gGuideLocations[i];
        if (sCollected[i] || guide_location_grants_cap(l) != cap) {
            continue;
        }
        if (worth_suggesting(i)) {
            if (!rec_has(WHY_FOR_MAIN, (s16)i)) {
                NextRec* r = rec_add(WHY_FOR_MAIN, TARGET_LOCATION, (s16)i);
                if (r != NULL) {
                    r->cap = cap;
                    r->extra = step;
                }
            }
            return;
        }
        if (!sReachable[i]) {
            s16 missing[GUIDE_REQ_TERMS + 6];
            s32 nm = guide_scene_missing(l->sceneId, &sCaps, missing, 6);
            s32 k;
            nm += missing_caps_for(&l->req, missing + nm, GUIDE_REQ_TERMS);
            for (k = 0; k < nm; k++) {
                if (missing[k] != cap) {
                    suggest_for_cap(missing[k], step, depth + 1);
                }
            }
            return;
        }
    }
}

// ------------------------------------------------------------------------------------------------
// Engine
// ------------------------------------------------------------------------------------------------
static void compute(PlayState* play) {
    s32 i, q;

    sRecCount = 0;
    if (play == NULL || gGuideLocationCount <= 0) {
        return;
    }
    if (sCollected == NULL) {
        sCollected = recomp_alloc(gGuideLocationCount);
        sReachable = recomp_alloc(gGuideLocationCount);
    }
    guide_compute_caps(play, &sCaps);
    for (i = 0; i < gGuideLocationCount; i++) {
        const GuideLocation* l = &gGuideLocations[i];
        sCollected[i] = (l->checkType != CHECK_NONE) && guide_location_collected(play, l);
        sReachable[i] = guide_location_reachable(l, &sCaps);
    }

    // 1-2. Main quest
    if (gGuideQuestCount > 0 && gGuideQuests[0].steps != NULL) {
        const GuideQuest* mq = &gGuideQuests[0];
        s32 step = guide_quest_current_step(play, mq);
        if (step >= 0 && step < mq->stepCount) {
            const GuideQuestStep* s = &mq->steps[step];
            if (guide_step_reachable(s, &sCaps)) {
                rec_add(WHY_MAIN, TARGET_QUEST, 0);
            } else {
                s16 missing[GUIDE_REQ_TERMS + 6];
                // Getting into the region comes first (e.g. the Bow for the icicles before anything up north).
                s32 nm = guide_scene_missing(s->sceneId, &sCaps, missing, 6);
                s32 k;
                nm += missing_caps_for(&s->req, missing + nm, GUIDE_REQ_TERMS);
                for (k = 0; k < nm; k++) {
                    suggest_for_cap(missing[k], (s16)step, 0);
                }
            }
        }
    }

    // 3. New abilities that open up the most (top 2)
    {
        s32 bestIdx[2] = { -1, -1 };
        s32 bestCnt[2] = { 0, 0 };
        for (i = 0; i < gGuideLocationCount; i++) {
            s32 cap;
            s32 cnt;
            if (!worth_suggesting(i)) {
                continue;
            }
            cap = guide_location_grants_cap(&gGuideLocations[i]);
            if (cap < 0 || GUIDE_CAP_HAS(&sCaps, cap)) {
                continue;
            }
            cnt = unlock_count(cap, NULL);
            if (cnt > bestCnt[0]) {
                bestCnt[1] = bestCnt[0];
                bestIdx[1] = bestIdx[0];
                bestCnt[0] = cnt;
                bestIdx[0] = i;
            } else if (cnt > bestCnt[1]) {
                bestCnt[1] = cnt;
                bestIdx[1] = i;
            }
        }
        for (q = 0; q < 2; q++) {
            if (bestIdx[q] >= 0) {
                NextRec* r = rec_add(WHY_UNLOCKS, TARGET_LOCATION, (s16)bestIdx[q]);
                if (r != NULL) {
                    r->count = (s16)bestCnt[q];
                    r->cap = (s16)guide_location_grants_cap(&gGuideLocations[bestIdx[q]]);
                }
            }
        }
    }

    // 4. Re-clear a temple this cycle, only if it opens something not done yet
    {
        static const s16 sCleared[4] = { CAP_WOODFALL_CLEARED, CAP_SNOWHEAD_CLEARED, CAP_GREAT_BAY_CLEARED,
                                         CAP_STONE_TOWER_CLEARED };
        static const s16 sRemains[4] = { CAP_REMAINS_ODOLWA, CAP_REMAINS_GOHT, CAP_REMAINS_GYORG,
                                         CAP_REMAINS_TWINMOLD };
        s32 best = -1, bestCnt = 0;
        s16 bestFirst = -1;
        for (q = 0; q < 4; q++) {
            s16 first = -1;
            s32 cnt;
            if (GUIDE_CAP_HAS(&sCaps, sCleared[q]) || !GUIDE_CAP_HAS(&sCaps, sRemains[q])) {
                continue; // already cleared this cycle, or never beaten (the main quest covers that)
            }
            cnt = unlock_count(sCleared[q], &first);
            if (cnt > bestCnt) {
                bestCnt = cnt;
                best = q;
                bestFirst = first;
            }
        }
        if (best >= 0) {
            NextRec* r = rec_add(WHY_RECLEAR, TARGET_NONE, (s16)best);
            if (r != NULL) {
                r->count = (s16)bestCnt;
                r->extra = bestFirst;
            }
        }
    }

    // 5. What is left right here
    if (guide_world_scan_done()) {
        static GuideWorldItem sItems[64];
        s32 n = guide_world_list(play, sItems, ARRAY_COUNT(sItems));
        s32 left = 0;
        s32 nearest = -1;
        // Skip fairies/skulltulas here when their reward is already yours (no repeat for nothing).
        bool fairiesUseful = true;
        bool skullsUseful = true;
        for (i = 0; i < gGuideLocationCount; i++) {
            const GuideLocation* l = &gGuideLocations[i];
            if (l->sceneId != play->sceneId) {
                continue;
            }
            if (l->checkType == CHECK_STRAY_FAIRY) {
                fairiesUseful = fairy_summary_still_useful(l);
            } else if (l->checkType != CHECK_SKULL_COUNT && l->persistsCycle && sCollected[i] &&
                       l->hint != NULL && str_contains(l->hint, "Gold Skulltulas")) {
                skullsUseful = false; // spider house reward already yours
            }
        }
        for (i = 0; i < n; i++) {
            if ((sItems[i].kind == LOC_STRAY_FAIRY && !fairiesUseful) ||
                (sItems[i].kind == LOC_GOLD_SKULLTULA && !skullsUseful)) {
                continue;
            }
            if (!sItems[i].collected && sItems[i].kind != LOC_CHEST) {
                if (nearest < 0) {
                    nearest = i;
                }
                left++;
            }
        }
        if (nearest >= 0) {
            NextRec* r = rec_add(WHY_HERE, TARGET_WORLD_OBJ, sItems[nearest].index);
            if (r != NULL) {
                r->count = (s16)left;
            }
        }
    }

    // 6. Side quests you can push forward now
    for (q = 1; q < gGuideQuestCount && sRecCount < NEXT_MAX - 1; q++) {
        const GuideQuest* sq = &gGuideQuests[q];
        s32 step = guide_quest_current_step(play, sq);
        if (sq->steps != NULL && step >= 0 && step < sq->stepCount && guide_step_reachable(&sq->steps[step], &sCaps) &&
            !too_late(sq->steps[step].title)) {
            rec_add(WHY_SIDE, TARGET_QUEST, (s16)q);
        }
        if (sRecCount >= 6) {
            break;
        }
    }

    // 7. Fill: reachable checks, this scene first, then masks/hearts/items anywhere
    for (i = 0; i < gGuideLocationCount && sRecCount < NEXT_MAX; i++) {
        if (worth_suggesting(i) && gGuideLocations[i].sceneId == play->sceneId) {
            rec_add(WHY_ITEM, TARGET_LOCATION, (s16)i);
        }
    }
    for (i = 0; i < gGuideLocationCount && sRecCount < NEXT_MAX; i++) {
        if (worth_suggesting(i)) {
            rec_add(WHY_ITEM, TARGET_LOCATION, (s16)i);
        }
    }
}

// ------------------------------------------------------------------------------------------------
// Text
// ------------------------------------------------------------------------------------------------
static const char* sTempleNames[4] = { "Woodfall Temple", "Snowhead Temple", "Great Bay Temple",
                                       "Stone Tower Temple" };

static void enter_tip(char* p, char* end, s16 sceneId) {
    const char* tip = guide_scene_how_to_enter(sceneId, &sCaps);
    char hours[160];
    if (tip != NULL) {
        p = ui_str(p, end, "  Getting there: ");
        p = ui_str(p, end, tip);
    }
    if (guide_place_hours(sceneId, hours, sizeof(hours), false) != 0) {
        p = ui_str(p, end, "  ");
        ui_str(p, end, hours);
    }
}

static void rec_texts(PlayState* play, const NextRec* r, char* title, s32 ts, char* detail, s32 ds, char* why,
                      s32 ws, const char** chip) {
    char* tend = title + ts;
    char* dend = detail + ds;
    char* wend = why + ws;
    char* p;

    title[0] = detail[0] = why[0] = '\0';
    switch (r->why) {
        case WHY_MAIN:
        case WHY_SIDE: {
            const GuideQuest* q = &gGuideQuests[r->index];
            s32 step = guide_quest_current_step(play, q);
            const GuideQuestStep* s = &q->steps[(step >= 0 && step < q->stepCount) ? step : 0];
            GuideSubStep ss;
            bool sub = guide_step_substep(play, s, &ss);
            *chip = (r->why == WHY_MAIN) ? "STORY" : "SIDE";
            ui_str(title, tend, sub ? ss.title : s->title);
            p = detail;
            if (guide_time_advice(s->title, detail, ds - 2, false) != 0) {
                p = ui_str(detail + ui_strlen(detail), dend, " ");
            }
            p = ui_str(p, dend, sub ? ss.detail : ((s->detail != NULL) ? s->detail : ""));
            enter_tip(p, dend, sub ? ss.sceneId : s->sceneId);
            p = ui_str(why, wend, q->name);
            p = ui_str(p, wend, "  -  ");
            if (sub) {
                p = ui_str(p, wend, s->title);
                p = ui_str(p, wend, "  -  ");
            }
            ui_str(p, wend, ui_scene_or_anywhere(sub ? ss.sceneId : s->sceneId));
            break;
        }
        case WHY_FOR_MAIN:
        case WHY_UNLOCKS:
        case WHY_ITEM: {
            const GuideLocation* l = &gGuideLocations[r->index];
            *chip = (r->why == WHY_FOR_MAIN) ? "NEEDED" : (r->why == WHY_UNLOCKS) ? "UNLOCKS" : "GET";
            ui_str(title, tend, l->name);
            p = detail;
            if (guide_time_advice(l->name, detail, ds - 2, false) != 0) {
                p = ui_str(detail + ui_strlen(detail), dend, " ");
            }
            p = ui_str(p, dend, (l->hint != NULL) ? l->hint : "");
            enter_tip(p, dend, l->sceneId);
            if (r->why == WHY_FOR_MAIN) {
                p = ui_str(why, wend, "The story needs ");
                p = ui_str(p, wend, ui_cap_name(r->cap));
                p = ui_str(p, wend, " next.  ");
            } else if (r->why == WHY_UNLOCKS) {
                p = ui_str(why, wend, "Gives ");
                p = ui_str(p, wend, ui_cap_name(r->cap));
                p = ui_str(p, wend, ", which opens ");
                p = ui_int(p, wend, r->count);
                p = ui_str(p, wend, (r->count == 1) ? " more thing.  " : " more things.  ");
            } else {
                p = why;
            }
            ui_str(p, wend, (l->area != NULL) ? l->area : "");
            break;
        }
        case WHY_RECLEAR:
            *chip = "AGAIN";
            p = ui_str(title, tend, "Clear ");
            p = ui_str(p, tend, sTempleNames[r->index]);
            ui_str(p, tend, " again this cycle");
            ui_str(detail, dend,
                   "The Song of Time undid it. Beating the boss again (you can skip straight to it with what you "
                   "already have) is only suggested because it opens something you have not done yet.");
            p = ui_str(why, wend, "Opens ");
            p = ui_int(p, wend, r->count);
            p = ui_str(p, wend, (r->count == 1) ? " thing" : " things");
            if (r->extra >= 0) {
                p = ui_str(p, wend, ", e.g. ");
                ui_str(p, wend, gGuideLocations[r->extra].name);
            }
            break;
        case WHY_HERE:
            *chip = "HERE";
            ui_str(title, tend, guide_world_obj_name(r->index));
            ui_str(detail, dend, "The nearest thing you have not collected in the area you are in.");
            p = ui_int(why, wend, r->count);
            ui_str(p, wend, (r->count == 1) ? " left in this area" : " left in this area");
            break;
    }
}

// ------------------------------------------------------------------------------------------------
// Auto-follow
// ------------------------------------------------------------------------------------------------
bool ui_next_auto_active(void) {
    return sAutoActive && gGuideTarget.type != TARGET_NONE;
}

void ui_next_on_manual_target(void) {
    sAutoActive = false;
}

void ui_next_on_stop(void) {
    sAutoActive = false;
    sAutoSuppressed = true;
}

static void auto_pick(void) {
    s32 i;
    for (i = 0; i < sRecCount; i++) {
        if (sRecs[i].type != TARGET_NONE) {
            if (gGuideTarget.type != sRecs[i].type || gGuideTarget.index != sRecs[i].index) {
                gGuideTarget.type = sRecs[i].type;
                gGuideTarget.index = sRecs[i].index;
                ui_hud_mark_dirty();
            }
            sAutoActive = true;
            return;
        }
    }
}

// Called every gameplay frame from guide_ui_update (panel closed).
void ui_next_update(PlayState* play) {
    if (!gUiExtra.autoNext || sAutoSuppressed) {
        return;
    }
    if (gGuideTarget.type != TARGET_NONE && !sAutoActive) {
        return; // the player chose something themselves
    }
    if (++sAutoTimer < 60) {
        return;
    }
    sAutoTimer = 0;
    compute(play);
    auto_pick();
}

// ------------------------------------------------------------------------------------------------
// Page
// ------------------------------------------------------------------------------------------------
static void fill_cards(PlayState* play);

static void on_track(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 i = UI_FROM_USERDATA(userdata);
        if (i < 0 || i >= sRecCount || sRecs[i].type == TARGET_NONE) {
            return;
        }
        if (gGuideTarget.type == sRecs[i].type && gGuideTarget.index == sRecs[i].index) {
            ui_set_target(TARGET_NONE, -1);
            sAutoSuppressed = true;
            Audio_PlaySfx(NA_SE_SY_CANCEL);
        } else {
            ui_set_target(sRecs[i].type, sRecs[i].index);
            Audio_PlaySfx(NA_SE_SY_DECIDE);
        }
        ui_panel_refresh_tracking();
        if (gUiPlay != NULL) {
            fill_cards(gUiPlay);
        }
    }
}

static void set_auto_text(void) {
    recompui_set_text(sAutoBtn, (gUiExtra.autoNext && !sAutoSuppressed) ? "Auto-follow: On" : "Auto-follow: Off");
}

static void on_auto(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        if (gUiExtra.autoNext && !sAutoSuppressed) {
            sAutoSuppressed = true;
            sAutoActive = false;
        } else {
            gUiExtra.autoNext = 1;
            sAutoSuppressed = false;
            auto_pick();
            ui_panel_refresh_tracking();
        }
        set_auto_text();
        Audio_PlaySfx(NA_SE_SY_CURSOR);
        if (gUiPlay != NULL) {
            fill_cards(gUiPlay);
        }
    }
}

static void fill_cards(PlayState* play) {
    char title[96], detail[640], why[160];
    s32 i;

    for (i = 0; i < NEXT_MAX; i++) {
        NextCard* c = &sCards[i];
        const char* chip = "";
        bool tracked;

        if (i >= sRecCount) {
            ui_set_shown(c->card, false, DISPLAY_FLEX);
            continue;
        }
        rec_texts(play, &sRecs[i], title, sizeof(title), detail, sizeof(detail), why, sizeof(why), &chip);
        ui_set_shown(c->card, true, DISPLAY_FLEX);
        ui_chip_set(c->chip, chip, (i == 0) ? &kUiAccent : &kUiMuted);
        recompui_set_text(c->title, title[0] ? title : " ");
        recompui_set_text(c->detail, detail[0] ? detail : " ");
        recompui_set_text(c->why, why[0] ? why : " ");
        tracked = (sRecs[i].type != TARGET_NONE) && gGuideTarget.type == sRecs[i].type &&
                  gGuideTarget.index == sRecs[i].index;
        ui_set_shown(c->trackBtn, sRecs[i].type != TARGET_NONE, DISPLAY_BLOCK);
        recompui_set_text(c->trackBtn, tracked ? "Tracking" : "Track");
        recompui_set_border_color(c->card, tracked ? &kUiAccent : &kUiBorder);
        recompui_set_background_color(c->card, tracked ? &kUiCardHi : &kUiCard);
    }
    ui_set_shown(sEmpty, sRecCount == 0, DISPLAY_BLOCK);
    set_auto_text();
    {
        RecompuiResource btns[NEXT_MAX];
        s32 nb = 0;
        for (i = 0; i < sRecCount && i < NEXT_MAX; i++) {
            if (sRecs[i].type != TARGET_NONE) {
                btns[nb++] = sCards[i].trackBtn;
            }
        }
        ui_nav_chain(sAutoBtn, btns, nb, 0);
    }
}

void ui_next_build(RecompuiContext ctx, RecompuiResource page) {
    RecompuiResource top;
    RecompuiResource list;
    s32 i;

    top = ui_row(ctx, page, 12.0f);
    recompui_set_flex_shrink(top, 0.0f);
    sAutoBtn = ui_button(ctx, top, "Auto-follow: On", BUTTONSTYLE_SECONDARY, on_auto, NULL);
    recompui_set_min_width(sAutoBtn, 300.0f, UNIT_DP);
    sHeader = ui_label(ctx, top,
                       "Hero's Journal " HJ_VERSION ". Best next steps for your save, updated live. Auto-follow tracks the top one for you.",
                       LABELSTYLE_SMALL, &kUiDim);
    ui_grow(sHeader);

    list = ui_col(ctx, page, 8.0f);
    ui_scroll_area(list);
    recompui_set_padding_right(list, 8.0f, UNIT_DP);

    sEmpty = ui_label(ctx, list, "Nothing to suggest right now.", LABELSTYLE_NORMAL, &kUiDim);
    recompui_set_display(sEmpty, DISPLAY_NONE);

    for (i = 0; i < NEXT_MAX; i++) {
        NextCard* c = &sCards[i];
        RecompuiResource row;
        RecompuiResource text;

        c->card = ui_col(ctx, list, 6.0f);
        recompui_set_flex_shrink(c->card, 0.0f);
        recompui_set_padding(c->card, 10.0f, UNIT_DP);
        recompui_set_padding_left(c->card, 14.0f, UNIT_DP);
        recompui_set_border_width(c->card, 1.1f, UNIT_DP);
        recompui_set_border_radius(c->card, 12.0f, UNIT_DP);
        recompui_set_border_color(c->card, &kUiBorder);
        recompui_set_background_color(c->card, &kUiCard);

        row = ui_row(ctx, c->card, 14.0f);
        c->chip = ui_chip(ctx, row, "-");
        text = ui_col(ctx, row, 4.0f);
        ui_grow(text);
        c->title = ui_label(ctx, text, " ", LABELSTYLE_SMALL, &kUiText);
        recompui_set_font_size(c->title, 24.0f, UNIT_DP);
        recompui_set_line_height(c->title, 28.0f, UNIT_DP);
        recompui_set_font_weight(c->title, 700);
        c->detail = ui_label(ctx, text, " ", LABELSTYLE_SMALL, &kUiText);
        c->why = ui_label(ctx, text, " ", LABELSTYLE_SMALL, &kUiDim);
        c->trackBtn = ui_button(ctx, row, "Track", BUTTONSTYLE_PRIMARY, on_track, UI_USERDATA(i));
        recompui_set_min_width(c->trackBtn, 180.0f, UNIT_DP);
        recompui_set_display(c->card, DISPLAY_NONE);
    }
}

void ui_next_refresh(PlayState* play) {
    compute(play);
    fill_cards(play);
}

RecompuiResource ui_next_first_control(void) {
    return sAutoBtn;
}
