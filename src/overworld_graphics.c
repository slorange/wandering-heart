#include "overworld_graphics.h"
#include "living_trainers.h"

// Resident, because Continue looks up the follower before overlay 131 is loaded.
// The tables are still empty then, so stay inside them whatever they hold.
struct OVERWORLD_TAG *FindOverworldGraphics(u32 tag, struct OVERWORLD_TAG *table, const u8 *followerSizes)
{
    static const u16 sParams[] = {0, OVERWORLD_SIZE_SMALL, OVERWORLD_SIZE_SMALL_NO_SHADOW, OVERWORLD_SIZE_LARGE};
    static struct OVERWORLD_TAG sEntry __attribute__((section(".data"))) = {0};
    enum { TABLE_LIMIT = 512 };

    u32 species = tag - MON_OVERWORLD_TAG_START, person = tag - LIVING_TRAINER_FISHING_TAGS;
    if (species < MON_OVERWORLD_COUNT) {
        u32 size = followerSizes[species];
        if (size == FOLLOWER_NONE || size > FOLLOWER_LARGE)
            return NULL;
        sEntry = (struct OVERWORLD_TAG){tag, MON_OVERWORLD_GFX_START + species, sParams[size]};
        return &sEntry;
    }
    if (person < LIVING_TRAINER_PEOPLE) {
        sEntry = (struct OVERWORLD_TAG){tag, LIVING_TRAINER_FISHING_GRAPHICS + person, 0};
        return &sEntry;
    }
    for (int i = 0; i < TABLE_LIMIT && table[i].tag != 0xFFFF; i++) {
        if (table[i].tag == tag)
            return &table[i];
    }
    return NULL;
}

// These replace two native functions in overlay 1. The words after them point to
// the tables. See repoints.
struct OVERWORLD_TAG *Overworld_FindGraphics(u32 tag)
{
    return FindOverworldGraphics(tag, *(struct OVERWORLD_TAG **)0x021F92FC, *(const u8 **)0x021FA280);
}

const void *Overworld_FindDrawType(u32 tag)
{
    enum { DRAW_TYPES = 0x02207318, DRAW_TYPE_SIZE = 8 };
    const struct OVERWORLD_TAG *entry = Overworld_FindGraphics(tag);
    return entry ? (const void *)(DRAW_TYPES + (entry->callback_params >> 10) * DRAW_TYPE_SIZE) : NULL;
}
