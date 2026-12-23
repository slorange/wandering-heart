#include "pokemon.h"
#include "constants/maps.h"
#include "constants/pokemon.h"
#include "constants/species.h"
#include "constants/wandering_dex.h"
#include "living_trainers.h"
#include "map_events_internal.h"
#include "trainer_species.h"

void LONG_CALL Runner_SetFacing(LocalMapObject *obj, int direction);
u32 LONG_CALL Runner_CheckStep(LocalMapObject *obj, int direction);
u32 LONG_CALL Runner_CheckTile(LocalMapObject *obj, int x, int height, int z, int direction);
void LONG_CALL Runner_StartMovement(LocalMapObject *obj, int command);
BOOL LONG_CALL Runner_TickMovement(LocalMapObject *obj);
FieldSystem *LONG_CALL Runner_GetFieldSystem(LocalMapObject *obj);
void LONG_CALL PlayerAvatar_UpdateMovement(void *avatar);
void LONG_CALL Field_InitFollower(FieldSystem *fsys);
u8 LONG_CALL MapHeader_GetWildEncounterBank(u32 mapId);
// Resident code. Without LONG_CALL the linker emits a broken ARM veneer.
#define ENCOUNTER_OVERLAY_CALL LONG_CALL
#include "encounter_overlay.h"
#include "encounter.h"
#include "constants/generated/ecology_compat.h"
#include "constants/generated/living_trainer_spots.h"
#include "script.h"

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
// one-way shortcut below and rejoin at REJOIN. Both ends lie more than
// RUNNER_NEAR tiles past the route's borders, so nobody on Route 29 sees a runner stop.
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
// bytes for a direction, the steps left before turning and the line's length.
// While stepping over to another line, SEARCH_DIR also holds SEARCH_SHIFTING
// and the direction to run in once there, in bits 2 and 3.
enum { SEARCH_DIR = AIM, SEARCH_LEFT = WESTBOUND, SEARCH_LENGTH = BLOCKED, TILE_GRASS = 2 };
enum { SEARCH_SHIFTING = 0x10, SHORTEST_LINE = 3 };

// Which wild Pokemon the map has, in the roster's ENCOUNTERS.
enum { ENCOUNTERS_KNOWN = 1, ENCOUNTERS_GRASS = 2, ENCOUNTERS_HEADBUTT = 4 };

// Distances in tiles from the player. The camera shows about 9 tiles to each
// side, 9 north and 7 south, and a tall Pokemon can reach in from further
// south. The game has at least 16 tiles of ground loaded in every direction.
enum { HIDDEN_X = 11, HIDDEN_Z = 13,
    // Runners are gone for good beyond this distance from the player.
    RUNNER_NEAR = 13, SEEN_X = 8, SEEN_Z = 7, APPROACH = 10,
    // Everyone else has map objects within this distance.
    NEAR = 15 };

// The roster is forgotten after three minutes on other maps.
enum { FORGET_FRAMES = 3 * 60 * 30 };

// Trainers in a battle stand still and animate both Pokemon. PHASE_LEFT counts
// the steps until a searcher looks for a battle, then the attacks until it ends.
// While FALLING counts down, the wild Pokemon is still dropping out of a tree.
enum { PHASE_LEFT = STEPS + 1, FOE_TURN, LUNGE_FRAME, FIGHT_DIR, FALLING, PIXEL = 0x1000 };

// Headbutters stand still. Their first state byte is the direction from their
// Pokemon to the tree. PHASE_LEFT counts the hits until a wild one drops out.
enum { TREE_DIR = AIM, HITS_PER_DROP = 2, FALL_FRAMES = 10 };

// The script a trainer runs when talked to. Each is one line of dialogue, and
// the range it is in says what the trainer is doing. Searchers and headbutters
// switch to the line LINES further on for a wild battle. Keep these in step
// with scr_seq_route29_runner.s.
enum {
    LINES = 4,
    SCRIPT_RUNNER = 10,
    SCRIPT_SEARCH = 16,
    SCRIPT_SEARCH_BATTLE = SCRIPT_SEARCH + LINES,
    SCRIPT_DUEL = SCRIPT_SEARCH_BATTLE + LINES,
    SCRIPT_HEADBUTT = SCRIPT_DUEL + LINES,
    SCRIPT_HEADBUTT_BATTLE = SCRIPT_HEADBUTT + LINES,
    SCRIPT_END = SCRIPT_HEADBUTT_BATTLE + LINES,
};

// Saved with every character, in param[1]. Raise it after changing the IDs or
// scripts. A continued game then replaces characters from an older version.
enum { LAYOUT = 1 };

// Nobody is in the map's event list. ManageTrainers creates everyone near the
// player. Runners are only passing through. The regulars, who are searchers,
// duelists or headbutters, each have a record in gLivingTrainers, so the player finds them again.
// Runners come first, then the regulars, then every trainer's Pokemon in the
// same order, then the regulars' wild opponents. Two duelists have
// neighbouring IDs, and the first one is an even number of IDs from FIRST_REGULAR.
enum {
    FIRST_ID = 13,
    RUNNERS = 6,
    // The most runners at once. Each ID has its own line of dialogue.
    RUNNERS_SHOWN = 3,
    REGULARS = LIVING_TRAINERS_MAX,
    FIRST_REGULAR = FIRST_ID + RUNNERS,
    TRAINERS = RUNNERS + REGULARS,
    FIRST_WILD = FIRST_ID + 2 * TRAINERS,
};
_Static_assert(SCRIPT_RUNNER + RUNNERS == SCRIPT_SEARCH, "each runner needs a line");

// Duelists and headbutters keep this far from each other, on one axis.
enum { SPREAD = 12 };

// Character graphics slots to use at most, out of 29. Harvesting an Apricorn
// tree needs two more.
enum { GRAPHICS_LIMIT = 27 };

// Largest texture sizes. TEXTURE_SPARE is for the player's follower and field
// effects. The game does not notice when texture memory runs out. It would draw
// the new sprite over the map's textures.
enum { TRAINER_TEXTURE = 0x1800, POKEMON_TEXTURE = 0x4000, TEXTURE_SPARE = 0x4000 };

typedef struct TextureBlock {
    u32 address, size;
    struct TextureBlock *prev, *next;
} TextureBlock;
extern TextureBlock *gFreeTextures;

// Pixels towards the opponent on each frame, for the attacker and its target.
static const s8 sLunge[] = {1, 3, 6, 6, 4, 3, 2, 1, 0};
static const s8 sRecoil[] = {0, 0, -1, -3, -3, -2, -1, -1, 0};
// Towards the tree, after a short run-up.
static const s8 sHeadbutt[] = {-1, -2, -3, -4, -4, 2, 8, 7, 4, 2, 1, 0};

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
    if (obj->unkC != MAP_R29 || obj->id < FIRST_ID || obj->id >= FIRST_ID + TRAINERS)
        return FALSE;
    return obj->id < FIRST_REGULAR ? obj->scriptId >= SCRIPT_RUNNER && obj->scriptId < SCRIPT_SEARCH
        : obj->scriptId >= SCRIPT_SEARCH && obj->scriptId < SCRIPT_END;
}

static BOOL IsSearcher(int script)
{
    return script >= SCRIPT_SEARCH && script < SCRIPT_DUEL;
}

static BOOL IsDuelist(int script)
{
    return script >= SCRIPT_DUEL && script < SCRIPT_HEADBUTT;
}

static BOOL IsHeadbutter(int script)
{
    return script >= SCRIPT_HEADBUTT;
}

static BOOL IsInWildBattle(int script)
{
    return (script >= SCRIPT_SEARCH_BATTLE && script < SCRIPT_DUEL) || script >= SCRIPT_HEADBUTT_BATTLE;
}

static BOOL IsPokemon(const LocalMapObject *obj)
{
    return obj->unkC == MAP_R29 && obj->id >= FIRST_ID + TRAINERS
        && obj->id < FIRST_WILD + REGULARS && obj->scriptId == 0;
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

static LivingTrainer *Record(int id)
{
    return &gLivingTrainers.trainers[id - FIRST_REGULAR];
}

// Pick a trainer sprite that nobody else on the route has.
static u16 RollSprite(void *manager)
{
    unsigned sprite = (gf_rand() * NELEMS(sTrainerSprites)) >> 16;
    for (int id = FIRST_ID; id < FIRST_ID + TRAINERS; id++) {
        LocalMapObject *runner = id < FIRST_REGULAR ? GetMapObjectByID(manager, id) : NULL;
        int taken = id >= FIRST_REGULAR ? Record(id)->gfxId : runner ? runner->gfxId : 0;
        if (taken == sTrainerSprites[sprite]) {
            // Check everyone again for the next sprite.
            sprite = (sprite + 1) % NELEMS(sTrainerSprites);
            id = FIRST_ID - 1;
        }
    }
    return sTrainerSprites[sprite];
}

// Base forms already have entries in the field's expanded graphics table.
static u16 RollCompanion(void)
{
    unsigned species;
    do {
        unsigned slot = (gf_rand() * (SPECIES_ARCEUS + NELEMS(sWanderingDexExtras))) >> 16;
        species = slot < SPECIES_ARCEUS ? slot + 1 : sWanderingDexExtras[slot - SPECIES_ARCEUS];
    } while (IsTrainerBannedSpecies(species));
    // One in 64 of the trainers' Pokemon are shiny.
    return (MON_OVERWORLD_TAG_START + species) | (gf_rand() < 0x10000 / 64 ? LIVING_TRAINER_SHINY : 0);
}

// Whether the wild encounter generator has Pokemon for this map and method.
// Without any it does not fail, but returns its placeholder species.
static BOOL HasWildPokemon(const struct EncounterOverlayApi *api, u32 mapId, BOOL headbutt)
{
    return api->rollSpecies(MapHeader_GetWildEncounterBank(mapId),
        headbutt ? ECOLOGY_METHOD_HEADBUTT : ECOLOGY_METHOD_LAND) != 0;
}

// Roll a wild Pokemon exactly as an encounter on this map would, in the grass or
// from a tree, then keep only its sprite and whether it is shiny. This never returns a roamer. Keep the
// overlay open throughout, so that it only loads once.
static BOOL RollWild(FieldSystem *fsys, ObjectEvent *event, BOOL headbutt)
{
    BOOL owned;
    struct PartyPokemon *mon = NULL;
    const struct EncounterOverlayApi *api = EncounterOverlay_Open(&owned);
    if (!api)
        return FALSE;
    if (HasWildPokemon(api, fsys->location->mapId, headbutt)) {
        // Refresh the level cap, which can be left over from the previous map.
        api->cacheCap(fsys);
        mon = api->createWild(headbutt ? WILD_ENCOUNTERTYPE_HEADBUTT : WILD_ENCOUNTERTYPE_LAND, 255, 32);
    }
    EncounterOverlay_Close(owned);
    if (!mon)
        return FALSE;
    event->gfxId = get_mon_ow_tag(GetMonData(mon, MON_DATA_SPECIES, NULL), GetMonData(mon, MON_DATA_FORM, NULL),
        GetMonData(mon, MON_DATA_GENDER, NULL) == POKEMON_GENDER_FEMALE);
    event->param[2] = MonIsShiny(mon) != 0;
    sys_FreeMemoryEz(mon);
    return TRUE;
}

static int Random(int count)
{
    return (gf_rand() * count) >> 16;
}

// Whether anyone is less than this far from a tile, on both axes.
static BOOL IsAnyoneNear(int x, int z, int distance)
{
    for (int id = FIRST_REGULAR; id < FIRST_ID + TRAINERS; id++) {
        const LivingTrainer *trainer = Record(id);
        int dx = trainer->x - x, dz = trainer->z - z;
        if (trainer->gfxId && dx > -distance && dx < distance && dz > -distance && dz < distance)
            return TRUE;
    }
    return FALSE;
}

// Pick four tiles in a row inside an area. Set X and Z to the first one and
// return the direction to the others.
static int PickRow(const LivingTrainerArea *area, BOOL vertical, int *x, int *z)
{
    int dir = vertical ? SOUTH : EAST;
    *x = area->x + Random(area->width - 3 * sDX[dir]);
    *z = area->z + Random(area->height - 3 * sDZ[dir]);
    if (gf_rand() & 1) {
        *x += 3 * sDX[dir];
        *z += 3 * sDZ[dir];
        dir ^= 1;
    }
    return dir;
}

// Roll a new person, their Pokemon and a line that nobody else has. SCRIPT is
// the first script for what they are doing.
static LivingTrainer *RollTrainer(void *manager, int id, int script, int x, int z, int behind)
{
    LivingTrainer *trainer = Record(id);
    int line = Random(LINES);
    for (int i = FIRST_REGULAR; i < FIRST_ID + TRAINERS; i++) {
        int taken = Record(i)->script;
        if (IsInWildBattle(taken))
            taken -= LINES;
        if (taken == script + line) {
            line = (line + 1) % LINES;
            i = FIRST_REGULAR - 1;
        }
    }
    trainer->gfxId = RollSprite(manager);
    trainer->pokemon = RollCompanion();
    trainer->x = x;
    trainer->z = z;
    trainer->behind = behind;
    trainer->script = script + line;
    return trainer;
}
// RollRegulars never gives more people the same role.
_Static_assert(LINES >= 4, "everyone needs their own line");

// Place a searcher in a random grass area where nobody is yet.
static void RollSearcher(void *manager, int id)
{
    int first = Random(NELEMS(sGrassAreas));
    for (int i = 0; i < (int)NELEMS(sGrassAreas); i++) {
        const LivingTrainerArea *area = &sGrassAreas[(first + i) % NELEMS(sGrassAreas)];
        BOOL taken = FALSE;
        for (int other = FIRST_REGULAR; other < FIRST_ID + TRAINERS; other++) {
            const LivingTrainer *trainer = Record(other);
            taken |= trainer->gfxId && trainer->x >= area->x && trainer->x < area->x + area->width
                && trainer->z >= area->z && trainer->z < area->z + area->height;
        }
        if (taken)
            continue;
        BOOL vertical = area->width < 4 || (area->height >= 4 && (gf_rand() & 1));
        int x, z, dir = PickRow(area, vertical, &x, &z);
        // Their Pokemon is on the first tile.
        LivingTrainer *trainer = RollTrainer(manager, id, SCRIPT_SEARCH, x + sDX[dir], z + sDZ[dir], dir ^ 1);
        trainer->state[SEARCH_DIR] = dir;
        trainer->state[SEARCH_LENGTH] = trainer->state[SEARCH_LEFT] = SHORTEST_LINE + Random(4);
        trainer->phase = 8 + Random(32);
        return;
    }
}

// Place two duelists and their Pokemon in a clear row, away from other pairs.
static void RollDuel(void *manager, int id)
{
    for (int tries = 0; tries < 16; tries++) {
        int area = Random(NELEMS(sDuelAreas));
        int x, z, dir = PickRow(&sDuelAreas[area], area >= DUEL_AREAS_EAST, &x, &z);
        if (IsAnyoneNear(x, z, SPREAD))
            continue;
        RollTrainer(manager, id, SCRIPT_DUEL, x, z, dir);
        RollTrainer(manager, id + 1, SCRIPT_DUEL, x + 3 * sDX[dir], z + 3 * sDZ[dir], dir ^ 1);
        return;
    }
}

// Place a headbutter's Pokemon next to a tree, with its trainer on one side and
// room for a wild one on the other.
static void RollHeadbutter(void *manager, int id)
{
    for (int tries = 0; tries < 16; tries++) {
        const LivingTrainerTree *spot = &sHeadbuttTrees[Random(NELEMS(sHeadbuttTrees))];
        if (IsAnyoneNear(spot->x, spot->z, SPREAD))
            continue;
        int side = sRight[spot->tree] ^ (gf_rand() & 1);
        LivingTrainer *trainer = RollTrainer(manager, id, SCRIPT_HEADBUTT,
            spot->x + sDX[side], spot->z + sDZ[side], side ^ 1);
        trainer->state[TREE_DIR] = spot->tree;
        trainer->phase = HITS_PER_DROP;
        return;
    }
}

// Fill the empty records with four or three searchers and one duel, or with
// two searchers and two duels, plus one or two headbutters.
static void RollRegulars(void *manager)
{
    int mix = Random(3);
    int searchers = 4 - mix, duels = mix == 2 ? 2 : 1, headbutters = 1 + Random(2);
    for (int id = FIRST_REGULAR; id < FIRST_ID + TRAINERS; id++) {
        // A continued game can already have some.
        int script = Record(id)->script;
        if (IsDuelist(script))
            duels -= (id - FIRST_REGULAR) & 1;
        else if (IsHeadbutter(script))
            headbutters--;
        else if (IsSearcher(script))
            searchers--;
    }
    // Place duels first, because they keep their distance from everyone.
    for (int id = FIRST_ID + TRAINERS - 2; id >= FIRST_REGULAR; id -= 2) {
        if (duels > 0 && !Record(id)->gfxId && !Record(id + 1)->gfxId) {
            RollDuel(manager, id);
            duels--;
        }
    }
    for (int id = FIRST_REGULAR; id < FIRST_ID + TRAINERS; id++) {
        if (Record(id)->gfxId)
            continue;
        if (headbutters > 0) {
            RollHeadbutter(manager, id);
            headbutters--;
        } else if (searchers > 0) {
            RollSearcher(manager, id);
            searchers--;
        }
    }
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

// Count the clear grass tiles in a row from the tile after X, Z, up to MAX.
static int ClearGrass(LocalMapObject *obj, const LocalMapObject *mon, int x, int z, int dir, int max)
{
    int count = 0;
    while (count < max) {
        x += sDX[dir];
        z += sDZ[dir];
        if (GetMetatileBehaviorAt(Runner_GetFieldSystem(obj), x, z) != TILE_GRASS)
            break;
        u32 collision = Runner_CheckTile(obj, x, obj->hCurr, z, dir);
        if (collision && !CanSwap(mon, collision, x, z))
            break;
        count++;
    }
    return count;
}

// Step over one or two tiles, then run in direction NEXT.
static BOOL StepOver(LocalMapObject *obj, const LocalMapObject *mon, int next, int roll)
{
    u8 *state = obj->unkD8;
    for (int i = 0; i < 4; i++) {
        int option = i ^ (roll & 3);
        int side = sRight[next] ^ (option & 1), width = 1 + (option >> 1);
        if (ClearGrass(obj, mon, obj->xCurr, obj->yCurr, side, width) == width
            && ClearGrass(obj, mon, obj->xCurr + width * sDX[side], obj->yCurr + width * sDZ[side],
                next, SHORTEST_LINE) == SHORTEST_LINE) {
            state[SEARCH_DIR] = side | next << 2 | SEARCH_SHIFTING;
            state[SEARCH_LEFT] = width;
            return TRUE;
        }
    }
    return FALSE;
}

// Run a line across the current one.
static BOOL TurnAcross(LocalMapObject *obj, const LocalMapObject *mon, int dir, int roll)
{
    for (int i = 0; i < 2; i++) {
        int side = sRight[dir] ^ i ^ (roll & 1);
        if (ClearGrass(obj, mon, obj->xCurr, obj->yCurr, side, SHORTEST_LINE) == SHORTEST_LINE) {
            obj->unkD8[SEARCH_DIR] = side;
            obj->unkD8[SEARCH_LEFT] = obj->unkD8[SEARCH_LENGTH];
            return TRUE;
        }
    }
    return FALSE;
}

// Choose what to do at the end of a line. Mostly run back along it. Sometimes
// switch to a line next to it (20%) or across it (10%). If someone is IN_WAY,
// go around them or switch, and only run back if no other line is free.
static void ChooseLine(LocalMapObject *obj, const LocalMapObject *mon, int dir, BOOL inWay)
{
    u8 *state = obj->unkD8;
    int choice = (gf_rand() * 10) >> 16;
    u16 roll = gf_rand();
    int length = state[SEARCH_LENGTH];
    state[SEARCH_LENGTH] = SHORTEST_LINE + ((roll >> 4) & 3);
    if (inWay && StepOver(obj, mon, dir, roll))
        return;
    if ((inWay || choice == 7 || choice == 8) && StepOver(obj, mon, dir ^ 1, roll))
        return;
    if ((inWay || choice == 9) && TurnAcross(obj, mon, dir, roll))
        return;
    state[SEARCH_DIR] = dir ^ 1;
    state[SEARCH_LEFT] = state[SEARCH_LENGTH] = length;
}

// Run back and forth over a short stretch of grass. A line ends after its
// length, at the edge of the grass or at an obstacle. Never stop between lines.
static void SearchGrass(LocalMapObject *obj)
{
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    for (int tries = 0; tries < 4; tries++) {
        int dir = state[SEARCH_DIR] & 3;
        int x = obj->xCurr + sDX[dir], z = obj->yCurr + sDZ[dir];
        BOOL inWay = FALSE;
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
            inWay = collision == 4;
        }
        if (state[SEARCH_DIR] & SEARCH_SHIFTING) {
            // Start the new line, even if the way over got blocked.
            state[SEARCH_DIR] = (state[SEARCH_DIR] >> 2) & 3;
            state[SEARCH_LEFT] = state[SEARCH_LENGTH];
        } else {
            ChooseLine(obj, mon, dir, inWay);
        }
    }
    // Boxed in on every side.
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

// Draw a Pokemon in the air, as it is this many frames before it lands.
static void Raise(LocalMapObject *mon, int frames)
{
    mon->unk88[1] = frames * frames * PIXEL / 2;
}

static ObjectEvent MakeEvent(int id, int gfxId, int script, int x, int z, int facing)
{
    ObjectEvent event = { .id = id, .gfxId = gfxId & ~LIVING_TRAINER_SHINY, .movement = 1, .script = script,
        .facing = facing, .param = {0, LAYOUT, gfxId / LIVING_TRAINER_SHINY}, .xRange = 0xFFFF, .zRange = 0xFFFF,
        .x = x, .z = z };
    return event;
}

// Whether the graphics slots and texture memory can take more characters,
// whichever sprites they roll.
static BOOL HasRoom(void *manager, int trainers, int pokemon)
{
    const LocalMapObject *objects = *(LocalMapObject **)((u8 *)manager + 0x124);
    int max = *(int *)((u8 *)manager + 4);
    int used = 0;
    for (int i = 0; i < max; i++) {
        if (!(objects[i].flags & MAPOBJECTFLAG_ACTIVE))
            continue;
        int j = 0;
        while (j < i && (!(objects[j].flags & MAPOBJECTFLAG_ACTIVE) || objects[j].gfxId != objects[i].gfxId))
            j++;
        used += j == i;
    }
    if (used + trainers + pokemon > GRAPHICS_LIMIT)
        return FALSE;
    u32 need = TEXTURE_SPARE + trainers * TRAINER_TEXTURE + pokemon * POKEMON_TEXTURE;
    for (const TextureBlock *block = gFreeTextures; block; block = block->next) {
        if (block->size >= need)
            return TRUE;
    }
    return FALSE;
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
    obj->scriptId -= LINES;
    state[WAIT_FRAMES] = 20;
    state[LUNGE_FRAME] = 0;
    state[PHASE_LEFT] = IsHeadbutter(obj->scriptId) ? HITS_PER_DROP : 20 + (gf_rand() >> 11);
}

// Return the direction from a trainer to their Pokemon, or -1 if they are not
// side by side.
static int FindPartner(const LocalMapObject *obj, const LocalMapObject *mon)
{
    for (int dir = NORTH; dir <= EAST; dir++) {
        if (obj->xCurr + sDX[dir] == mon->xCurr && obj->yCurr + sDZ[dir] == mon->yCurr)
            return dir;
    }
    return -1;
}

// Turn to face the Pokemon and have a wild one appear beyond it, in the grass
// or falling out of the tree.
static BOOL StartBattle(LocalMapObject *obj)
{
    void *manager = (void *)obj->unkB4;
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    int wildId = obj->id - FIRST_REGULAR + FIRST_WILD;
    LocalMapObject *player = GetMapObjectByID(manager, 0xFF);
    if (!mon || !player || GetMapObjectByID(manager, wildId)
        || !Within(player, obj->xCurr, obj->yCurr, HIDDEN_X, HIDDEN_Z))
        return FALSE;
    BOOL headbutt = IsHeadbutter(obj->scriptId);
    int dir = FindPartner(obj, mon);
    if (dir < 0)
        return FALSE;
    int x = mon->xCurr + sDX[dir], z = mon->yCurr + sDZ[dir];
    if ((!headbutt && GetMetatileBehaviorAt(Runner_GetFieldSystem(obj), x, z) != TILE_GRASS)
        || Runner_CheckStep(mon, dir) || !HasRoom(manager, 0, 1))
        return FALSE;
    ObjectEvent event = MakeEvent(wildId, 0, 0, x, z, dir ^ 1);
    if (!RollWild(Runner_GetFieldSystem(obj), &event, headbutt))
        return FALSE;
    LocalMapObject *wild = MapObject_CreateFromEvent(manager, &event, MAP_R29);
    if (!wild)
        return FALSE;
    state[FALLING] = headbutt ? FALL_FRAMES : 0;
    Raise(wild, state[FALLING]);
    Runner_SetFacing(obj, dir);
    Runner_SetFacing(mon, dir);
    obj->scriptId += LINES;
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
    int foeId = obj->id - FIRST_REGULAR + FIRST_WILD;
    BOOL duel = IsDuelist(obj->scriptId);
    if (duel) {
        // The first duelist of each pair runs the battle for both.
        if ((obj->id - FIRST_REGULAR) & 1)
            return;
        foeId = obj->id + 1 + TRAINERS;
    }
    LocalMapObject *mon = Partner(obj);
    LocalMapObject *foe = GetMapObjectByID((void *)obj->unkB4, foeId);
    if (!mon || !foe || foe->unkC != MAP_R29) {
        if (!duel)
            EndBattle(obj, NULL);
        return;
    }
    if (state[FALLING])
        Raise(foe, --state[FALLING]);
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
        if (!duel) {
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

// Have the Pokemon ram the tree. A wild one drops out every other time.
static void Headbutt(LocalMapObject *obj)
{
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    int dir = mon ? FindPartner(obj, mon) : -1;
    if (dir < 0)
        return;
    int frame = state[LUNGE_FRAME], tree = state[TREE_DIR] & 3;
    if (!frame) {
        // They may have turned for a battle or to talk to the player.
        Runner_SetFacing(obj, dir);
        Runner_SetFacing(mon, tree);
    }
    Nudge(mon, tree, sHeadbutt[frame]);
    if (++frame < (int)NELEMS(sHeadbutt)) {
        state[LUNGE_FRAME] = frame;
        return;
    }
    state[LUNGE_FRAME] = 0;
    state[WAIT_FRAMES] = 40 + (gf_rand() & 31);
    if (state[PHASE_LEFT])
        state[PHASE_LEFT]--;
    // If there is no room or the player is in the way, try after two more hits.
    if (!state[PHASE_LEFT] && !StartBattle(obj))
        state[PHASE_LEFT] = HITS_PER_DROP;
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
        if (!Within(player, x, z, RUNNER_NEAR, RUNNER_NEAR) || !CanAppear(player, x, z))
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
    ObjectEvent event = MakeEvent(id, RollSprite(manager), SCRIPT_RUNNER + id - FIRST_ID, x, z, facing);
    LocalMapObject *runner = MapObject_CreateFromEvent(manager, &event, MAP_R29);
    if (!runner)
        return FALSE;
    memset(runner->unkD8, 0, sizeof(runner->unkD8));
    runner->unkD8[AIM] = start[westbound];
    runner->unkD8[WESTBOUND] = westbound;
    event = MakeEvent(id + TRAINERS, RollCompanion(), 0, tailX, tailZ, facing);
    MapObject_CreateFromEvent(manager, &event, MAP_R29);
    return TRUE;
}

static BOOL IsOccupied(void *manager, int x, int z)
{
    const LocalMapObject *objects = *(LocalMapObject **)((u8 *)manager + 0x124);
    int max = *(int *)((u8 *)manager + 4);
    for (int i = 0; i < max; i++) {
        if ((objects[i].flags & MAPOBJECTFLAG_ACTIVE) && objects[i].xCurr == x && objects[i].yCurr == z)
            return TRUE;
    }
    return FALSE;
}

static int GroupSize(int id)
{
    return id >= FIRST_REGULAR && IsDuelist(Record(id)->script) ? 2 : 1;
}

// Copy a trainer's map objects into their record, so that it is up to date
// whenever they are removed, even by the game on a map change.
static void Remember(LocalMapObject *obj)
{
    LivingTrainer *trainer = Record(obj->id);
    trainer->gfxId = obj->gfxId;
    trainer->script = obj->scriptId;
    trainer->x = obj->xCurr;
    trainer->z = obj->yCurr;
    memcpy(trainer->state, obj->unkD8, sizeof(trainer->state));
    trainer->phase = obj->unkD8[PHASE_LEFT];
    LocalMapObject *mon = Partner(obj);
    if (mon) {
        trainer->pokemon = mon->gfxId | (mon->param[2] & 1 ? LIVING_TRAINER_SHINY : 0);
        int dir = FindPartner(obj, mon);
        if (dir >= 0)
            trainer->behind = dir;
    } else if (!trainer->pokemon) {
        trainer->pokemon = RollCompanion();
    }
    trainer->wild = 0;
    if (IsInWildBattle(obj->scriptId)) {
        LocalMapObject *foe = GetMapObjectByID((void *)obj->unkB4, obj->id - FIRST_REGULAR + FIRST_WILD);
        if (foe)
            trainer->wild = foe->gfxId | (foe->param[2] & 1 ? LIVING_TRAINER_SHINY : 0);
    }
}

// Take the whole group away once everyone in it is far from the player: a
// trainer or a pair of duelists, their Pokemon and any wild opponent.
static BOOL HideIfFar(void *manager, LocalMapObject *player, int id, int distance)
{
    for (int pass = 0; pass < 2; pass++) {
        for (int i = id; i < id + GroupSize(id); i++) {
            int ids[] = {i + TRAINERS, i, i - FIRST_REGULAR + FIRST_WILD};
            for (int j = 0; j < (i >= FIRST_REGULAR ? 3 : 2); j++) {
                LocalMapObject *obj = GetMapObjectByID(manager, ids[j]);
                if (!obj)
                    continue;
                if (pass)
                    Remove(obj);
                else if (Within(player, obj->xCurr, obj->yCurr, distance, distance))
                    return FALSE;
            }
        }
    }
    return TRUE;
}

// Give a trainer or a pair of duelists their map objects back, as they were.
// While the screen is still black they can appear in view. The ground may not
// be loaded yet, so then only keep clear of the player and other characters.
static BOOL ShowIfNear(void *manager, LocalMapObject *player, int id, BOOL arriving)
{
    int count = GroupSize(id), wild = 0;
    if (!Record(id)->gfxId)
        return FALSE;
    for (int i = id; i < id + count; i++) {
        const LivingTrainer *trainer = Record(i);
        wild += trainer->wild != 0;
        for (int j = 0; j < (trainer->wild ? 3 : 2); j++) {
            int x = trainer->x + j * sDX[trainer->behind], z = trainer->z + j * sDZ[trainer->behind];
            if (!Within(player, x, z, NEAR, NEAR)
                || (arriving ? Within(player, x, z, 1, 1) || IsOccupied(manager, x, z) : !CanAppear(player, x, z)))
                return FALSE;
        }
    }
    if (!HasRoom(manager, count, count + wild))
        return FALSE;

    for (int i = id; i < id + count; i++) {
        LivingTrainer *trainer = Record(i);
        BOOL battle = IsDuelist(trainer->script) || IsInWildBattle(trainer->script);
        BOOL headbutt = IsHeadbutter(trainer->script);
        int dir = trainer->behind, dx = sDX[dir], dz = sDZ[dir];
        // Searchers have their Pokemon behind them. The others face it.
        int facing = battle || headbutt ? dir : dir ^ 1;
        ObjectEvent event = MakeEvent(i, trainer->gfxId, trainer->script,
            trainer->x, trainer->z, facing);
        LocalMapObject *obj = MapObject_CreateFromEvent(manager, &event, MAP_R29);
        if (!obj)
            return FALSE;
        u8 *state = obj->unkD8;
        memset(state, 0, sizeof(obj->unkD8));
        memcpy(state, trainer->state, sizeof(trainer->state));
        state[PHASE_LEFT] = trainer->phase;
        if (battle) {
            u16 roll = gf_rand();
            state[FIGHT_DIR] = dir;
            state[FOE_TURN] = roll >> 15;
            state[WAIT_FRAMES] = 20 + (roll & 15);
        }
        if (headbutt && !battle)
            facing = trainer->state[TREE_DIR] & 3;
        event = MakeEvent(i + TRAINERS, trainer->pokemon, 0, trainer->x + dx, trainer->z + dz, facing);
        MapObject_CreateFromEvent(manager, &event, MAP_R29);
        if (trainer->wild) {
            event = MakeEvent(i - FIRST_REGULAR + FIRST_WILD, trainer->wild, 0,
                trainer->x + 2 * dx, trainer->z + 2 * dz, dir ^ 1);
            MapObject_CreateFromEvent(manager, &event, MAP_R29);
        }
    }
    return TRUE;
}

// Whether a regular can be on this map. Searchers and headbutters need wild
// Pokemon to find.
static BOOL CanLiveHere(int script, u32 mapId)
{
    LivingTrainerRoster *roster = &gLivingTrainers;
    if (IsDuelist(script))
        return TRUE;
    if (!roster->encounters) {
        BOOL owned;
        const struct EncounterOverlayApi *api = EncounterOverlay_Open(&owned);
        if (!api)
            return FALSE;
        roster->encounters = ENCOUNTERS_KNOWN | (HasWildPokemon(api, mapId, FALSE) ? ENCOUNTERS_GRASS : 0)
            | (HasWildPokemon(api, mapId, TRUE) ? ENCOUNTERS_HEADBUTT : 0);
        EncounterOverlay_Close(owned);
    }
    return roster->encounters & (IsHeadbutter(script) ? ENCOUNTERS_HEADBUTT : ENCOUNTERS_GRASS);
}

// Remove characters that an older version of the hack saved on this map.
static void RemoveOldLayout(void *manager)
{
    LocalMapObject *objects = *(LocalMapObject **)((u8 *)manager + 0x124);
    int max = *(int *)((u8 *)manager + 4);
    for (int i = 0; i < max; i++) {
        LocalMapObject *obj = &objects[i];
        if ((obj->flags & MAPOBJECTFLAG_ACTIVE) && obj->unkC == MAP_R29 && obj->movement == 1
            && obj->id >= FIRST_ID && obj->id < FIRST_WILD + REGULARS && obj->param[1] != LAYOUT) {
            Remove(obj);
            gLivingTrainers.cooldown = 3;
        }
    }
}

// Decide who has map objects, and keep the records of everyone but the runners
// up to date. ARRIVING means that the screen is still black.
static void ManageTrainers(FieldSystem *fsys, BOOL arriving)
{
    LivingTrainerRoster *roster = &gLivingTrainers;
    u32 mapId = fsys->location->mapId;
    if (mapId != MAP_R29) {
        // Everyone is still there if the player soon returns.
        if (roster->mapId && ++roster->away >= FORGET_FRAMES)
            roster->mapId = 0;
        return;
    }
    void *manager = fsys->mapObjectMan;
    LocalMapObject *player = GetMapObjectByID(manager, 0xFF);
    if (!player)
        return;
    BOOL fresh = roster->mapId != mapId;
    if (fresh) {
        memset(roster, 0, sizeof(*roster));
        roster->mapId = mapId;
    }
    roster->away = 0;
    if (arriving) {
        roster->cooldown = 0;
        roster->spawnTimer = 30;
    }

    // A saved game brings back the map objects but not the roster. Remember
    // them first, then roll everyone else.
    if (fresh)
        RemoveOldLayout(manager);
    u32 shown = 0;
    int runners = 0;
    for (int id = FIRST_ID; id < FIRST_ID + TRAINERS; id++) {
        LocalMapObject *obj = GetMapObjectByID(manager, id);
        if (obj && IsTrainer(obj)) {
            shown |= 1 << (id - FIRST_ID);
            if (id < FIRST_REGULAR)
                runners++;
            else
                Remember(obj);
        }
    }
    if (fresh)
        RollRegulars(manager);

    // Shadows and rustles notice a removal on their next update. Wait before
    // reusing the ID or they would attach to the new character. Waiting also
    // lets new graphics load, so that HasRoom counts them.
    if (roster->cooldown)
        roster->cooldown--;
    if (roster->spawnTimer)
        roster->spawnTimer--;
    for (int id = FIRST_ID; id < FIRST_ID + TRAINERS; id += GroupSize(id)) {
        if (shown & (1 << (id - FIRST_ID))) {
            if (HideIfFar(manager, player, id, id < FIRST_REGULAR ? RUNNER_NEAR : NEAR))
                roster->cooldown = 2;
        } else if (id >= FIRST_REGULAR && !roster->cooldown
            && CanLiveHere(Record(id)->script, mapId)
            && ShowIfNear(manager, player, id, arriving) && !arriving) {
            roster->cooldown = 2;
        }
    }
    if (arriving || roster->spawnTimer || roster->cooldown)
        return;
    // Three to seven seconds apart. Try again soon if there is no room, or if
    // the path is not near the player.
    roster->spawnTimer = 15;
    if (runners >= RUNNERS_SHOWN || !HasRoom(manager, 1, 1))
        return;
    int id = FIRST_ID + ((gf_rand() * RUNNERS) >> 16);
    while (shown & (1 << (id - FIRST_ID)))
        id = id + 1 < FIRST_REGULAR ? id + 1 : FIRST_ID;
    if (SpawnRunner(manager, player, id))
        roster->spawnTimer = 90 + (gf_rand() & 127);
}

// The field's main loop calls this once a frame, but only while the player can
// move. Nobody appears or vanishes during a script, a menu or a fade.
void LivingTrainers_FieldFrame(void *avatar)
{
    PlayerAvatar_UpdateMovement(avatar);
    ManageTrainers(gFieldSysPtr, FALSE);
}

// Called while the field loads, on arriving by a warp and after a battle or
// menu. The game has just set up everyone who already exists.
void LivingTrainers_FieldLoad(FieldSystem *fsys)
{
    Field_InitFollower(fsys);
    ManageTrainers(fsys, TRUE);
}

// Everyone is set up when they are created. Keep this entry, because base/arm9.bin holds a
// pointer to it from earlier builds.
void Route29Runner_Init(LocalMapObject *obj UNUSED)
{
}

void Route29Runner_Update(LocalMapObject *obj)
{
    if (!IsTrainer(obj))
        return;
    if (IsDuelist(obj->scriptId) || IsInWildBattle(obj->scriptId)) {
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
    if (IsHeadbutter(obj->scriptId)) {
        Headbutt(obj);
        return;
    }
    if (IsSearcher(obj->scriptId)) {
        if (!state[PHASE_LEFT]) {
            if (StartBattle(obj))
                return;
            // Not near the player, or no room. Try again in a few steps.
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
