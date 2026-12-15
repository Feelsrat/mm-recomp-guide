// Hero's Journal: init and per-frame glue. Each team's code lives in src/data, src/world, src/ui.
#include "modding.h"
#include "global.h"
#include "recomputils.h"
#include "guide.h"

GuideTarget gGuideTarget = { TARGET_NONE, -1 };

static s16 sLastSceneId = -1;
static s32 sLastRoom = -1;

RECOMP_CALLBACK("*", recomp_on_init)
void guide_main_on_init(void) {
    guide_world_init();
    guide_ui_init();
}

// Runs every gameplay frame, before the game's own update.
RECOMP_HOOK("Play_UpdateMain") void guide_main_on_play_update(PlayState* play) {
    if (play->sceneId != sLastSceneId || play->roomCtx.curRoom.num != sLastRoom) {
        sLastSceneId = play->sceneId;
        sLastRoom = play->roomCtx.curRoom.num;
        guide_world_on_scene_start(play);
    }
    guide_world_update(play);
    guide_ui_update(play);
}
