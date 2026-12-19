#include "pickup_rewards.h"

#include "bag.h"
#include "constants/file.h"
#include "constants/item.h"
#include "map_events_internal.h"

#define FLAG_HIDE_ROCK_TUNNEL_STONE_PLATE 1352
#define FLAG_HIDE_TOHJO_FALLS_EARTH_PLATE 1355
#define FLAG_HIDE_UNION_CAVE_INSECT_PLATE 1359
#define FLAG_HIDE_ITEMBALL_D39R0101_ICICLE_PLATE 1111
#define FLAG_GOT_OLIVINE_LIGHTHOUSE_IRON_PLATE 1358

static const u8 sFieldWeights[PICKUP_POOL_COUNT] = {
    [PICKUP_POOL_TREASURES] = 20,
    [PICKUP_POOL_EVOLUTION_ITEMS] = 15,
    [PICKUP_POOL_HELD_ITEMS] = 10,
    [PICKUP_POOL_TMS] = 10,
    [PICKUP_POOL_BALLS] = 10,
    [PICKUP_POOL_APRICORNS] = 15,
    [PICKUP_POOL_UPGRADES] = 20,
};

static void PickReward(u32 seed, u16 flag, const PickupPool *pools, u16 *item, u16 *quantity)
{
    u32 key = seed ^ ((u32)flag * 0x9E3779B9u);
    u32 total = 0;
    for (u32 i = 0; i < PICKUP_POOL_COUNT; i++)
        total += sFieldWeights[i];

    u32 roll = PickupRoll(key) % total;
    u32 index = 0;
    while (roll >= sFieldWeights[index]) {
        roll -= sFieldWeights[index];
        index++;
    }

    const PickupPool *pool = &pools[index];
    const PickupEntry *entry = PickEntry(pool->entries, pool->count, PickupRoll(key + 1));
    *item = entry->firstItem + PickupRoll(key + 2) % (entry->lastItem - entry->firstItem + 1);
    *quantity = entry->minQuantity + PickupRoll(key + 3) % (entry->maxQuantity - entry->minQuantity + 1);
}

void FieldPickup_FieldRun(SCRIPTCONTEXT *ctx, u16 action, const PickupPool *pools)
{
    FieldSystem *field = ctx->fsys;
    void *save = field->savedata;
    u16 *item = GetVarPointer(field, 0x8004);
    u16 *quantity = GetVarPointer(field, 0x8005);
    u16 *result = GetVarPointer(field, 0x800C);

    if (action != FIELD_PICKUP_GRANT) {
        u16 flag = 0;
        if (action == FIELD_PICKUP_CHECK_HIDDEN) {
            flag = *GetVarPointer(field, 0x8006);
        } else {
            LocalMapObject **target = FieldSysGetAttrAddr(field, SCRIPTENV_LAST_TALKED);
            if (target != NULL && *target != NULL)
                flag = (*target)->evFlagId;
        }
        if (action == FIELD_PICKUP_CHECK_GROUND && flag == FLAG_HIDE_ROCK_TUNNEL_STONE_PLATE) {
            *item = ITEM_STONE_PLATE;
            *quantity = 1;
        } else if (action == FIELD_PICKUP_CHECK_GROUND && flag == FLAG_HIDE_TOHJO_FALLS_EARTH_PLATE) {
            *item = ITEM_EARTH_PLATE;
            *quantity = 1;
        } else if (action == FIELD_PICKUP_CHECK_GROUND && flag == FLAG_HIDE_UNION_CAVE_INSECT_PLATE) {
            *item = ITEM_INSECT_PLATE;
            *quantity = 1;
        } else if (action == FIELD_PICKUP_CHECK_GROUND && flag == FLAG_HIDE_ITEMBALL_D39R0101_ICICLE_PLATE) {
            *item = ITEM_ICICLE_PLATE;
            *quantity = 1;
        } else if (action == FIELD_PICKUP_CHECK_GROUND && flag == FLAG_GOT_OLIVINE_LIGHTHOUSE_IRON_PLATE) {
            *item = ITEM_IRON_PLATE;
            *quantity = 1;
        } else if (flag != 0) {
            PickReward(Sav2_PlayerData_GetProfileAddr(save)->id, flag, pools, item, quantity);
        }
    }

    BAG_DATA *bag = Sav2_Bag_get(save);
    if (action == FIELD_PICKUP_GRANT)
        *result = Bag_AddItem(bag, *item, *quantity, HEAPID_WORLD);
    else
        *result = Bag_HasSpaceForItem(bag, *item, *quantity, HEAPID_WORLD);
}
