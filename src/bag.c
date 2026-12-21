#include "../include/bag.h"

#include "../include/config.h"
#include "../include/constants/file.h"
#include "../include/constants/item.h"
#include "../include/debug.h"
#include "../include/item.h"
#include "../include/map_events_internal.h"
#include "../include/message.h"
#include "../include/save.h"
#include "../include/script.h"

// The native menu skips both Give and Trash for protected items. Populate
// just the Give action for Plates before taking that same protected branch.
BOOL Bag_PrepareGiveAction(const ITEMDATA *data, u8 *actions, u16 item)
{
    enum { GIVE_SLOT = 2, ACTION_GIVE = 8 };
    if (IS_ITEM_ARCEUS_PLATE(item)) {
        actions[GIVE_SLOT] = ACTION_GIVE;
        return TRUE;
    }
    return data->prevent_toss;
}

// Selecting Give from a Pokémon uses a separate check in the Bag overlay.
BOOL Bag_GiveItemBlocked(u16 item, u32 param, u32 heapId)
{
    return !IS_ITEM_ARCEUS_PLATE(item) && GetItemData(item, param, heapId);
}

BOOL Bag_AddPokewalkerReward(BAG_DATA *bag, u16 item, u16 quantity, int heapId)
{
    // Quiet Cave items arrive from the peripheral. Reserve TM10 for Unown.
    return Bag_AddItem(bag, item == ITEM_TM010 ? ITEM_HEART_SCALE : item, quantity, heapId);
}

#ifdef DEBUG_BATTLE_SCENARIOS
#include "../include/test_battle.h"
#endif // DEBUG_BATTLE_SCENARIOS

// file is directly from pokeheartgold but without the bag_cursor stuff + sPocketCounts right here

// scr_seq FLAG_GOT_SECRETPOTION (armips/include/flags.s)
#define FLAG_GOT_SECRETPOTION 185

// straight from src/item.c in pokeheartgold
const u16 sPocketCounts[8] = {
    NUM_BAG_ITEMS,
    NUM_BAG_MEDICINE,
    NUM_BAG_BALLS,
    NUM_BAG_TMS_HMS,
    NUM_BAG_BERRIES,
    NUM_BAG_MAIL,
    NUM_BAG_BATTLE_ITEMS,
    NUM_BAG_KEY_ITEMS,
};

const u8 sPocketCountBytes[8] = {
    NUM_BAG_ITEMS,
    NUM_BAG_MEDICINE,
    NUM_BAG_BALLS,
    NUM_BAG_TMS_HMS,
    NUM_BAG_BERRIES,
    NUM_BAG_MAIL,
    NUM_BAG_BATTLE_ITEMS,
    NUM_BAG_KEY_ITEMS,
};

// Match pocket IDs to their storage; capacities remain in sPocketCounts.
static const u16 sPocketOffsets[8] = {
    [POCKET_ITEMS] = __builtin_offsetof(BAG_DATA, items),
    [POCKET_MEDICINE] = __builtin_offsetof(BAG_DATA, medicine),
    [POCKET_BALLS] = __builtin_offsetof(BAG_DATA, balls),
    [POCKET_TMHMS] = __builtin_offsetof(BAG_DATA, TMsHMs),
    [POCKET_BERRIES] = __builtin_offsetof(BAG_DATA, berries),
    [POCKET_MAIL] = __builtin_offsetof(BAG_DATA, mail),
    [POCKET_BATTLE_ITEMS] = __builtin_offsetof(BAG_DATA, battleItems),
    [POCKET_KEY_ITEMS] = __builtin_offsetof(BAG_DATA, keyItems),
};

void SortPocket(ITEM_SLOT *slots, u32 count);
void SortTMHMPocket(ITEM_SLOT *slots, u32 count);
void PocketCompaction(ITEM_SLOT *slots, u32 count);
static u16 GetMachineMoveNumber(u16 itemId);
void LONG_CALL Bag_PrintMachineMoveLabel(BagContext *context, void *window, ITEM_SLOT *slot, u32 baseY);
void LONG_CALL PrintUIntOnWindowWithGlyph(void *msgPrinter, u8 glyphId, u32 num, u32 ndigits, u32 mode, void *window, u32 x, u32 y);
void LONG_CALL ov15_021FE8C4(BagContext *context, u32 packedArgs);
void LONG_CALL PrintUIntOnWindow(void *messagePrinter, u32 num, u32 ndigits, u32 mode, void *window, u32 x, u32 y);
void LONG_CALL Bag_RenderItemSlotIcon(BagContext *context, void *target, u16 y); // overriding param 3 for our sprite index
void LONG_CALL PrintItemSlotQuantity(void *unk2F4, void *unk2F0, void *window, u16 quantity);

u32 Sav2_Bag_sizeof(void)
{
    return sizeof(BAG_DATA);
}

BAG_DATA *Sav2_Bag_new(int heap_id)
{
    BAG_DATA *bag = (BAG_DATA *)sys_AllocMemory(heap_id, sizeof(BAG_DATA));
    Sav2_Bag_init(bag);
    return bag;
}

void Sav2_Bag_init(BAG_DATA *bag)
{
    // MI_CpuClear16(bag, sizeof(BAG_DATA));
    memset(bag, 0, sizeof(BAG_DATA));
}

void Sav2_Bag_copy(BAG_DATA *src, BAG_DATA *dst)
{
    // MI_CpuCopy8(src, dst, sizeof(BAG_DATA));
    memcpy(dst, src, sizeof(BAG_DATA));
}

u16 Bag_GetRegisteredItemSlot1(BAG_DATA *bag)
{
    return bag->registeredItems[0];
}

u16 Bag_GetRegisteredItemSlot2(BAG_DATA *bag)
{
    return bag->registeredItems[1];
}

RegisterItemResult Bag_TryRegisterItem(BAG_DATA *bag, u16 itemId)
{
    RegisterItemResult result = REG_ITEM_FAIL;

    if (bag->registeredItems[0] == ITEM_NONE) {
        bag->registeredItems[0] = itemId;
        result = REG_ITEM_SLOT1;
    } else if (bag->registeredItems[1] == ITEM_NONE) {
        bag->registeredItems[1] = itemId;
        result = REG_ITEM_SLOT2;
    }
    return result;
}

void Bag_UnregisterItem(BAG_DATA *bag, u16 itemId)
{
    if (bag->registeredItems[1] == itemId) {
        bag->registeredItems[1] = ITEM_NONE;
    } else if (bag->registeredItems[0] == itemId) {
        if (bag->registeredItems[1] != ITEM_NONE) {
            bag->registeredItems[0] = bag->registeredItems[1];
            bag->registeredItems[1] = ITEM_NONE;
        } else {
            bag->registeredItems[0] = ITEM_NONE;
        }
    }
}

u32 Bag_GetItemPocket(BAG_DATA *bag, u16 itemId, ITEM_SLOT **ppSlots, u32 *pCount, int heap_id)
{
    u32 pocket = GetItemData(itemId, ITEM_PARAM_FIELD_POCKET, heap_id);
    if (pocket < NELEMS(sPocketOffsets)) {
        *ppSlots = (ITEM_SLOT *)((u8 *)bag + sPocketOffsets[pocket]);
        *pCount = sPocketCounts[pocket];
    }
    return pocket;
}

ITEM_SLOT *Pocket_GetItemSlotForAdd(ITEM_SLOT *slots, u32 count, u16 itemId, u16 quantity, u16 maxQuantity)
{
    u32 i;
    int found = -1;

    for (i = 0; i < count; i++) {
        if (slots[i].id == itemId) {
            // Only one stack allowed per item.
            // If the resulting stack would be too large,
            // pretend there's no room for it.
            if (quantity + slots[i].quantity > maxQuantity) {
                return NULL;
            }
            return &slots[i];
        }
        if (found == -1 && slots[i].id == ITEM_NONE && slots[i].quantity == 0) {
            found = i;
        }
    }
    if (found == -1) {
        return NULL;
    }
    return &slots[found];
}

ITEM_SLOT *Bag_GetItemSlotForAdd(BAG_DATA *bag, u16 itemId, u16 quantity, int heap_id)
{
    ITEM_SLOT *slots;
    u32 count;
    u32 UNUSED pocket_id;

    pocket_id = Bag_GetItemPocket(bag, itemId, &slots, &count, heap_id);
    if (pocket_id == POCKET_TMHMS) {
        u16 max = BAG_TMHM_QUANTITY_MAX;
#ifdef REUSABLE_TMS
        if (IS_ITEM_TM(itemId)) {
            max = 1;
        }
#endif // REUSABLE_TMS
        return Pocket_GetItemSlotForAdd(slots, count, itemId, quantity, max);
    } else {
        return Pocket_GetItemSlotForAdd(slots, count, itemId, quantity, BAG_SLOT_QUANTITY_MAX);
    }
}

BOOL Bag_HasSpaceForItem(BAG_DATA *bag, u16 itemId, u16 quantity, int heap_id)
{
    return Bag_GetItemSlotForAdd(bag, itemId, quantity, heap_id) != NULL;
}

BOOL Bag_AddItem(BAG_DATA *bag, u16 itemId, u16 quantity, int heap_id)
{
    ITEM_SLOT *slot = Bag_GetItemSlotForAdd(bag, itemId, quantity, heap_id);
    if (slot == NULL) {
        return FALSE;
    }
    slot->id = itemId;
    slot->quantity += quantity;
    {
        u32 count;
        u32 pocket_id;

        pocket_id = Bag_GetItemPocket(bag, itemId, &slot, &count, heap_id);
        if (pocket_id == POCKET_BERRIES) {
            SortPocket(slot, count);
        }
        if (pocket_id == POCKET_TMHMS) {
            SortTMHMPocket(slot, count);
        }
    }
    if (itemId == ITEM_SECRET_MEDICINE) {
        SetScriptFlag(FLAG_GOT_SECRETPOTION);
    }
    return TRUE;
}

ITEM_SLOT *Pocket_GetItemSlotForRemove(ITEM_SLOT *slots, u32 count, u16 itemId, u16 quantity)
{
    u32 i;

    for (i = 0; i < count; i++) {
        if (slots[i].id == itemId) {
            if (slots[i].quantity < quantity) {
                return NULL;
            }
            return &slots[i];
        }
    }
    return NULL;
}

ITEM_SLOT *Bag_GetItemSlotForRemove(BAG_DATA *bag, u16 itemId, u16 quantity, int heap_id)
{
    ITEM_SLOT *slots;
    u32 count;
    u32 UNUSED pocket_id;

    pocket_id = Bag_GetItemPocket(bag, itemId, &slots, &count, heap_id);
    return Pocket_GetItemSlotForRemove(slots, count, itemId, quantity);
}

BOOL Bag_TakeItem(BAG_DATA *bag, u16 itemId, u16 quantity, int heap_id)
{
    ITEM_SLOT *slots;
    u32 count;
    Bag_GetItemPocket(bag, itemId, &slots, &count, heap_id);
    return Pocket_TakeItem(slots, count, itemId, quantity);
}

BOOL Pocket_TakeItem(ITEM_SLOT *slots, u32 count, u16 itemId, u16 quantity)
{
    ITEM_SLOT *slot = Pocket_GetItemSlotForRemove(slots, count, itemId, quantity);
    if (slot == NULL) {
        return FALSE;
    }
    slot->quantity -= quantity;
    if (slot->quantity == 0) {
        slot->id = ITEM_NONE;
    }
    PocketCompaction(slots, count);
    return TRUE;
}

BOOL Bag_HasItem(BAG_DATA *bag, u16 itemId, u16 quantity, int heap_id)
{
    return Bag_GetItemSlotForRemove(bag, itemId, quantity, heap_id) != NULL;
}

BOOL Bag_PocketNotEmpty(BAG_DATA *bag, int pocket)
{
    ITEM_SLOT *slots;
    u32 count;
    u32 i;

    switch (pocket) {
    case POCKET_KEY_ITEMS:
        slots = bag->keyItems;
        count = NUM_BAG_KEY_ITEMS;
        break;
    case POCKET_ITEMS:
        slots = bag->items;
        count = NUM_BAG_ITEMS;
        break;
    case POCKET_BERRIES:
        slots = bag->berries;
        count = NUM_BAG_BERRIES;
        break;
    case POCKET_MEDICINE:
        slots = bag->medicine;
        count = NUM_BAG_MEDICINE;
        break;
    case POCKET_BALLS:
        slots = bag->balls;
        count = NUM_BAG_BALLS;
        break;
    case POCKET_BATTLE_ITEMS:
        slots = bag->battleItems;
        count = NUM_BAG_BATTLE_ITEMS;
        break;
    case POCKET_MAIL:
        slots = bag->mail;
        count = NUM_BAG_MAIL;
        break;
    case POCKET_TMHMS:
        slots = bag->TMsHMs;
        count = NUM_BAG_TMS_HMS;
        break;
    default:
        return FALSE;
    }

    for (i = 0; i < count; i++) {
        if (slots[i].id != ITEM_NONE) {
            return TRUE;
        }
    }
    return FALSE;
}

u16 Bag_GetQuantity(BAG_DATA *bag, u16 itemId, int heap_id)
{
    ITEM_SLOT *slot = Bag_GetItemSlotForRemove(bag, itemId, 1, heap_id);
    if (slot == NULL) {
        return 0;
    }
    return slot->quantity;
}

u16 Pocket_GetQuantity(ITEM_SLOT *slots, u32 count, u16 itemId)
{
    ITEM_SLOT *slot = Pocket_GetItemSlotForRemove(slots, count, itemId, 1);
    if (slot == NULL) {
        return 0;
    }
    return slot->quantity;
}

void SwapItemSlots(ITEM_SLOT *a, ITEM_SLOT *b)
{
    ITEM_SLOT c = *a;
    *a = *b;
    *b = c;
}

void PocketCompaction(ITEM_SLOT *slots, u32 count)
{
    u32 i, j;
    for (i = 0; i < count - 1; i++) {
        for (j = i + 1; j < count; j++) {
            if (slots[i].quantity == 0) {
                SwapItemSlots(&slots[i], &slots[j]);
            }
        }
    }
}

u8 GetTMHMPocketSortPrecedence(u16 itemId)
{
    if (IS_ITEM_HM(itemId)) {
        return SORT_ORDER_HM;
    }
    if (IS_ITEM_TR(itemId)) {
        return SORT_ORDER_TR;
    }
    return SORT_ORDER_TM;
}

// Compact while sorting. Reopening an already sorted Bag takes one linear pass.
static void SortBagSlots(ITEM_SLOT *slots, u32 count, BOOL machines)
{
    u32 used = 0;
    for (u32 i = 0; i < count; i++) {
        ITEM_SLOT item = slots[i];
        if (!item.id || !item.quantity)
            continue;

        u32 pos = used++;
        u8 group = machines ? GetTMHMPocketSortPrecedence(item.id) : 0;
        while (pos) {
            ITEM_SLOT prev = slots[pos - 1];
            u8 prevGroup = machines ? GetTMHMPocketSortPrecedence(prev.id) : 0;
            if (prevGroup < group || (prevGroup == group && prev.id <= item.id))
                break;
            slots[pos--] = prev;
        }
        slots[pos] = item;
    }
    while (used < count)
        slots[used++] = (ITEM_SLOT){0};
}

void SortPocket(ITEM_SLOT *slots, u32 count)
{
    SortBagSlots(slots, count, FALSE);
}

void SortTMHMPocket(ITEM_SLOT *slots, u32 count)
{
    SortBagSlots(slots, count, TRUE);
}

// Only these items changed pockets. Avoid reading item data from the ROM for
// every occupied slot each time a Bag view opens.
static u8 LegacyItemDestination(u16 id)
{
    if (id == ITEM_BOTTLE_CAP || id == ITEM_GOLD_BOTTLE_CAP)
        return POCKET_MEDICINE;
    if ((id >= ITEM_RED_APRICORN && id <= ITEM_BLACK_APRICORN)
        || id == ITEM_PURPLE_APRICORN || id == ITEM_GREY_APRICORN)
        return POCKET_MAIL;
    if (IS_ITEM_ARCEUS_PLATE(id) || (id >= ITEM_TINY_MUSHROOM && id <= ITEM_HEART_SCALE)
        || id == ITEM_RARE_BONE || id == ITEM_PRETTY_FEATHER)
        return POCKET_BATTLE_ITEMS;
    return POCKET_ITEMS;
}

static BOOL MoveBagStack(ITEM_SLOT *src, ITEM_SLOT *slots, u32 count)
{
    ITEM_SLOT *dst = Pocket_GetItemSlotForAdd(slots, count, src->id, src->quantity, BAG_SLOT_QUANTITY_MAX);
    if (!dst)
        return FALSE; // Retry on a later open without losing a full or overflowing stack.
    dst->id = src->id;
    dst->quantity += src->quantity;
    *src = (ITEM_SLOT){0};
    return TRUE;
}

static void PrepareBagForView(BAG_DATA *bag)
{
    // Keep existing tools even if Key Items is full. Shortcuts store item IDs.
    BOOL hasRope = FALSE, hasRepel = FALSE;
    for (u32 pocket = 0; pocket < NELEMS(sPocketOffsets); pocket++) {
        ITEM_SLOT *slots = Bag_GetPocketSlotN(bag, pocket, 0);
        for (u32 i = 0; i < sPocketCounts[pocket]; i++) {
            u16 id = slots[i].id;
            if (id == ITEM_SUPER_REPEL || id == ITEM_MAX_REPEL) {
                slots[i] = (ITEM_SLOT){0};
            } else if (id == ITEM_ESCAPE_ROPE || id == ITEM_REPEL) {
                BOOL *found = id == ITEM_REPEL ? &hasRepel : &hasRope;
                if (pocket == POCKET_KEY_ITEMS && !*found) {
                    slots[i].quantity = 1;
                    *found = TRUE;
                } else {
                    slots[i] = (ITEM_SLOT){0};
                }
            }
        }
    }
    for (u32 i = 0; i < NELEMS(bag->keyItems) && (!hasRope || !hasRepel); i++) {
        if (bag->keyItems[i].id != ITEM_NONE)
            continue;
        if (!hasRope) {
            bag->keyItems[i] = (ITEM_SLOT){ITEM_ESCAPE_ROPE, 1};
            hasRope = TRUE;
        } else {
            bag->keyItems[i] = (ITEM_SLOT){ITEM_REPEL, 1};
            hasRepel = TRUE;
        }
    }

    ITEM_SLOT *doll = Pocket_GetItemSlotForRemove(bag->battleItems, NELEMS(bag->battleItems), ITEM_POKE_DOLL, 1);
    for (u32 i = 0; i < NELEMS(bag->items); i++) {
        ITEM_SLOT *src = &bag->items[i];
        u8 pocket = LegacyItemDestination(src->id);
        if (pocket == POCKET_ITEMS)
            continue;
        if (!MoveBagStack(src, Bag_GetPocketSlotN(bag, pocket, 0), sPocketCounts[pocket])
            && pocket == POCKET_BATTLE_ITEMS && doll
            && !Pocket_GetItemSlotForRemove(bag->items, NELEMS(bag->items), ITEM_POKE_DOLL, 1)
            && !Pocket_GetItemSlotForRemove(bag->battleItems, NELEMS(bag->battleItems), src->id, 1)) {
            // Both pockets may be full, but these two stacks can trade places.
            SwapItemSlots(src, doll);
            doll = NULL;
        }
    }
    if (doll)
        MoveBagStack(doll, bag->items, NELEMS(bag->items));

    // Older Society bundles included White Apricorns. Convert after pocket
    // migration so old Items stacks participate too. Retry overflow next open.
    ITEM_SLOT *white = Pocket_GetItemSlotForRemove(bag->mail, NELEMS(bag->mail), ITEM_WHITE_APRICORN, 1);
    if (white) {
        ITEM_SLOT *grey = Pocket_GetItemSlotForRemove(bag->mail, NELEMS(bag->mail), ITEM_GREY_APRICORN, 1);
        if (!grey) {
            white->id = ITEM_GREY_APRICORN;
        } else if (grey->quantity < BAG_SLOT_QUANTITY_MAX) {
            u16 room = BAG_SLOT_QUANTITY_MAX - grey->quantity;
            u16 moved = white->quantity < room ? white->quantity : room;
            grey->quantity += moved;
            white->quantity -= moved;
            if (!white->quantity)
                white->id = ITEM_NONE;
        }
    }

    for (u32 pocket = 0; pocket < NELEMS(sPocketOffsets); pocket++)
        SortBagSlots(Bag_GetPocketSlotN(bag, pocket, 0), sPocketCounts[pocket], pocket == POCKET_TMHMS);
}

// returns a BAG_VIEW but we don't have to care about that
void *CreateBagView(BAG_DATA *bag, const u8 *pockets, int heap_id)
{
    PrepareBagForView(bag);
    void *ret = BagView_New(heap_id);
    for (int i = 0; pockets[i] != 0xFF; i++) {
        u8 pocket = pockets[i];
        if (pocket < NELEMS(sPocketOffsets)) {
            BagView_SetItem(ret, (ITEM_SLOT *)((u8 *)bag + sPocketOffsets[pocket]), pocket, i);
        }
    }
    return ret;
}

ITEM_SLOT *Bag_GetPocketSlotN(BAG_DATA *bag, u8 pocket, int n)
{
    if (pocket >= NELEMS(sPocketOffsets) || n >= sPocketCounts[pocket]) {
        return NULL;
    }
    ITEM_SLOT *slots = (ITEM_SLOT *)((u8 *)bag + sPocketOffsets[pocket]);
    return &slots[n];
}

/**
 * @brief Gets the machine move number for a given item id
 */
static u16 GetMachineMoveNumber(u16 itemId)
{
    // HMs
    if (itemId == ITEM_HM07_ORAS) {
        return 7;
    }
    if (itemId >= ITEM_HM01 && itemId <= ITEM_HM08) {
        return itemId - ITEM_HM01 + 1;
    }

    // TMs
    if (itemId >= ITEM_TM001 && itemId <= ITEM_TM092) {
        return itemId - ITEM_TM001 + 1;
    }
    if (itemId == ITEM_TM00) {
        return 0;
    }
    if (itemId >= ITEM_TM093 && itemId <= ITEM_TM095) {
        return itemId - ITEM_TM093 + 93;
    }
    if (itemId >= ITEM_TM096 && itemId <= ITEM_TM100) {
        return itemId - ITEM_TM096 + 96;
    }
    if (itemId >= ITEM_TM100_SV && itemId <= ITEM_TM229) {
        return itemId - ITEM_TM100_SV + 100;
    }

    // TRs
    if (itemId >= ITEM_TR00 && itemId <= ITEM_TR99) {
        return itemId - ITEM_TR00;
    }

    return 0;
}

/**
 * @brief handles drawing machine move item slots in the bag and decides if we should draw the quantity numbers or not on TMs
 */
void LONG_CALL Bag_RenderMachineMoveSlot(BagContext *context, void *window, void *msg, void *lst, int index)
{
    void *items = *(void **)lst;
    ITEM_SLOT *slot = (ITEM_SLOT *)items + index;
    AddTextPrinterParameterizedWithColor(window, 0, msg, 0, 0, 0xFF, 0x00010200, NULL);
    Bag_PrintMachineMoveLabel(context, window, slot, 0x10);
#ifdef REUSABLE_TMS
    BOOL showQuant = IS_ITEM_TR(slot->id);
#else
    BOOL showQuant = IS_ITEM_TM(slot->id) || IS_ITEM_TR(slot->id);
#endif // REUSABLE_TMS
    if (showQuant) {
        PrintItemSlotQuantity(context->unk2F4, context->unk2F0, window, slot->quantity);
    }
}

/**
 * @brief render the label and number for a TM/HM/TR item in the bag
 */
void LONG_CALL Bag_PrintMachineMoveLabel(BagContext *context, void *window, ITEM_SLOT *slot, u32 baseY)
{
    u16 itemId = slot->id;
    u16 machineMoveNumber = GetMachineMoveNumber(itemId);
    void *msgPrinter = context->msgPrinter;

#ifdef UPDATE_MACHINE_MOVE_LABELS
    int numDigits = 2;
    int icon = BAG_HM_ICON;

    if (IS_ITEM_TM(itemId)) {
        icon = BAG_TM_ICON;
        numDigits = 3;
    } else if (IS_ITEM_TR(itemId)) {
        icon = BAG_TR_ICON;
    }

    PrintUIntOnWindow(msgPrinter, machineMoveNumber, numDigits, 2, window, 24, baseY + 5);
    Bag_RenderItemSlotIcon(context, window, icon);
#else
    if (IS_ITEM_HM(itemId)) {
        PrintUIntOnWindow(msgPrinter, machineMoveNumber, 2, 1, window, 0x10, baseY + 5);
        Bag_RenderItemSlotIcon(context, window, BAG_HM_ICON);
    } else {
        PrintUIntOnWindowWithGlyph(msgPrinter, 2, machineMoveNumber, 2, 2, window, 0x0, baseY + 5); // No. XX
        ov15_021FE8C4(context, ((u32)slot->quantity << 16) | (baseY & 0xFFFF)); // honestly idk what this is even doing
    }
#endif // UPDATE_MACHINE_MOVE_LABELS
}

// move these here so gFieldSysPtr works

u32 IsPlayerOnIce(u32 collision) // run to determine if the player is on ice
{
    if (collision == 32) {
        return TRUE;
    }

    return FALSE;
}

#if defined(DEBUG_BATTLE_SCENARIOS) || defined(DEBUG_AUTO_QUEUE_SCRIPT)
u32 queueUpAutoBattleScript = 0;
u8 pendingNextTest = 0;
#endif

BOOL IsPlayerOnLadder(void)
{
    if (gFieldSysPtr == NULL) {
        return TRUE;
    }
    u32 collision = GetMetatileBehaviorAt(gFieldSysPtr, gFieldSysPtr->location->x, gFieldSysPtr->location->z);
    u32 mapId = gFieldSysPtr->location->mapId;
#if defined(DEBUG_AUTO_QUEUE_SCRIPT)
    queueUpAutoBattleScript++;
    if (queueUpAutoBattleScript == 30) {
        EventSet_Script(gFieldSysPtr, 2073, NULL);
        queueUpAutoBattleScript = 31;
    }
#elif defined(DEBUG_BATTLE_SCENARIOS)
    queueUpAutoBattleScript++;
    if (queueUpAutoBattleScript == 30) {
        EventSet_Script(gFieldSysPtr, 2073, NULL);
        TestBattle_QueueNextTest();
        queueUpAutoBattleScript = 31;
    } else if (pendingNextTest >= 20) {
        // delay some frames to give time for memory to clean up
        EventSet_Script(gFieldSysPtr, 2073, NULL);
        TestBattle_QueueNextTest();
        pendingNextTest = 0;
    } else if (TestBattle_HasMoreTests()) {
        pendingNextTest++;
    }
#endif
    // ladder collisions
    // bugsy gym
    // slowpoke well entry
    // battle tower
    return collision == 0x3C || collision == 0x3D || collision == 0x3E || mapId == 114 || mapId == 180 || (mapId >= 265 && mapId <= 271);
}
