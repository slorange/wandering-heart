#include "types.h"

// Every rustle in tall grass takes a sprite from a pool shared with the other
// field effects. The game never checks for a full pool: the rustle would then
// write its position to address 0, over the interrupt handler, and freeze.

enum { SPRITES = 64, SPARE = 8 };

typedef struct {
    u8 unk0[8];
    int max;
    u8 unkC[0xD4 - 0xC];
    int used;
} SpritePool;

typedef struct {
    int max;
    int used;
} TaskPool;

typedef struct {
    u8 unk0[0x1C];
    TaskPool *tasks;
    struct { u8 unk0[0xC]; SpritePool *sprites; } *graphics;
} FieldEffects;

void LONG_CALL FieldEffects_Init(FieldEffects *effects, int heapId, int sprites, int a3, int a4, int a5, int a6, int a7, int a8);
void **LONG_CALL FieldEffect_GetParams(void *effect);
BOOL LONG_CALL GrassRustle_NativeInit(void *effect, void *work);
BOOL LONG_CALL TallGrassRustle_NativeInit(void *effect, void *work);

// Double the native pool of 32. Living trainers and their Pokemon can use up
// to three rustles each.
void FieldEffects_InitLarge(FieldEffects *effects, int heapId, int sprites UNUSED, int a3, int a4, int a5, int a6, int a7, int a8)
{
    FieldEffects_Init(effects, heapId, SPRITES, a3, a4, a5, a6, a7, a8);
}

// Whether the pools have room for a rustle or a living trainer's mark. Keep some
// free, so that other effects always have room.
BOOL FieldEffects_HasRoom(const FieldEffects *effects)
{
    const SpritePool *sprites = effects->graphics->sprites;
    return sprites->used + SPARE <= sprites->max && effects->tasks->used + SPARE <= effects->tasks->max;
}

static BOOL HasRoomFor(void *effect)
{
    return FieldEffects_HasRoom(FieldEffect_GetParams(effect)[4]);
}

// Returning FALSE cancels the effect.
BOOL GrassRustle_Init(void *effect, void *work)
{
    return HasRoomFor(effect) && GrassRustle_NativeInit(effect, work);
}

// The same for the grass that hides people up to the waist, as on Route 36.
BOOL TallGrassRustle_Init(void *effect, void *work)
{
    return HasRoomFor(effect) && TallGrassRustle_NativeInit(effect, work);
}
