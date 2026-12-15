// Hero's Journal, world team: icons on the minimap and on the pause-screen dungeon map.
//
// Minimap: MapDisp_DrawMinimap (z_map_disp.c) draws the current room's minimap and calls
// MapDisp_Minimap_DrawDoorActors only when the minimap room is actually visible. An entry hook
// on that function records "minimap visible this frame"; a return hook on MapDisp_DrawMinimap then
// draws our icons with the same world->minimap transform as MapDisp_Minimap_DrawActorIcon.
// The recomp's Interface_Draw wraps Minimap_Draw in its right-aligned HUD mode, so the icons
// follow the minimap in widescreen.
//
// Pause map: MapDisp_DrawDungeonMap calls MapDisp_DrawBossIcon(play, viewX, viewY, viewW, viewH, scaleFrac, ...)
// every time the dungeon map page is drawn. An entry hook captures the view rectangle, a return hook
// on MapDisp_DrawDungeonMap draws icons with the same transform as MapDisp_DrawChests, storey-filtered
// like it. The world-map page (overworld regions) has no per-scene coordinates, so it gets no icons.
#include "modding.h"
#include "rt64_extended_gbi.h"
#include "world_internal.h"

// Not declared in decomp headers (z_map_disp.c functions). Signatures from z_map_disp.c.
extern MapDisp sMapDisp; // mm.us.rev1.datasyms.toml
void MapDisp_GetMapOffset(MapDataRoom* mapDataRoom, s32* offsetX, s32* offsetY);
void MapDisp_GetMapTexDim(MapDataRoom* mapDataRoom, s32* width, s32* height);
void MapDisp_GetMapScale(MapDataRoom* mapDataRoom, s32* scale);
s32 MapDisp_IsDataRotated(PlayState* play);
s32 MapDisp_IsOnStorey(s32 storey, f32 checkY);
f32 MapDisp_GetStoreyY(f32 checkY);

static PlayState* sMinimapPlay = NULL;
static u8 sMinimapVisible = false;

static PlayState* sPausePlay = NULL;
static s32 sPauseViewX, sPauseViewY, sPauseViewW, sPauseViewH;
static f32 sPauseScaleFrac;

static bool world_map_icons_enabled(void) {
    return gGuideSettings.showMapIcons && (gWorldMarkerCount > 0);
}

static Gfx* world_icon(Gfx* gfx, s32 x, s32 y, s32 half, u8 r, u8 g, u8 b, u8 a) {
    // dark outline, then the colored square
    gDPPipeSync(gfx++);
    gDPSetPrimColor(gfx++, 0, 0, 0, 0, 0, a);
    gDPFillRectangle(gfx++, x - half - 1, y - half - 1, x + half + 1, y + half + 1);
    gDPPipeSync(gfx++);
    gDPSetPrimColor(gfx++, 0, 0, r, g, b, a);
    gDPFillRectangle(gfx++, x - half, y - half, x + half, y + half);
    return gfx;
}

// ---------------------------------------------------------------------------------------------
// Minimap
// ---------------------------------------------------------------------------------------------
RECOMP_HOOK("MapDisp_Minimap_DrawDoorActors") void guide_world_on_minimap_doors(PlayState* play) {
    sMinimapPlay = play;
    sMinimapVisible = true;
}

RECOMP_HOOK_RETURN("MapDisp_DrawMinimap") void guide_world_after_draw_minimap(void) {
    PlayState* play = sMinimapPlay;
    MapDataRoom* mapDataRoom;
    Player* player;
    s32 texOffsetX, texOffsetY, texWidth, texHeight;
    s32 scale;
    f32 scaleFrac;
    s32 rotated;
    s32 i;
    u8 alpha;
    s32 minX, minY, maxX, maxY;

    if (!sMinimapVisible || (play == NULL)) {
        return;
    }
    sMinimapVisible = false;
    sMinimapPlay = NULL;

    if (!world_map_icons_enabled() || (sMapDisp.mapDataScene == NULL) || (sMapDisp.mapDataScene->rooms == NULL) ||
        (sMapDisp.curRoom < 0) || (sMapDisp.curRoom >= ROOM_MAX)) {
        return;
    }
    player = GET_PLAYER(play);
    if (player == NULL) {
        return;
    }
    mapDataRoom = &sMapDisp.mapDataScene->rooms[sMapDisp.curRoom];
    if (mapDataRoom->mapId == MAP_DATA_NO_MAP) {
        return;
    }

    // Same transform as MapDisp_Minimap_DrawActorIcon
    MapDisp_GetMapOffset(mapDataRoom, &texOffsetX, &texOffsetY);
    MapDisp_GetMapTexDim(mapDataRoom, &texWidth, &texHeight);
    scale = sMapDisp.mapDataScene->scale;
    if (scale == 0) {
        scale = 20;
    } else if (scale == -1) {
        MapDisp_GetMapScale(mapDataRoom, &scale);
    }
    if (scale <= 0) {
        return;
    }
    scaleFrac = 1.0f / scale;
    rotated = MapDisp_IsDataRotated(play);
    alpha = play->interfaceCtx.minimapAlpha;

    // Only inside the drawn minimap texture
    minX = sMapDisp.minimapCurX;
    minY = sMapDisp.minimapCurY;
    maxX = minX + texWidth;
    maxY = minY + texHeight;

    OPEN_DISPS(play->state.gfxCtx);

    Gfx_SetupDL39_Overlay(play->state.gfxCtx);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetRenderMode(OVERLAY_DISP++, G_RM_XLU_SURF, G_RM_XLU_SURF2);

    for (i = 0; i < gWorldMarkerCount; i++) {
        WorldMarker* m = &gWorldMarkers[i];
        s32 posX, posY;
        u8 r, g, b;
        f32 dy = m->pos.y - player->actor.world.pos.y;

        // Same floor only: storey check like the chest icons where storeys exist, else a height window.
        if ((sMapDisp.numStoreys > 1) && (sMapDisp.storeyYList != NULL)) {
            if (MapDisp_GetStoreyY(player->actor.world.pos.y) != MapDisp_GetStoreyY(m->pos.y - 60.0f)) {
                continue;
            }
        } else if ((dy > 400.0f) || (dy < -400.0f)) {
            continue;
        }

        if (!rotated) {
            posX = (s32)((m->pos.x - mapDataRoom->centerX) * scaleFrac) + sMapDisp.minimapCurX + texOffsetX;
            posY = (s32)((m->pos.z - mapDataRoom->centerZ) * scaleFrac) + sMapDisp.minimapCurY + texOffsetY;
        } else {
            posX = -(s32)((m->pos.x - mapDataRoom->centerX) * scaleFrac) + sMapDisp.minimapCurX + texOffsetX;
            posY = -(s32)((m->pos.z - mapDataRoom->centerZ) * scaleFrac) + sMapDisp.minimapCurY + texOffsetY;
        }
        if ((posX < minX) || (posX > maxX) || (posY < minY) || (posY > maxY) || (posX < 2) || (posY < 2) ||
            (posX > 0x3FC) || (posY > 0x3FC)) {
            continue;
        }
        world_kind_color(m->kind, m->isTarget, &r, &g, &b);
        OVERLAY_DISP = world_icon(OVERLAY_DISP, posX, posY, m->isTarget ? 2 : 1, r, g, b, alpha);
    }

    gDPPipeSync(OVERLAY_DISP++);
    CLOSE_DISPS(play->state.gfxCtx);

    Gfx_SetupDL39_Overlay(play->state.gfxCtx);
}

// ---------------------------------------------------------------------------------------------
// Pause screen dungeon map
// ---------------------------------------------------------------------------------------------
RECOMP_HOOK("MapDisp_DrawBossIcon")
void guide_world_on_draw_boss_icon(PlayState* play, s32 viewX, s32 viewY, s32 viewWidth, s32 viewHeight, f32 scaleFrac,
                                   s32 dungeonSceneSharedIndex) {
    sPausePlay = play;
    sPauseViewX = viewX;
    sPauseViewY = viewY;
    sPauseViewW = viewWidth;
    sPauseViewH = viewHeight;
    sPauseScaleFrac = scaleFrac;
}

RECOMP_HOOK_RETURN("MapDisp_DrawDungeonMap") void guide_world_after_draw_dungeon_map(void) {
    PlayState* play = sPausePlay;
    s32 i;
    u8 alpha;

    if (play == NULL) {
        return;
    }
    sPausePlay = NULL;

    // Boss rooms show their dungeon's map, whose coordinates are not this scene's.
    if (!world_map_icons_enabled() || Map_IsInBossScene(play) || (sMapDisp.numStoreys <= 0) ||
        (sMapDisp.storeyYList == NULL)) {
        return;
    }
    alpha = play->pauseCtx.alpha;

    OPEN_DISPS(play->state.gfxCtx);

    gEXPushOtherMode(POLY_OPA_DISP++);
    gEXPushCombineMode(POLY_OPA_DISP++);
    gEXPushPrimColor(POLY_OPA_DISP++);
    gDPPipeSync(POLY_OPA_DISP++);
    gDPSetCycleType(POLY_OPA_DISP++, G_CYC_1CYCLE);
    gDPSetCombineMode(POLY_OPA_DISP++, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    gDPSetRenderMode(POLY_OPA_DISP++, G_RM_XLU_SURF, G_RM_XLU_SURF2);

    for (i = 0; i < gWorldMarkerCount; i++) {
        WorldMarker* m = &gWorldMarkers[i];
        s32 x, y;
        u8 r, g, b;

        if (!MapDisp_IsOnStorey(sMapDisp.pauseMapCurStorey, m->pos.y - 60.0f)) {
            continue;
        }
        // Same as MapDisp_DrawChests (icon center instead of its 8x8 top-left corner)
        x = (s32)(((m->pos.x - (f32)sMapDisp.sceneMidX) * sPauseScaleFrac) + ((sPauseViewW / 2) + sPauseViewX));
        y = (s32)(((m->pos.z - (f32)sMapDisp.sceneMidZ) * sPauseScaleFrac) + ((sPauseViewH / 2) + sPauseViewY));
        if ((x < sPauseViewX) || (x > sPauseViewX + sPauseViewW) || (y < sPauseViewY) ||
            (y > sPauseViewY + sPauseViewH)) {
            continue;
        }
        world_kind_color(m->kind, m->isTarget, &r, &g, &b);
        POLY_OPA_DISP = world_icon(POLY_OPA_DISP, x, y, m->isTarget ? 3 : 2, r, g, b, alpha);
    }

    gDPPipeSync(POLY_OPA_DISP++);
    gEXPopPrimColor(POLY_OPA_DISP++);
    gEXPopCombineMode(POLY_OPA_DISP++);
    gEXPopOtherMode(POLY_OPA_DISP++);

    CLOSE_DISPS(play->state.gfxCtx);
}
