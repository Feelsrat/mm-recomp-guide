// Hero's Journal UI: Quests tab. One card per quest: current step (title, detail, where, what you need),
// a step list that can be expanded, and "Track" which makes the quest the current objective.
#include "ui_internal.h"

typedef struct QuestCard {
    RecompuiResource card;
    RecompuiResource progress;
    RecompuiResource stepTitle;
    RecompuiResource stepDetail;
    RecompuiResource stepWhere;
    RecompuiResource stepNeeds;
    RecompuiResource trackBtn;
    RecompuiResource stepsBtn;
    RecompuiResource stepsBox;
    RecompuiResource* stepLabels; // stepCount labels
    bool expanded;
} QuestCard;

static QuestCard* sCards = NULL;
static s32 sCardCount = 0;

static void on_track(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 q = UI_FROM_USERDATA(userdata);
        if (gGuideTarget.type == TARGET_QUEST && gGuideTarget.index == q) {
            ui_set_target(TARGET_NONE, -1);
            Audio_PlaySfx(NA_SE_SY_CANCEL);
        } else {
            ui_set_target(TARGET_QUEST, (s16)q);
            Audio_PlaySfx(NA_SE_SY_DECIDE);
        }
        ui_panel_refresh_tracking();
        ui_locations_refresh_track_buttons();
        if (gUiPlay != NULL) {
            ui_quests_refresh(gUiPlay);
        }
    }
}

static void on_steps(RecompuiResource resource, const RecompuiEventData* data, void* userdata) {
    if (data->type == UI_EVENT_CLICK) {
        s32 q = UI_FROM_USERDATA(userdata);
        if (q >= 0 && q < sCardCount && sCards[q].stepLabels != NULL) {
            sCards[q].expanded = !sCards[q].expanded;
            ui_set_shown(sCards[q].stepsBox, sCards[q].expanded, DISPLAY_FLEX);
            recompui_set_text(sCards[q].stepsBtn, sCards[q].expanded ? "Hide steps" : "All steps");
            Audio_PlaySfx(NA_SE_SY_CURSOR);
        }
    }
}

void ui_quests_build(RecompuiContext ctx, RecompuiResource page) {
    RecompuiResource scroll = ui_col(ctx, page, 12.0f);
    s32 q;

    ui_scroll_area(scroll);
    recompui_set_padding_right(scroll, 8.0f, UNIT_DP);

    sCardCount = gGuideQuestCount;
    if (sCardCount <= 0) {
        ui_label(ctx, scroll, "No quests in this version of the guide.", LABELSTYLE_NORMAL, &kUiDim);
        sCardCount = 0;
        return;
    }
    sCards = recomp_alloc(sizeof(QuestCard) * sCardCount);

    for (q = 0; q < sCardCount; q++) {
        const GuideQuest* quest = &gGuideQuests[q];
        QuestCard* c = &sCards[q];
        RecompuiResource head;
        RecompuiResource name;
        RecompuiResource body;
        RecompuiResource buttons;
        s32 s;

        c->card = ui_card(ctx, scroll);
        c->expanded = false;

        head = ui_row(ctx, c->card, 12.0f);
        name = ui_label(ctx, head, quest->name, LABELSTYLE_NORMAL, &kUiText);
        ui_grow(name);
        c->progress = ui_label(ctx, head, " ", LABELSTYLE_SMALL, &kUiDim);
        recompui_set_flex_shrink(c->progress, 0.0f);

        body = ui_row(ctx, c->card, 16.0f);
        recompui_set_align_items(body, ALIGN_ITEMS_FLEX_START);
        {
            RecompuiResource text = ui_col(ctx, body, 6.0f);
            ui_grow(text);
            c->stepTitle = ui_label(ctx, text, " ", LABELSTYLE_NORMAL, &kUiAccent);
            c->stepDetail = ui_label(ctx, text, " ", LABELSTYLE_SMALL, &kUiText);
            c->stepWhere = ui_label(ctx, text, " ", LABELSTYLE_SMALL, &kUiDim);
            c->stepNeeds = ui_label(ctx, text, " ", LABELSTYLE_SMALL, &kUiWarn);
        }
        buttons = ui_col(ctx, body, 8.0f);
        recompui_set_flex_shrink(buttons, 0.0f);
        c->trackBtn = ui_button(ctx, buttons, "Track", BUTTONSTYLE_PRIMARY, on_track, UI_USERDATA(q));
        recompui_set_min_width(c->trackBtn, 200.0f, UNIT_DP);
        c->stepsBtn = ui_button(ctx, buttons, "All steps", BUTTONSTYLE_SECONDARY, on_steps, UI_USERDATA(q));
        recompui_set_min_width(c->stepsBtn, 200.0f, UNIT_DP);

        c->stepsBox = ui_col(ctx, c->card, 6.0f);
        recompui_set_padding_top(c->stepsBox, 8.0f, UNIT_DP);
        recompui_set_display(c->stepsBox, DISPLAY_NONE);
        c->stepLabels = NULL;
        if (quest->steps != NULL && quest->stepCount > 0) {
            c->stepLabels = recomp_alloc(sizeof(RecompuiResource) * quest->stepCount);
            for (s = 0; s < quest->stepCount; s++) {
                c->stepLabels[s] = ui_label(ctx, c->stepsBox, " ", LABELSTYLE_SMALL, &kUiDim);
            }
        } else {
            ui_set_shown(c->stepsBtn, false, DISPLAY_BLOCK);
        }
    }
}

void ui_quests_refresh(PlayState* play) {
    char buf[256];
    char* end = buf + sizeof(buf);
    char* p;
    s32 q;

    for (q = 0; q < sCardCount; q++) {
        const GuideQuest* quest = &gGuideQuests[q];
        QuestCard* c = &sCards[q];
        s32 cur = (quest->steps != NULL) ? guide_quest_current_step(play, quest) : 0;
        bool done = (quest->steps == NULL) || (cur >= quest->stepCount);
        bool tracked = (gGuideTarget.type == TARGET_QUEST) && (gGuideTarget.index == q);
        s32 s;

        if (cur < 0) {
            cur = 0;
        }

        // "Step 3 of 9" / "Complete"
        if (done) {
            recompui_set_text(c->progress, "Complete");
            recompui_set_color(c->progress, &kUiGood);
        } else {
            p = ui_str(buf, end, "Step ");
            p = ui_int(p, end, cur + 1);
            p = ui_str(p, end, " of ");
            ui_int(p, end, quest->stepCount);
            recompui_set_text(c->progress, buf);
            recompui_set_color(c->progress, &kUiDim);
        }

        if (done) {
            recompui_set_text(c->stepTitle, "All done!");
            recompui_set_color(c->stepTitle, &kUiGood);
            ui_set_shown(c->stepDetail, false, DISPLAY_BLOCK);
            ui_set_shown(c->stepWhere, false, DISPLAY_BLOCK);
            ui_set_shown(c->stepNeeds, false, DISPLAY_BLOCK);
        } else {
            const GuideQuestStep* step = &quest->steps[cur];
            GuideSubStep ss;
            bool sub = guide_step_substep(play, step, &ss);
            const char* detail = sub ? ss.detail : step->detail;
            if (sub) {
                p = ui_str(buf, end, step->title);
                p = ui_str(p, end, ":  first, ");
                ui_str(p, end, ss.title);
                recompui_set_text(c->stepTitle, buf);
            } else {
                recompui_set_text(c->stepTitle, step->title);
            }
            recompui_set_color(c->stepTitle, &kUiAccent);
            recompui_set_text(c->stepDetail, (detail != NULL && detail[0] != '\0') ? detail : " ");
            ui_set_shown(c->stepDetail, detail != NULL && detail[0] != '\0', DISPLAY_BLOCK);
            p = ui_str(buf, end, "Where: ");
            ui_str(p, end, ui_scene_or_anywhere(sub ? ss.sceneId : step->sceneId));
            recompui_set_text(c->stepWhere, buf);
            ui_set_shown(c->stepWhere, true, DISPLAY_BLOCK);
            if (gUiCapsValid && !guide_step_reachable(step, &gUiCaps)) {
                ui_req_text(buf, end, &step->req, &gUiCaps);
                recompui_set_text(c->stepNeeds, buf);
                ui_set_shown(c->stepNeeds, true, DISPLAY_BLOCK);
            } else {
                ui_set_shown(c->stepNeeds, false, DISPLAY_BLOCK);
            }
        }

        recompui_set_text(c->trackBtn, tracked ? "Tracking" : "Track");
        recompui_set_background_color(c->card, tracked ? &kUiCardHi : &kUiCard);
        recompui_set_border_color(c->card, tracked ? &kUiAccent : &kUiBorder);

        if (c->stepLabels != NULL) {
            for (s = 0; s < quest->stepCount; s++) {
                bool stepDone = done || (s < cur) || ((s > cur) && guide_step_done(play, &quest->steps[s]));
                p = ui_int(buf, end, s + 1);
                p = ui_str(p, end, (s == cur && !done) ? ".  NOW:  " : (stepDone ? ".  Done:  " : ".  "));
                ui_str(p, end, quest->steps[s].title);
                recompui_set_text(c->stepLabels[s], buf);
                recompui_set_color(c->stepLabels[s], (s == cur && !done) ? &kUiAccent : (stepDone ? &kUiGood : &kUiDim));
            }
        }
    }
}
