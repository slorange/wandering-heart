#include "pokemon.h"
#include "constants/maps.h"
#include "map_events_internal.h"

FieldSystem *LONG_CALL Runner_GetFieldSystem(LocalMapObject *obj);
void LONG_CALL Runner_SyncPosition(LocalMapObject *obj);
void LONG_CALL Runner_SetFacing(LocalMapObject *obj, int direction);
u32 LONG_CALL Runner_CheckStep(LocalMapObject *obj, int direction);
void LONG_CALL Runner_StartMovement(LocalMapObject *obj, int command);
BOOL LONG_CALL Runner_TickMovement(LocalMapObject *obj);

// A two-way route avoids the one-way ledges. Coordinates are in the outdoor
// matrix, from New Bark to Cherrygrove. Reverse at each end for another lap.
static const struct { u16 x, z; } sPath[] = {
    {665, 398}, {652, 398}, {652, 409}, {644, 409}, {644, 411},
    {633, 411}, {633, 402}, {638, 402}, {638, 398}, {626, 398},
    {618, 398}, {618, 394}, {612, 394}, {612, 391}, {604, 391},
    {604, 400}, {594, 400}, {594, 402}, {584, 402}, {584, 400}, {582, 400},
};

enum { EAST_END = 0, NORTH_GATE = 9, WEST_END = NELEMS(sPath) - 1 };
enum { TARGET, WESTBOUND, WAIT_FRAMES };

static BOOL IsRunner(const LocalMapObject *obj)
{
    return obj->unkC == MAP_R29 && obj->id == 13 && obj->scriptId == 10;
}

void Route29Runner_Init(LocalMapObject *obj)
{
    if (!IsRunner(obj))
        return;

    FieldSystem *field = Runner_GetFieldSystem(obj);
    int x = field->location->x;
    if (field->playerAvatar && field->playerAvatar->mapObject)
        x = GetPlayerXCoord(field->playerAvatar);

    int start = x < 608 ? WEST_END : x > 640 ? EAST_END : NORTH_GATE;
    u16 roll = gf_rand();
    obj->gfxId = (roll & 1) ? 318 : 319; // GSBOY3 / GSGIRL1
    obj->xInit = obj->xCurr = sPath[start].x;
    obj->yInit = obj->yCurr = sPath[start].z;
    Runner_SyncPosition(obj);

    // Native per-object movement data survives menu and battle round trips.
    obj->unkD8[TARGET] = start;
    obj->unkD8[WESTBOUND] = start == EAST_END || (start == NORTH_GATE && (roll & 2));
    obj->unkD8[WAIT_FRAMES] = 45;
    Runner_SetFacing(obj, obj->unkD8[WESTBOUND] ? 2 : 3);
}

void Route29Runner_Update(LocalMapObject *obj)
{
    if (!IsRunner(obj))
        return;

    u8 *state = obj->unkD8;
    if (obj->flags & MAPOBJECTFLAG_SINGLE_MOVEMENT) {
        if (!Runner_TickMovement(obj))
            return;
        obj->flags &= ~MAPOBJECTFLAG_SINGLE_MOVEMENT;
        state[WAIT_FRAMES] = 2;
    }
    if (state[WAIT_FRAMES]) {
        state[WAIT_FRAMES]--;
        return;
    }

    int target = state[TARGET];
    if (target > WEST_END)
        return;
    if (obj->xCurr == sPath[target].x && obj->yCurr == sPath[target].z) {
        if (target == EAST_END || target == WEST_END)
            state[WESTBOUND] = target == EAST_END;
        target += state[WESTBOUND] ? 1 : -1;
        state[TARGET] = target;
    }

    int dir = obj->xCurr == sPath[target].x
        ? (obj->yCurr > sPath[target].z ? 0 : 1)
        : (obj->xCurr > sPath[target].x ? 2 : 3);
    Runner_SetFacing(obj, dir);
    if (Runner_CheckStep(obj, dir)) {
        state[WAIT_FRAMES] = 8;
        return;
    }
    // Same single-step protocol as the stock wandering NPCs (020613F8).
    Runner_StartMovement(obj, 16 + dir);
    obj->flags |= MAPOBJECTFLAG_SINGLE_MOVEMENT;
}
