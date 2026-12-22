#include "pokemon.h"
#include "constants/maps.h"
#include "constants/pokemon.h"
#include "constants/species.h"
#include "constants/wandering_dex.h"
#include "map_events_internal.h"
#include "trainer_species.h"

void LONG_CALL Runner_SetFacing(LocalMapObject *obj, int direction);
u32 LONG_CALL Runner_CheckStep(LocalMapObject *obj, int direction);
u32 LONG_CALL Runner_CheckTile(LocalMapObject *obj, int x, int height, int z, int direction);
void LONG_CALL Runner_StartMovement(LocalMapObject *obj, int command);
BOOL LONG_CALL Runner_TickMovement(LocalMapObject *obj);
FieldSystem *LONG_CALL Runner_GetFieldSystem(LocalMapObject *obj);
// Resident code. Without LONG_CALL the linker emits a broken ARM veneer.
void LONG_CALL CacheWildLevelCapFromFieldSystem(FieldSystem *fsys);
struct PartyPokemon *LONG_CALL CreateEcologyWildMon(u32 encounterType, u32 rodType, u32 ivs);

// One entry of a map's event list.
typedef struct {
    u16 id, gfxId, movement, type, flag, script, facing, param[3], xRange, zRange, x, z;
    s32 height;
} ObjectEvent;

LocalMapObject *LONG_CALL MapObject_CreateFromEvent(void *manager, const ObjectEvent *event, u32 mapId);
void LONG_CALL MapObject_Hide(LocalMapObject *obj);
void LONG_CALL MapObject_FreeGraphics(void *manager, u32 gfxId, LocalMapObject *ignore);
void LONG_CALL MapObject_Remove(LocalMapObject *obj);

// Distance along the two-way walking route. Westbound runners can take the
// one-way shortcut below and rejoin at REJOIN. Both ends lie more than NEAR
// tiles past the route's borders, so nobody on Route 29 sees a runner stop.
static const struct { u16 x, z, distance; } sPath[] = {
    {686,400,0}, {665,400,21}, {665,398,23}, {652,398,36}, {652,409,47},
    {644,409,55}, {644,411,57}, {633,411,68}, {633,402,77}, {638,402,82},
    {638,398,86}, {626,398,98}, {618,398,106}, {618,394,110}, {612,394,116},
    {612,391,119}, {604,391,127}, {604,400,136}, {594,400,146}, {594,402,148},
    {584,402,158}, {584,400,160}, {572,400,172}, {572,402,174}, {560,402,186},
};

#define WEST_END (sPath[NELEMS(sPath) - 1].distance)
enum { NORTH, SOUTH, WEST, EAST };
enum { LEDGE_X = 597, TAKEOFF_Z = 400, LANDING_Z = 402, REJOIN = 148 };
enum { RUN_NORTH = 0x10, JUMP_DOWN_TWO = 0x39 };
static const s8 sDX[] = {0, 0, -1, 1};
static const s8 sDZ[] = {-1, 1, 0, 0};
static const u8 sRight[] = {EAST, WEST, NORTH, SOUTH};

// Only use the native 16 bytes of saved movement data. The detour is a stack
// of steps leading to AIM. Always recheck the next tile before committing.
enum { WIDTH = 7, CENTER = 24, MAX_STEPS = 8 };
enum { AIM, WESTBOUND, WAIT_FRAMES, BLOCKED, COUNT, STEPS, TRAINER_DONE = STEPS + MAX_STEPS };

// Trainers searching the grass have no path. They reuse the runners' state
// bytes for a direction, the steps left before turning and the patrol length.
enum { SEARCH_DIR = AIM, SEARCH_LEFT = WESTBOUND, SEARCH_LENGTH = BLOCKED, TILE_GRASS = 2 };

// The first searcher also stores the timer for creating runners, and the ID of
// the last trainer to run it. See ManageRunners.
enum { SPAWN_TIMER = COUNT, SPAWN_CALLER };

// Distances in tiles from the player. The camera shows about 9 tiles to each
// side, 9 north and 7 south, and a tall Pokemon can reach in from further
// south. The game has at least 16 tiles of ground loaded in every direction.
enum { HIDDEN_X = 11, HIDDEN_Z = 13, NEAR = 13, SEEN_X = 8, SEEN_Z = 7, APPROACH = 10 };

// Trainers in a battle stand still and animate both Pokemon. PHASE_LEFT counts
// the steps until a searcher looks for a battle, then the attacks until it ends.
enum { PHASE_LEFT = STEPS + 1, FOE_TURN, LUNGE_FRAME, FIGHT_DIR, PIXEL = 0x1000 };

// The script a trainer runs when talked to. It also marks who is in a battle.
enum { SCRIPT_TALK = 10, SCRIPT_BATTLE = 11 };

// Every wild Pokemon needs a graphics slot, and Route 29 is close to the limit.
enum { MAX_WILD_BATTLES = 2 };

// RUNNERS is the most that can exist at once. They are created as the player
// explores. Everyone else is in the map's event list.
// Runners come first, then searchers and pairs of duelists, then every
// trainer's Pokemon in the same order, then the searchers' wild opponents.
// Keep in step with scripts/build/patch_route29_runner.py.
enum {
    FIRST_ID = 13,
    RUNNERS = 3,
    SEARCHERS = 4,
    DUELISTS = 2,
    FIRST_SEARCHER = FIRST_ID + RUNNERS,
    FIRST_DUELIST = FIRST_SEARCHER + SEARCHERS,
    TRAINERS = RUNNERS + SEARCHERS + DUELISTS,
    FIRST_WILD = FIRST_ID + 2 * TRAINERS,
};

// Pixels towards the opponent on each frame, for the attacker and its target.
static const s8 sLunge[] = {1, 3, 6, 6, 4, 3, 2, 1, 0};
static const s8 sRecoil[] = {0, 0, -1, -3, -3, -2, -1, -1, 0};

// Overworld sprites a runner can roll. Keep to the standard 6,760-byte person
// format in a/0/8/1. Must hold more entries than TRAINERS.
static const u16 sTrainerSprites[] = {
    146, // Schoolboy
    220, // Sage
    227, // Firebreather
    317, // Youngster
    318, // Bug Catcher
    319, // Girl, brown hair
    320, // Girl, blonde pigtails
    321, // Girl, short hair
    322, // Man, brown hair
    323, // Man, blond hair
    324, // Man, spiky hair
    325, // Woman, ponytail
    326, // Woman, long hair
    327, // Woman, hair in a bun
    328, // Middle-aged man
    332, // Big man
    333, // Hiker
    338, // Scientist
    341, // Gentleman
    344, // Black Belt
    345, // Camper
    346, // Picnicker
    347, // Fisherman
    348, // Sailor
    351, // Psychic
    377, // Maniac
    378, // Juggler
};

static BOOL IsTrainer(const LocalMapObject *obj)
{
    return obj->unkC == MAP_R29 && obj->id >= FIRST_ID
        && obj->id < FIRST_ID + TRAINERS && (obj->scriptId == SCRIPT_TALK || obj->scriptId == SCRIPT_BATTLE);
}

static BOOL IsSearcher(const LocalMapObject *obj)
{
    return obj->id >= FIRST_SEARCHER && obj->id < FIRST_DUELIST;
}

static BOOL IsDuelist(const LocalMapObject *obj)
{
    return obj->id >= FIRST_DUELIST;
}

static BOOL IsPokemon(const LocalMapObject *obj)
{
    return obj->unkC == MAP_R29 && obj->id >= FIRST_ID + TRAINERS
        && obj->id < FIRST_WILD + SEARCHERS && obj->scriptId == 0;
}

// Replaces the native check, which only allows the player's follower and the
// two Day Care Pokemon to be shiny.
BOOL FieldPokemon_IsShiny(LocalMapObject *obj)
{
    return (obj->id == 0xFD || obj->id == 0xFA || obj->id == 0xFB || IsPokemon(obj))
        && (obj->param[2] & 1);
}

static void PathTile(int distance, int *x, int *z)
{
    int i = 1;
    while (distance > sPath[i].distance)
        i++;
    int left = sPath[i].distance - distance;
    *x = sPath[i].x;
    *z = sPath[i].z;
    if (*x != sPath[i-1].x)
        *x += *x < sPath[i-1].x ? left : -left;
    else
        *z += *z < sPath[i-1].z ? left : -left;
}

static BOOL SpriteTaken(LocalMapObject *obj, int gfxId)
{
    for (int id = FIRST_ID; id < FIRST_ID + TRAINERS; id++) {
        // Trainers that have not been created yet are simply not found.
        LocalMapObject *other = GetMapObjectByID((void *)obj->unkB4, id);
        if (other && other != obj && other->gfxId == gfxId)
            return TRUE;
    }
    return FALSE;
}

static unsigned RollCompanion(void)
{
    unsigned species;
    do {
        unsigned slot = (gf_rand() * (SPECIES_ARCEUS + NELEMS(sWanderingDexExtras))) >> 16;
        species = slot < SPECIES_ARCEUS ? slot + 1 : sWanderingDexExtras[slot - SPECIES_ARCEUS];
    } while (IsTrainerBannedSpecies(species));
    return species;
}

// Roll a wild Pokemon exactly as a grass encounter on this map would, then keep
// only its sprite and whether it is shiny. This never returns a roamer.
static void RollWild(LocalMapObject *obj)
{
    // Refresh the level cap, which can be left over from the previous map.
    CacheWildLevelCapFromFieldSystem(Runner_GetFieldSystem(obj));
    struct PartyPokemon *mon = CreateEcologyWildMon(0, 255, 32);
    if (!mon) {
        obj->gfxId = MON_OVERWORLD_TAG_START + RollCompanion();
        return;
    }
    obj->gfxId = get_mon_ow_tag(GetMonData(mon, MON_DATA_SPECIES, NULL), GetMonData(mon, MON_DATA_FORM, NULL),
        GetMonData(mon, MON_DATA_GENDER, NULL) == POKEMON_GENDER_FEMALE);
    obj->param[2] = MonIsShiny(mon) != 0;
    sys_FreeMemoryEz(mon);
}

void Route29Runner_Init(LocalMapObject *obj)
{
    // Choose once on creation. The game preserves gfxId on a saved map object.
    // Base forms already have entries in the field's expanded graphics table.
    if (IsPokemon(obj)) {
        if (obj->id >= FIRST_WILD) {
            RollWild(obj);
            return;
        }
        obj->gfxId = MON_OVERWORLD_TAG_START + RollCompanion();
        // One in 64 of the trainers' Pokemon are shiny.
        obj->param[2] = gf_rand() < 0x10000 / 64;
        return;
    }
    if (!IsTrainer(obj))
        return;

    u8 *state = obj->unkD8;
    u16 roll = gf_rand();
    unsigned sprite = (gf_rand() * NELEMS(sTrainerSprites)) >> 16;
    while (SpriteTaken(obj, sTrainerSprites[sprite]))
        sprite = (sprite + 1) % NELEMS(sTrainerSprites);
    obj->gfxId = sTrainerSprites[sprite];
    state[WAIT_FRAMES] = IsDuelist(obj) || IsSearcher(obj) ? 20 + (roll & 15) : 0;
    if (IsDuelist(obj)) {
        state[FIGHT_DIR] = obj->facingInit & 3;
        state[FOE_TURN] = roll >> 15;
        state[LUNGE_FRAME] = 0;
        return;
    }
    if (IsSearcher(obj)) {
        state[SEARCH_DIR] = obj->facingInit;
        state[SEARCH_LENGTH] = state[SEARCH_LEFT] = 3 + ((roll >> 4) & 3);
        state[SPAWN_TIMER] = 30 + ((roll >> 6) & 31);
        state[PHASE_LEFT] = 8 + (roll >> 11);
        return;
    }
    // SpawnRunner sets the position on the path.
    state[COUNT] = state[BLOCKED] = 0;
}

// Ignore only the object collision on our partner's tile. The paired step
// moves it onto the trainer's tile, even when turning around in a dead end.
static BOOL CanSwap(const LocalMapObject *mon, u32 collision, int x, int z)
{
    return collision == 4 && mon && mon->xCurr == x && mon->yCurr == z;
}

// Only search when blocked. Prefer passing on the right, then the left.
// A different retry delay per object breaks ties between approaching runners.
static BOOL FindPass(LocalMapObject *obj, LocalMapObject *mon, int facing, int stride)
{
    u8 *state = obj->unkD8;
    u8 queue[WIDTH * WIDTH], parent[WIDTH * WIDTH] = {0};
    int side = sRight[facing];
    int order[] = {side, side ^ 1, facing, facing ^ 1};
    int head = 0, tail = 1;
    parent[CENTER] = 1;
    queue[0] = CENTER;

    // Look for up to four possible points on the path beyond the obstacle.
    // When interrupted mid-detour, also allow the original rejoin tile.
    u8 goal[WIDTH * WIDTH] = {0};
    for (int i = state[COUNT] ? 0 : 1; i <= 4; i++) {
        int pos = state[AIM] + i * stride;
        if (pos < 0 || pos > WEST_END)
            break;
        int x, z;
        PathTile(pos, &x, &z);
        x += 3 - obj->xCurr;
        z += 3 - obj->yCurr;
        if ((unsigned)x < WIDTH && (unsigned)z < WIDTH)
            goal[z * WIDTH + x] = pos + 1;
    }

    for (int depth = 1; head < tail && depth <= MAX_STEPS; depth++) {
        int end = tail;
        while (head < end) {
            int cell = queue[head++];
            for (int i = 0; i < 4; i++) {
                int dir = order[i];
                int x = cell % WIDTH + sDX[dir], z = cell / WIDTH + sDZ[dir];
                if ((unsigned)x >= WIDTH || (unsigned)z >= WIDTH)
                    continue;
                int next = z * WIDTH + x;
                if (parent[next])
                    continue;
                parent[next] = dir + 1;
                int tx = obj->xCurr + x - 3, tz = obj->yCurr + z - 3;
                u32 collision = Runner_CheckTile(obj, tx, obj->hCurr, tz, dir);
                if (collision && !CanSwap(mon, collision, tx, tz))
                    continue;
                if (goal[next]) {
                    state[AIM] = goal[next] - 1;
                    state[COUNT] = 0;
                    while (next != CENTER) {
                        int step = parent[next] - 1;
                        state[STEPS + state[COUNT]++] = step;
                        next -= sDX[step] + WIDTH * sDZ[step];
                    }
                    return TRUE;
                }
                queue[tail++] = next;
            }
        }
    }
    return FALSE;
}

static LocalMapObject *Partner(LocalMapObject *obj)
{
    // Look up the live object each time. Field reloads can replace both objects.
    LocalMapObject *mon = GetMapObjectByID((void *)obj->unkB4, obj->id + TRAINERS);
    return mon && mon->unkC == MAP_R29 && mon->movement == 1 && mon->scriptId == 0 ? mon : NULL;
}

static void RunStep(LocalMapObject *obj, int dir, BOOL jump)
{
    Runner_SetFacing(obj, dir);
    Runner_StartMovement(obj, jump ? JUMP_DOWN_TWO : RUN_NORTH + dir);
    obj->flags |= MAPOBJECTFLAG_SINGLE_MOVEMENT;
}

// Send the companion onto the tile its trainer is about to leave. Call this
// before moving the trainer. Others still see both members as obstacles.
static void Follow(LocalMapObject *obj, LocalMapObject *mon)
{
    if (!mon)
        return;
    if (mon->xCurr == LEDGE_X && mon->yCurr == TAKEOFF_Z
        && obj->xCurr == LEDGE_X && obj->yCurr == LANDING_Z) {
        RunStep(mon, SOUTH, TRUE);
        return;
    }
    for (int dir = NORTH; dir <= EAST; dir++) {
        if (mon->xCurr + sDX[dir] == obj->xCurr && mon->yCurr + sDZ[dir] == obj->yCurr) {
            RunStep(mon, dir, FALSE);
            return;
        }
    }
}

// Run back and forth over a short stretch of grass. Turn at the end of the
// stretch, the edge of the grass or an obstacle, without stopping first.
static void SearchGrass(LocalMapObject *obj)
{
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    for (int tries = 0; tries < 2; tries++) {
        int dir = state[SEARCH_DIR] & 3;
        int x = obj->xCurr + sDX[dir], z = obj->yCurr + sDZ[dir];
        if (state[SEARCH_LEFT] && GetMetatileBehaviorAt(Runner_GetFieldSystem(obj), x, z) == TILE_GRASS) {
            u32 collision = Runner_CheckStep(obj, dir);
            if (!collision || CanSwap(mon, collision, x, z)) {
                state[SEARCH_LEFT]--;
                if (state[PHASE_LEFT])
                    state[PHASE_LEFT]--;
                state[TRAINER_DONE] = 0;
                Follow(obj, mon);
                RunStep(obj, dir, FALSE);
                return;
            }
        }
        state[SEARCH_DIR] = dir ^ 1;
        state[SEARCH_LEFT] = state[SEARCH_LENGTH];
    }
    // Boxed in on both sides.
    state[WAIT_FRAMES] = 4 + obj->id - FIRST_ID;
}

// Only a drawing offset changes, so each Pokemon keeps its tile. The native
// hop would play the ledge-jump sound on every attack. Use the second offset
// because the game clears faceVec on a standing Pokemon every frame.
static void Nudge(LocalMapObject *mon, int dir, int pixels)
{
    mon->unk88[0] = sDX[dir] * pixels * PIXEL;
    mon->unk88[2] = sDZ[dir] * pixels * PIXEL;
}

static LocalMapObject *Create(void *manager, int id, int script, int x, int z, int facing)
{
    // Route29Runner_Init rolls the sprite before the graphics load.
    ObjectEvent event = { .id = id, .gfxId = sTrainerSprites[0], .movement = 1, .script = script,
        .facing = facing, .xRange = 0xFFFF, .zRange = 0xFFFF, .x = x, .z = z };
    return MapObject_CreateFromEvent(manager, &event, MAP_R29);
}

// The game only frees a character's graphics on a map change. Follow what it
// does when it swaps a sprite, or the graphics slots would slowly fill up.
static void Remove(LocalMapObject *obj)
{
    void *manager = (void *)obj->unkB4;
    u32 gfxId = obj->gfxId;
    MapObject_Hide(obj);
    MapObject_FreeGraphics(manager, gfxId, obj);
    MapObject_Remove(obj);
}

static BOOL Within(const LocalMapObject *player, int x, int z, int width, int height)
{
    x -= player->xCurr;
    z -= player->yCurr;
    return x >= -width && x <= width && z >= -height && z <= height;
}

static void EndBattle(LocalMapObject *obj, LocalMapObject *foe)
{
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    if (mon)
        Nudge(mon, NORTH, 0);
    if (foe)
        Remove(foe);
    obj->scriptId = SCRIPT_TALK;
    state[WAIT_FRAMES] = 20;
    state[PHASE_LEFT] = 20 + (gf_rand() >> 11);
}

// Turn to face the Pokemon, which always follows one tile behind, and have a
// wild one appear in the grass beyond it.
static BOOL StartBattle(LocalMapObject *obj)
{
    void *manager = (void *)obj->unkB4;
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    int wildId = obj->id - FIRST_SEARCHER + FIRST_WILD;
    LocalMapObject *player = GetMapObjectByID(manager, 0xFF);
    int battles = 0;
    if (!mon || !player)
        return FALSE;
    for (int i = 0; i < SEARCHERS; i++) {
        LocalMapObject *foe = GetMapObjectByID(manager, FIRST_WILD + i);
        LocalMapObject *other = GetMapObjectByID(manager, FIRST_SEARCHER + i);
        if (!foe)
            continue;
        // A trainer on unloaded ground is frozen and would never finish.
        if (other && !Within(player, foe->xCurr, foe->yCurr, NEAR, NEAR))
            EndBattle(other, foe);
        else
            battles++;
    }
    if (battles >= MAX_WILD_BATTLES)
        return FALSE;
    int dir = NORTH;
    while (obj->xCurr + sDX[dir] != mon->xCurr || obj->yCurr + sDZ[dir] != mon->yCurr) {
        if (++dir > EAST)
            return FALSE;
    }
    int x = mon->xCurr + sDX[dir], z = mon->yCurr + sDZ[dir];
    if (GetMetatileBehaviorAt(Runner_GetFieldSystem(obj), x, z) != TILE_GRASS || Runner_CheckStep(mon, dir)
        || !Create(manager, wildId, 0, x, z, dir ^ 1))
        return FALSE;
    Runner_SetFacing(obj, dir);
    Runner_SetFacing(mon, dir);
    obj->scriptId = SCRIPT_BATTLE;
    state[FIGHT_DIR] = dir;
    state[LUNGE_FRAME] = 0;
    state[WAIT_FRAMES] = 30;
    u16 roll = gf_rand();
    state[FOE_TURN] = roll & 1;
    state[PHASE_LEFT] = 4 + (roll >> 13);
    return TRUE;
}

// Take turns attacking. Duelists battle for the whole visit. A wild battle
// ends when the trainer's Pokemon lands the last attack.
static void Fight(LocalMapObject *obj)
{
    u8 *state = obj->unkD8;
    int foeId = obj->id - FIRST_SEARCHER + FIRST_WILD;
    if (IsDuelist(obj)) {
        // The first duelist of each pair runs the battle for both.
        if ((obj->id - FIRST_DUELIST) & 1)
            return;
        foeId = obj->id + 1 + TRAINERS;
    }
    LocalMapObject *mon = Partner(obj);
    LocalMapObject *foe = GetMapObjectByID((void *)obj->unkB4, foeId);
    if (!mon || !foe || foe->unkC != MAP_R29) {
        if (IsSearcher(obj))
            EndBattle(obj, NULL);
        return;
    }
    if (state[WAIT_FRAMES]) {
        state[WAIT_FRAMES]--;
        return;
    }
    int frame = state[LUNGE_FRAME];
    if (frame >= (int)NELEMS(sLunge))
        frame = 0;
    int dir = state[FIGHT_DIR] & 3;
    BOOL foeTurn = state[FOE_TURN];
    Nudge(mon, dir, foeTurn ? sRecoil[frame] : sLunge[frame]);
    Nudge(foe, dir ^ 1, foeTurn ? sLunge[frame] : sRecoil[frame]);
    if (++frame == NELEMS(sLunge)) {
        frame = 0;
        state[FOE_TURN] = !foeTurn;
        state[WAIT_FRAMES] = 24 + (gf_rand() & 31);
        if (IsSearcher(obj)) {
            if (state[PHASE_LEFT])
                state[PHASE_LEFT]--;
            if (!state[PHASE_LEFT] && !foeTurn) {
                EndBattle(obj, foe);
                return;
            }
        }
    }
    state[LUNGE_FRAME] = frame;
}

// Out of view, on loaded ground and not on top of anyone.
static BOOL CanAppear(LocalMapObject *player, int x, int z)
{
    return !Within(player, x, z, HIDDEN_X - 1, HIDDEN_Z - 1)
        && !(Runner_CheckTile(player, x, player->hCurr, z, NORTH) & ~1);
}

// Pick a random point just out of view from which a runner soon passes the
// player, in either direction.
static BOOL SpawnRunner(void *manager, LocalMapObject *player, int id)
{
    int found[2] = {0}, start[2], x, z, tailX, tailZ;
    for (int aim = 0; aim <= WEST_END; aim++) {
        PathTile(aim, &x, &z);
        if (!Within(player, x, z, NEAR, NEAR) || !CanAppear(player, x, z))
            continue;
        for (int west = 0; west < 2; west++) {
            int stride = west ? 1 : -1;
            // The Pokemon starts one tile behind.
            int tail = aim - stride;
            if (tail < 0 || tail > WEST_END)
                continue;
            PathTile(tail, &tailX, &tailZ);
            if (!CanAppear(player, tailX, tailZ))
                continue;
            for (int i = 1; i <= APPROACH; i++) {
                int ahead = aim + i * stride;
                if (ahead < 0 || ahead > WEST_END)
                    break;
                int aheadX, aheadZ;
                PathTile(ahead, &aheadX, &aheadZ);
                if (Within(player, aheadX, aheadZ, SEEN_X, SEEN_Z)) {
                    if ((gf_rand() * ++found[west]) >> 16 == 0)
                        start[west] = aim;
                    break;
                }
            }
        }
    }
    // Choose the direction first. A bend in the path can offer many more
    // starting points on one side.
    int westbound = gf_rand() & 1;
    if (!found[westbound])
        westbound ^= 1;
    if (!found[westbound])
        return FALSE;

    PathTile(start[westbound], &x, &z);
    PathTile(start[westbound] - (westbound ? 1 : -1), &tailX, &tailZ);
    int facing = x == tailX ? (z < tailZ ? NORTH : SOUTH) : (x < tailX ? WEST : EAST);
    LocalMapObject *runner = Create(manager, id, SCRIPT_TALK, x, z, facing);
    if (!runner)
        return FALSE;
    runner->unkD8[AIM] = start[westbound];
    runner->unkD8[WESTBOUND] = westbound;
    Create(manager, id + TRAINERS, 0, tailX, tailZ, facing);
    return TRUE;
}

// Remove runners who have left the area around the player, and bring in new
// ones over time. The game stops updating a character while the ground under it
// is not loaded, so no single trainer can do this for the whole route. Every
// trainer in the event list calls it, and at least one is always near the
// player. They update in ID order, so an ID that has not gone up means that a
// new frame has begun.
static void ManageRunners(LocalMapObject *obj)
{
    void *manager = (void *)obj->unkB4;
    LocalMapObject *owner = GetMapObjectByID(manager, FIRST_SEARCHER);
    if (!owner)
        return;
    int last = owner->unkD8[SPAWN_CALLER];
    owner->unkD8[SPAWN_CALLER] = obj->id;
    if (obj->id > last)
        return;
    u8 *timer = &owner->unkD8[SPAWN_TIMER];
    LocalMapObject *player = GetMapObjectByID(manager, 0xFF);
    int freeId = 0;
    if (!player)
        return;
    for (int id = FIRST_ID; id < FIRST_ID + RUNNERS; id++) {
        LocalMapObject *runner = GetMapObjectByID(manager, id);
        if (!runner) {
            freeId = id;
            continue;
        }
        LocalMapObject *mon = Partner(runner);
        if (!IsTrainer(runner) || Within(player, runner->xCurr, runner->yCurr, NEAR, NEAR)
            || (mon && Within(player, mon->xCurr, mon->yCurr, NEAR, NEAR)))
            continue;
        if (mon)
            Remove(mon);
        Remove(runner);
        // Shadows and rustles notice on their next update. Do not reuse the ID
        // before then or they would attach to the new runner.
        if (*timer < 2)
            *timer = 2;
    }
    if (*timer) {
        --*timer;
        return;
    }
    // Three to seven seconds apart. Try again soon if there is no room, or if
    // the path is not near the player.
    *timer = freeId && SpawnRunner(manager, player, freeId) ? 90 + (gf_rand() & 127) : 15;
}

void Route29Runner_Update(LocalMapObject *obj)
{
    if (!IsTrainer(obj))
        return;
    if (IsDuelist(obj) || IsSearcher(obj))
        ManageRunners(obj);
    if (IsDuelist(obj) || obj->scriptId == SCRIPT_BATTLE) {
        Fight(obj);
        return;
    }

    u8 *state = obj->unkD8;
    if (obj->flags & MAPOBJECTFLAG_SINGLE_MOVEMENT) {
        // Tick both from the trainer's task, in order, so neither can start a
        // frame early or take an extra step when the player begins talking.
        LocalMapObject *mon = Partner(obj);
        if (!state[TRAINER_DONE])
            state[TRAINER_DONE] = Runner_TickMovement(obj);
        if (mon && (mon->flags & MAPOBJECTFLAG_SINGLE_MOVEMENT)) {
            if (!Runner_TickMovement(mon))
                return;
            mon->flags &= ~MAPOBJECTFLAG_SINGLE_MOVEMENT;
        }
        if (!state[TRAINER_DONE])
            return;
        obj->flags &= ~MAPOBJECTFLAG_SINGLE_MOVEMENT;
        state[WAIT_FRAMES] = 2;
    }
    if (state[WAIT_FRAMES]) {
        state[WAIT_FRAMES]--;
        return;
    }
    if (IsSearcher(obj)) {
        if (!state[PHASE_LEFT]) {
            if (StartBattle(obj))
                return;
            // No room, or too many battles already. Try again in a few steps.
            state[PHASE_LEFT] = 1 + (gf_rand() >> 13);
        }
        SearchGrass(obj);
        return;
    }

    if (state[AIM] > WEST_END || state[COUNT] > MAX_STEPS)
        return;
    int dir;
    if (state[COUNT]) {
        dir = state[STEPS + state[COUNT] - 1];
    } else {
        int x, z;
        PathTile(state[AIM], &x, &z);
        if (obj->xCurr == x && obj->yCurr == z) {
            // Out of sight past the border, about to be removed.
            if (state[AIM] == (state[WESTBOUND] ? WEST_END : 0))
                return;
            state[AIM] += state[WESTBOUND] ? 1 : -1;
            PathTile(state[AIM], &x, &z);
        }
        dir = obj->xCurr == x ? (obj->yCurr > z ? NORTH : SOUTH)
                              : (obj->xCurr > x ? WEST : EAST);
    }
    LocalMapObject *mon = Partner(obj);
    // The ledge itself is impassable to normal steps. Check the landing
    // instead, retaining the walking path if someone is already below.
    BOOL jump = !state[COUNT] && state[WESTBOUND] && dir == WEST
        && obj->xCurr == LEDGE_X && obj->yCurr == TAKEOFF_Z
        && !Runner_CheckTile(obj, LEDGE_X, obj->hCurr, LANDING_Z, SOUTH);
    u32 collision = jump ? 0 : Runner_CheckStep(obj, dir);
    if (collision && !CanSwap(mon, collision, obj->xCurr + sDX[dir], obj->yCurr + sDZ[dir])) {
        Runner_SetFacing(obj, dir);
        state[WAIT_FRAMES] = 4 + obj->id - FIRST_ID;
        // Map sections outside the loaded area can fail terrain checks.
        // Wait for them to load instead of repeatedly searching empty space.
        if (!(collision & 4) && !state[COUNT])
            return;
        if (++state[BLOCKED] < 2)
            return;
        int stride = state[WESTBOUND] ? 1 : -1;
        if (FindPass(obj, mon, dir, stride)) {
            state[WAIT_FRAMES] = 0;
        } else if (state[BLOCKED] >= 4 && FindPass(obj, mon, dir, -stride)) {
            state[WESTBOUND] ^= 1;
        } else {
            return;
        }
        state[BLOCKED] = 0;
        return;
    }
    Follow(obj, mon);
    state[BLOCKED] = 0;
    if (jump) {
        // Walk west along the foot of the ledge to (594, 402). Reuse the
        // detour stack so the normal obstacle checks still apply below.
        state[AIM] = REJOIN;
        state[COUNT] = 3;
        state[STEPS] = state[STEPS + 1] = state[STEPS + 2] = WEST;
        dir = SOUTH;
    } else if (state[COUNT]) {
        state[COUNT]--;
    }
    state[TRAINER_DONE] = 0;
    RunStep(obj, dir, jump);
}
