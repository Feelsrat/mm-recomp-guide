// STUB: replaced by the data team.
#include "guide.h"
const GuideLocation gGuideLocations[] = { { "stub", "stub", "stub", LOC_OTHER, CHECK_NONE, -1, 0, 0, 0, -1, 0, 0, { { { 0 } } } } };
const s32 gGuideLocationCount = 1;
const GuideQuest gGuideQuests[] = { { "stub", NULL, 0 } };
const s32 gGuideQuestCount = 1;
void guide_compute_caps(PlayState* play, GuideCaps* out) { bzero(out, sizeof(*out)); }
bool guide_req_met(const GuideReq* req, const GuideCaps* caps) { return true; }
bool guide_location_collected(PlayState* play, const GuideLocation* loc) { return false; }
bool guide_step_done(PlayState* play, const GuideQuestStep* step) { return false; }
s32 guide_quest_current_step(PlayState* play, const GuideQuest* quest) { return 0; }
const char* guide_scene_name(s16 sceneId) { return "?"; }
bool guide_custom_collected(PlayState* play, u16 id) { return false; }
