// Hero's Journal, world team: scene-to-scene routing.
//
// When the tracked target is in another scene, the marker goes on the loading zone or door that leads one
// step closer to it. Everything is read at runtime from the ROM and the live scene:
//
//  * Graph: every scene file (gSceneTable[].segment) is read once with DmaMgr_RequestSync. Its collision
//    header lists the surface types; bits 8..12 of SurfaceType data[0] are "exit index + 1"
//    (SurfaceType_GetSceneExitIndex, z_bgcheck.c). That index selects an entrance in the header's exit list
//    (play->setupExitList, SCENE_CMD_ID_EXIT_LIST), and the entrance table names the destination scene
//    (Entrance_GetTableEntry, z_scene_table.c). Only exit indices that a collision surface actually uses are
//    read, so the unknown length of the exit list never matters. Alternate headers (scene layers) are
//    walked too. Doors that change scene work the same way: the floor behind them is an exit surface.
//  * Current scene: polygons of the loaded static collision (play->colCtx.colHeader) with an exit index are
//    grouped into loading zones, and visible grottos/scene-changer actors in loaded rooms are added.
//
// Variant scenes (cleared swamp, spring mountain, ...) are folded into their original scene like
// Play_GetOriginalSceneId (z_play.c) does, so "go to Southern Swamp" also works when it is cleared.
#include "world_internal.h"
#include "recomputils.h"

extern SceneEntranceTableEntry sSceneEntranceTable[];
extern SceneTableEntry gSceneTable[];

#define RT_SCENES SCENE_MAX
#define RT_ROW ((RT_SCENES + 7) / 8)
#define RT_FILE_MAX 0x200000 // no MM scene file is near 2 MiB
#define RT_CMD_MAX 64
#define RT_ALT_MAX 24

static u8 sAdj[RT_SCENES][RT_ROW];
static s32 sBuildNext = 0;
static u8 sBuilt = false;
s32 gRouteScenesRead = 0; // diagnostics
s32 gRouteEdges = 0;

static u8* sBuf = NULL;
static u8* sBufAligned = NULL;
static u32 sBufCap = 0;

// ---------------------------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------------------------
s16 world_route_canon(s16 sceneId) {
    switch (sceneId) {
        case SCENE_20SICHITAI2:
            return SCENE_20SICHITAI;
        case SCENE_10YUKIYAMANOMURA2:
            return SCENE_10YUKIYAMANOMURA;
        case SCENE_11GORONNOSATO2:
            return SCENE_11GORONNOSATO;
        case SCENE_17SETUGEN2:
            return SCENE_17SETUGEN;
        case SCENE_F41:
            return SCENE_F40;
        default:
            return sceneId;
    }
}

// Destination scene of an entrance, or -1. Bounds-checked version of Entrance_GetSceneIdAbsolute.
static s16 route_entrance_scene(u16 entrance) {
    u32 entrScene = entrance >> 9;
    u32 spawn = (entrance >> 4) & 0x1F;
    SceneEntranceTableEntry* t;
    EntranceTableEntry* e;
    s32 scene;

    if ((entrance >= 0xFE00) || (entrScene >= ENTR_SCENE_MAX)) {
        return -1;
    }
    t = &sSceneEntranceTable[entrScene];
    if ((t->table == NULL) || (spawn >= t->tableCount)) {
        return -1;
    }
    e = t->table[spawn];
    if (e == NULL) {
        return -1;
    }
    scene = e[0].sceneId;
    if (scene < 0) {
        scene = -scene;
    }
    if (scene >= RT_SCENES) {
        return -1;
    }
    return scene;
}

static bool route_ensure_buf(u32 size) {
    if ((size <= sBufCap) && (sBufAligned != NULL)) {
        return true;
    }
    if (sBuf != NULL) {
        recomp_free(sBuf);
    }
    sBuf = recomp_alloc(size + 16);
    if (sBuf == NULL) {
        sBufAligned = NULL;
        sBufCap = 0;
        return false;
    }
    sBufAligned = (u8*)(((uintptr_t)sBuf + 15) & ~(uintptr_t)15);
    sBufCap = size;
    return true;
}

static void route_free_buf(void) {
    if (sBuf != NULL) {
        recomp_free(sBuf);
    }
    sBuf = NULL;
    sBufAligned = NULL;
    sBufCap = 0;
}

// Offset in the scene file of a segment 0x02 address, or 0xFFFFFFFF if it is not inside the file.
static u32 route_off(u32 seg, u32 fileSize, u32 len) {
    u32 off;

    if ((seg >> 24) != 0x02) {
        return 0xFFFFFFFF;
    }
    off = seg & 0x00FFFFFF;
    if ((off + len < off) || (off + len > fileSize)) {
        return 0xFFFFFFFF;
    }
    return off;
}

static void route_add_edge(s16 from, s16 to) {
    from = world_route_canon(from);
    to = world_route_canon(to);
    if ((from < 0) || (to < 0) || (from >= RT_SCENES) || (to >= RT_SCENES) || (from == to)) {
        return;
    }
    if (!(sAdj[from][to >> 3] & (1 << (to & 7)))) {
        sAdj[from][to >> 3] |= 1 << (to & 7);
        gRouteEdges++;
    }
}

// Exit indices (+1) used by the collision surfaces of a scene file: bit n set = exit n+1 used.
static u32 route_used_exits(u32 colSeg, u32 fileSize) {
    u32 colOff = route_off(colSeg, fileSize, sizeof(CollisionHeader));
    CollisionHeader* ch;
    u32 polyOff;
    u32 typeOff;
    u32 used = 0;
    s32 i;
    s32 maxType = -1;

    if (colOff == 0xFFFFFFFF) {
        return 0;
    }
    ch = (CollisionHeader*)(sBufAligned + colOff);
    polyOff = route_off((u32)ch->polyList, fileSize, ch->numPolygons * sizeof(CollisionPoly));
    if ((polyOff == 0xFFFFFFFF) || (ch->surfaceTypeList == NULL)) {
        return 0;
    }
    for (i = 0; i < ch->numPolygons; i++) {
        CollisionPoly* p = (CollisionPoly*)(sBufAligned + polyOff + i * sizeof(CollisionPoly));

        if ((s32)p->type > maxType) {
            maxType = p->type;
        }
    }
    if (maxType < 0) {
        return 0;
    }
    typeOff = route_off((u32)ch->surfaceTypeList, fileSize, (maxType + 1) * sizeof(SurfaceType));
    if (typeOff == 0xFFFFFFFF) {
        return 0;
    }
    for (i = 0; i <= maxType; i++) {
        SurfaceType* st = (SurfaceType*)(sBufAligned + typeOff + i * sizeof(SurfaceType));
        u32 exitPlusOne = (st->data[0] >> 8) & 0x1F;

        if (exitPlusOne != 0) {
            used |= 1u << (exitPlusOne - 1);
        }
    }
    return used;
}

static void route_parse_header(s16 sceneId, u32 headerOff, u32 fileSize, bool allowAlt) {
    u32 colSeg = 0;
    u32 exitSeg = 0;
    u32 altSeg = 0;
    u32 transSeg = 0;
    s32 transCount = 0;
    u32 bound = fileSize;
    u32 exitOff;
    u32 used;
    s32 i;

    // First pass: find the commands; every pointer the header holds bounds the exit list from above.
    for (i = 0; i < RT_CMD_MAX; i++) {
        SCmdBase* cmd;

        if (headerOff + (i + 1) * sizeof(SCmdBase) > fileSize) {
            break;
        }
        cmd = (SCmdBase*)(sBufAligned + headerOff + i * sizeof(SCmdBase));
        if (cmd->code == SCENE_CMD_ID_END) {
            break;
        }
        if (cmd->code == SCENE_CMD_ID_COL_HEADER) {
            colSeg = cmd->data2;
        } else if (cmd->code == SCENE_CMD_ID_EXIT_LIST) {
            exitSeg = cmd->data2;
        } else if (cmd->code == SCENE_CMD_ID_ALTERNATE_HEADER_LIST) {
            altSeg = cmd->data2;
        } else if (cmd->code == SCENE_CMD_ID_TRANSI_ACTOR_LIST) {
            transSeg = cmd->data2;
            transCount = cmd->data1;
        }
    }
    if (exitSeg != 0) {
        exitOff = route_off(exitSeg, fileSize, 2);
        for (i = 0; (exitOff != 0xFFFFFFFF) && (i < RT_CMD_MAX); i++) {
            SCmdBase* cmd;
            u32 o;

            if (headerOff + (i + 1) * sizeof(SCmdBase) > fileSize) {
                break;
            }
            cmd = (SCmdBase*)(sBufAligned + headerOff + i * sizeof(SCmdBase));
            if (cmd->code == SCENE_CMD_ID_END) {
                break;
            }
            o = route_off(cmd->data2, fileSize, 0);
            if ((o != 0xFFFFFFFF) && (o > exitOff) && (o < bound)) {
                bound = o;
            }
        }
        if ((headerOff > exitOff) && (headerOff < bound)) {
            bound = headerOff;
        }

        used = (colSeg != 0) ? route_used_exits(colSeg, fileSize) : 0;
        if (transSeg != 0) {
            // Scene-changer walls (En_Holl type 4) are transition actors; params & 0x7F is the exit index.
            u32 tOff = route_off(transSeg, fileSize, transCount * sizeof(TransitionActorEntry));

            for (i = 0; (tOff != 0xFFFFFFFF) && (i < transCount); i++) {
                TransitionActorEntry* t = (TransitionActorEntry*)(sBufAligned + tOff + i * sizeof(TransitionActorEntry));

                if (((t->id & 0x1FFF) == ACTOR_EN_HOLL) && (((t->params >> 7) & 7) == 4) && ((t->params & 0x7F) < 32)) {
                    used |= 1u << (t->params & 0x7F);
                }
            }
        }
        for (i = 0; (exitOff != 0xFFFFFFFF) && (i < 32); i++) {
            u16 entrance;

            if (!(used & (1u << i))) {
                continue;
            }
            if (exitOff + (i + 1) * 2 > bound) {
                break;
            }
            entrance = *(u16*)(sBufAligned + exitOff + i * 2);
            route_add_edge(sceneId, route_entrance_scene(entrance));
        }
    }

    if (allowAlt && (altSeg != 0)) {
        u32 altOff = route_off(altSeg, fileSize, 4);

        for (i = 0; (altOff != 0xFFFFFFFF) && (i < RT_ALT_MAX); i++) {
            u32 seg;
            u32 off;

            if (altOff + (i + 1) * 4 > fileSize) {
                break;
            }
            seg = *(u32*)(sBufAligned + altOff + i * 4);
            if (seg == 0) {
                continue;
            }
            off = route_off(seg, fileSize, sizeof(SCmdBase));
            if ((off == 0xFFFFFFFF) || (off & 7)) {
                break; // end of the list (headers are 8-byte aligned command arrays)
            }
            route_parse_header(sceneId, off, fileSize, false);
        }
    }
}

static void route_read_scene(s16 sceneId) {
    RomFile* rf = &gSceneTable[sceneId].segment;
    u32 size;

    if ((rf->vromStart == 0) || (rf->vromEnd <= rf->vromStart)) {
        return;
    }
    size = rf->vromEnd - rf->vromStart;
    if ((size < sizeof(SCmdBase)) || (size > RT_FILE_MAX) || !route_ensure_buf(size)) {
        return;
    }
    // Whole file: compressed files can only be read whole (DmaMgr_ProcessRequest, z_std_dma.c).
    DmaMgr_RequestSync(sBufAligned, rf->vromStart, size);
    gRouteScenesRead++;
    route_parse_header(sceneId, 0, size, true);
}

// Builds the scene graph a few scenes per call; cheap once done.
void world_route_step(void) {
    s32 n;

    if (sBuilt) {
        return;
    }
    for (n = 0; (n < 4) && (sBuildNext < RT_SCENES); n++, sBuildNext++) {
        route_read_scene(sBuildNext);
    }
    if (sBuildNext >= RT_SCENES) {
        sBuilt = true;
        route_free_buf();
    }
}

bool world_route_ready(void) {
    return sBuilt;
}

// First scene to go to from `from` on a shortest path to `to` (by number of loading zones), or -1.
s16 world_route_next_hop(s16 from, s16 to) {
    static s16 sPrev[RT_SCENES];
    static s16 sQueue[RT_SCENES];
    s32 head = 0;
    s32 tail = 0;
    s32 i;

    from = world_route_canon(from);
    to = world_route_canon(to);
    if (!sBuilt || (from < 0) || (to < 0) || (from >= RT_SCENES) || (to >= RT_SCENES) || (from == to)) {
        return -1;
    }
    for (i = 0; i < RT_SCENES; i++) {
        sPrev[i] = -2;
    }
    sPrev[from] = -1;
    sQueue[tail++] = from;
    while (head < tail) {
        s16 cur = sQueue[head++];

        if (cur == to) {
            break;
        }
        for (i = 0; i < RT_SCENES; i++) {
            if ((sAdj[cur][i >> 3] & (1 << (i & 7))) && (sPrev[i] == -2)) {
                sPrev[i] = cur;
                sQueue[tail++] = i;
            }
        }
    }
    if (sPrev[to] == -2) {
        return -1;
    }
    for (i = to; sPrev[i] != from; i = sPrev[i]) {
        if (sPrev[i] < 0) {
            return -1;
        }
    }
    return i;
}

// ---------------------------------------------------------------------------------------------
// Loading zones of the current scene
// ---------------------------------------------------------------------------------------------
#define RT_ZONE_MAX 48
#define RT_ZONE_MERGE 400.0f // polys of the same exit closer than this are one loading zone

typedef struct RouteZone {
    Vec3f sum;
    s32 n;
    s16 dest; // canonical destination scene, -1 = unknown, -2 = "way back" (grotto/return exits)
    u8 exitPlusOne;
} RouteZone;

static RouteZone sZones[RT_ZONE_MAX];
static s32 sZoneCount = 0;
static s16 sZoneScene = -1;
static s32 sZoneLayer = -1;
static void* sZoneCol = NULL;

static s16 route_dest_of_exit(PlayState* play, s32 exitIndex) {
    u16 entrance;

    if ((play->setupExitList == NULL) || (exitIndex < 0)) {
        return -1;
    }
    entrance = play->setupExitList[exitIndex];
    if ((entrance == 0xFFFF) || (entrance >= 0xFE00)) {
        return -2;
    }
    return world_route_canon(route_entrance_scene(entrance));
}

static void route_add_point(u8 exitPlusOne, s16 dest, const Vec3f* p) {
    s32 z;

    for (z = 0; z < sZoneCount; z++) {
        RouteZone* zone = &sZones[z];

        if ((zone->exitPlusOne == exitPlusOne) && (zone->dest == dest)) {
            f32 inv = 1.0f / zone->n;
            f32 dx = zone->sum.x * inv - p->x;
            f32 dy = zone->sum.y * inv - p->y;
            f32 dz = zone->sum.z * inv - p->z;

            if ((dx * dx + dy * dy + dz * dz) < (RT_ZONE_MERGE * RT_ZONE_MERGE)) {
                zone->sum.x += p->x;
                zone->sum.y += p->y;
                zone->sum.z += p->z;
                zone->n++;
                return;
            }
        }
    }
    if (sZoneCount < RT_ZONE_MAX) {
        RouteZone* zone = &sZones[sZoneCount++];

        zone->sum = *p;
        zone->n = 1;
        zone->dest = dest;
        zone->exitPlusOne = exitPlusOne;
    }
}

static void route_build_zones(PlayState* play) {
    CollisionHeader* ch = play->colCtx.colHeader;
    s32 i;

    sZoneCount = 0;
    sZoneScene = play->sceneId;
    sZoneLayer = gSaveContext.sceneLayer;
    sZoneCol = ch;
    if ((ch == NULL) || (ch->polyList == NULL) || (ch->surfaceTypeList == NULL) || (ch->vtxList == NULL)) {
        return;
    }
    for (i = 0; i < ch->numPolygons; i++) {
        CollisionPoly* p = &ch->polyList[i];
        u32 exitPlusOne = (ch->surfaceTypeList[p->type].data[0] >> 8) & 0x1F;
        Vec3s* a;
        Vec3s* b;
        Vec3s* c;
        Vec3f center;

        if (exitPlusOne == 0) {
            continue;
        }
        a = &ch->vtxList[p->flags_vIA & 0x1FFF];
        b = &ch->vtxList[p->flags_vIB & 0x1FFF];
        c = &ch->vtxList[p->vIC & 0x1FFF];
        center.x = (a->x + b->x + c->x) * (1.0f / 3.0f);
        center.y = (a->y + b->y + c->y) * (1.0f / 3.0f);
        center.z = (a->z + b->z + c->z) * (1.0f / 3.0f);
        route_add_point(exitPlusOne, route_dest_of_exit(play, exitPlusOne - 1), &center);
    }
}

// Visible grottos that use the exit list and scene-changer walls, from live actors (rooms loaded now).
static bool route_actor_exit(Actor* actor, s32* exitIndex) {
    switch (actor->id) {
        case ACTOR_DOOR_ANA:
            // DOORANA_TYPE_VISIBLE_SCENE_EXIT (0x300), DOORANA_GET_EXIT_INDEX = params & 0x1F
            if ((actor->params & 0x300) == 0x300) {
                *exitIndex = actor->params & 0x1F;
                return true;
            }
            return false;
        case ACTOR_EN_HOLL:
            // EN_HOLL_GET_TYPE == EN_HOLL_TYPE_SCENE_CHANGER (4), EN_HOLL_GET_EXIT_LIST_INDEX = params & 0x7F
            if (((actor->params >> 7) & 7) == 4) {
                *exitIndex = actor->params & 0x7F;
                return true;
            }
            return false;
        default:
            return false;
    }
}

// Where to walk in this scene to get one step closer to `targetScene`. Fills the marker anchor and the
// scene that the zone leads to. False if the route or the zone is not known.
bool world_route_exit_pos(PlayState* play, s16 targetScene, Vec3f* outPos, s16* outHop) {
    Player* player = GET_PLAYER(play);
    s16 here = world_route_canon(play->sceneId);
    s16 hop;
    f32 best = 1e30f;
    bool found = false;
    s32 z;
    s32 cat;

    if ((player == NULL) || !sBuilt) {
        return false;
    }
    if ((sZoneScene != play->sceneId) || (sZoneLayer != gSaveContext.sceneLayer) ||
        (sZoneCol != play->colCtx.colHeader)) {
        route_build_zones(play);
    }
    hop = world_route_next_hop(here, targetScene);
    if (hop < 0) {
        // No known route from here (e.g. a grotto): head for the way out.
        hop = -2;
    }

    for (z = 0; z < sZoneCount; z++) {
        RouteZone* zone = &sZones[z];
        Vec3f p;
        f32 d;

        if (zone->dest != hop) {
            continue;
        }
        p.x = zone->sum.x / zone->n;
        p.y = zone->sum.y / zone->n;
        p.z = zone->sum.z / zone->n;
        d = Math_Vec3f_DistXYZ(&player->actor.world.pos, &p);
        if (d < best) {
            best = d;
            *outPos = p;
            found = true;
        }
    }

    for (cat = 0; cat < ACTORCAT_MAX; cat++) {
        Actor* actor = play->actorCtx.actorLists[cat].first;
        s32 guard = 0;

        while ((actor != NULL) && (guard++ < 512)) {
            s32 exitIndex;

            if ((actor->update != NULL) && route_actor_exit(actor, &exitIndex) &&
                (route_dest_of_exit(play, exitIndex) == hop)) {
                f32 d = Math_Vec3f_DistXYZ(&player->actor.world.pos, &actor->world.pos);

                if (d < best) {
                    best = d;
                    *outPos = actor->world.pos;
                    found = true;
                }
            }
            actor = actor->next;
        }
    }

    if (found) {
        outPos->y += 40.0f;
        *outHop = hop;
    }
    return found;
}

// ---------------------------------------------------------------------------------------------
// Grottos all share one scene (SCENE_KAKUSIANA), so the route goes to the scene the grotto is in, which
// the location's hint names ("In a Termina Field grotto ..."). Falls back to Termina Field.
// ---------------------------------------------------------------------------------------------
static s32 route_find(const char* hay, const char* needle) {
    s32 i;
    s32 j;

    if ((hay == NULL) || (needle == NULL) || (needle[0] == '\0')) {
        return -1;
    }
    for (i = 0; hay[i] != '\0'; i++) {
        for (j = 0; (needle[j] != '\0') && (hay[i + j] == needle[j]); j++) {
        }
        if (needle[j] == '\0') {
            return i;
        }
    }
    return -1;
}

s16 world_route_target_scene(const char* hint, s16 sceneId) {
    s16 best = SCENE_00KEIKOKU;
    s32 bestPos = 0x7FFFFFFF;
    s32 bestLen = 0;
    s16 i;

    if (sceneId != SCENE_KAKUSIANA) {
        return world_route_canon(sceneId);
    }
    for (i = 0; i < RT_SCENES; i++) {
        const char* name;
        s32 pos;
        s32 len;

        if ((i == SCENE_KAKUSIANA) || (world_route_canon(i) != i)) {
            continue;
        }
        name = guide_scene_name(i);
        pos = route_find(hint, name);
        if (pos < 0) {
            continue;
        }
        for (len = 0; name[len] != '\0'; len++) {
        }
        if ((pos < bestPos) || ((pos == bestPos) && (len > bestLen))) {
            best = i;
            bestPos = pos;
            bestLen = len;
        }
    }
    return best;
}
