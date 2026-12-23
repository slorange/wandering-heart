#ifndef OVERWORLD_GRAPHICS_H
#define OVERWORLD_GRAPHICS_H

#include "types.h"
#include "constants/pokemon.h"
#include "pokemon.h"

// How the game draws a follower.
#define OVERWORLD_SIZE_SMALL           0x4E27
#define OVERWORLD_SIZE_SMALL_NO_SHADOW 0x4E26
#define OVERWORLD_SIZE_LARGE           0x5208

// adjust this depending on the amount of new npc's that you have added
#define MON_OVERWORLD_GFX_START (297)
// The length of gFollowerSizes: the last species with a follower, plus one.
#define MON_OVERWORLD_COUNT 1561

// Values in gFollowerSizes. The rest of the species have no follower.
enum { FOLLOWER_NONE, FOLLOWER_SMALL, FOLLOWER_SMALL_NO_SHADOW, FOLLOWER_LARGE };

// Code outside the resident overlay must define this as LONG_CALL first.
#ifndef FIND_OVERWORLD_GRAPHICS_CALL
#define FIND_OVERWORLD_GRAPHICS_CALL
#endif

// The entry for a map object's graphics tag, or NULL. For followers and fishing
// trainers it only lasts until the next call.
struct OVERWORLD_TAG *FIND_OVERWORLD_GRAPHICS_CALL FindOverworldGraphics(u32 tag, struct OVERWORLD_TAG *table, const u8 *followerSizes);

#endif
