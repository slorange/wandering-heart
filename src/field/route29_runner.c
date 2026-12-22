#include "pokemon.h"
#include "constants/maps.h"
#include "constants/pokemon.h"
#include "constants/species.h"
#include "constants/wandering_dex.h"
#include "map_events_internal.h"

void LONG_CALL Runner_SetFacing(LocalMapObject *obj, int direction);
u32 LONG_CALL Runner_CheckStep(LocalMapObject *obj, int direction);
u32 LONG_CALL Runner_CheckTile(LocalMapObject *obj, int x, int height, int z, int direction);
void LONG_CALL Runner_StartMovement(LocalMapObject *obj, int command);
BOOL LONG_CALL Runner_TickMovement(LocalMapObject *obj);

// Distance along the two-way walking route. Westbound runners can take
// the one-way shortcut below and rejoin at distance 125.
static const struct { u16 x, z, distance; } sPath[] = {
    {665,398,0}, {652,398,13}, {652,409,24}, {644,409,32}, {644,411,34},
    {633,411,45}, {633,402,54}, {638,402,59}, {638,398,63}, {626,398,75},
    {618,398,83}, {618,394,87}, {612,394,93}, {612,391,96}, {604,391,104},
    {604,400,113}, {594,400,123}, {594,402,125}, {584,402,135}, {584,400,137},
    {582,400,139},
};

#define WEST_END (sPath[NELEMS(sPath) - 1].distance)
enum { NORTH, SOUTH, WEST, EAST };
enum { LEDGE_X = 597, TAKEOFF_Z = 400, LANDING_Z = 402, REJOIN = 125 };
enum { RUN_NORTH = 0x10, JUMP_DOWN_TWO = 0x39 };
static const s8 sDX[] = {0, 0, -1, 1};
static const s8 sDZ[] = {-1, 1, 0, 0};
static const u8 sRight[] = {EAST, WEST, NORTH, SOUTH};

// Only use the native 16 bytes of saved movement data. The detour is a stack
// of steps leading to AIM. Always recheck the next tile before committing.
enum { WIDTH = 7, CENTER = 24, MAX_STEPS = 8, FIRST_ID = 13, RUNNERS = 6 };
enum { AIM, WESTBOUND, WAIT_FRAMES, BLOCKED, COUNT, STEPS, TRAINER_DONE = STEPS + MAX_STEPS };

// Overworld sprites a runner can roll. Keep to the standard 6,760-byte person
// format in a/0/8/1. Must hold more entries than there are runners.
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

static BOOL IsRunner(const LocalMapObject *obj)
{
    return obj->unkC == MAP_R29 && obj->id >= FIRST_ID
        && obj->id < FIRST_ID + RUNNERS && obj->scriptId == 10;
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
    for (int id = FIRST_ID; id < FIRST_ID + RUNNERS; id++) {
        // Runners that have not been created yet are simply not found.
        LocalMapObject *other = GetMapObjectByID((void *)obj->unkB4, id);
        if (other && other != obj && IsRunner(other) && other->gfxId == gfxId)
            return TRUE;
    }
    return FALSE;
}

void Route29Runner_Init(LocalMapObject *obj)
{
    // Choose once on creation. The game preserves gfxId on a saved map object.
    // Base forms already have entries in the field's expanded graphics table.
    if (obj->unkC == MAP_R29 && obj->id >= FIRST_ID + RUNNERS
        && obj->id < FIRST_ID + 2 * RUNNERS && obj->scriptId == 0) {
        unsigned slot = (gf_rand() * (SPECIES_ARCEUS + NELEMS(sWanderingDexExtras))) >> 16;
        unsigned species = slot < SPECIES_ARCEUS ? slot + 1 : sWanderingDexExtras[slot - SPECIES_ARCEUS];
        obj->gfxId = MON_OVERWORLD_TAG_START + species;
        return;
    }
    if (!IsRunner(obj))
        return;

    u8 *state = obj->unkD8;
    u16 roll = gf_rand();
    unsigned sprite = (gf_rand() * NELEMS(sTrainerSprites)) >> 16;
    while (SpriteTaken(obj, sTrainerSprites[sprite]))
        sprite = (sprite + 1) % NELEMS(sTrainerSprites);
    obj->gfxId = sTrainerSprites[sprite];
    for (unsigned i = 0; i < NELEMS(sPath); i++) {
        if (sPath[i].x == obj->xCurr && sPath[i].z == obj->yCurr) {
            state[AIM] = sPath[i].distance;
            break;
        }
    }
    state[WESTBOUND] = (obj->id - FIRST_ID) % 2 == 0;
    state[WAIT_FRAMES] = 20 + (roll & 15);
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
    LocalMapObject *mon = GetMapObjectByID((void *)obj->unkB4, obj->id + RUNNERS);
    return mon && mon->unkC == MAP_R29 && mon->movement == 1 && mon->scriptId == 0 ? mon : NULL;
}

static void RunStep(LocalMapObject *obj, int dir, BOOL jump)
{
    Runner_SetFacing(obj, dir);
    Runner_StartMovement(obj, jump ? JUMP_DOWN_TWO : RUN_NORTH + dir);
    obj->flags |= MAPOBJECTFLAG_SINGLE_MOVEMENT;
}

void Route29Runner_Update(LocalMapObject *obj)
{
    if (!IsRunner(obj))
        return;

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

    if (state[AIM] > WEST_END || state[COUNT] > MAX_STEPS)
        return;
    int dir;
    if (state[COUNT]) {
        dir = state[STEPS + state[COUNT] - 1];
    } else {
        int x, z;
        PathTile(state[AIM], &x, &z);
        if (obj->xCurr == x && obj->yCurr == z) {
            if (state[AIM] == 0 || state[AIM] == WEST_END)
                state[WESTBOUND] = state[AIM] == 0;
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
    // The only tile the companion may enter is the one being vacated by
    // its own trainer. Other runners still see both members as obstacles.
    if (mon && mon->xCurr == LEDGE_X && mon->yCurr == TAKEOFF_Z
        && obj->xCurr == LEDGE_X && obj->yCurr == LANDING_Z) {
        RunStep(mon, SOUTH, TRUE);
    } else if (mon) {
        for (int follow = NORTH; follow <= EAST; follow++) {
            if (mon->xCurr + sDX[follow] == obj->xCurr && mon->yCurr + sDZ[follow] == obj->yCurr) {
                RunStep(mon, follow, FALSE);
                break;
            }
        }
    }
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
