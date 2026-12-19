#include "../include/repel.h"

#include "../include/heal_after_battle.h"
#include "../include/bag.h"
#include "../include/constants/file.h"
#include "../include/constants/item.h"
#include "../include/item.h"
#include "../include/message.h"
#include "../include/sound.h"

void Repel_SetCurrentType();

#ifdef IMPLEMENT_REUSABLE_REPELS
// Timed Repels use at most 250 steps. Keep the toggle in the saved counter
// so the existing lead-level encounter check still sees an active Repel.
#define REPEL_ALWAYS_ON 255
#define BAG_MESSAGE_BANK 10
#define MSG_REPEL_ON 129
#define MSG_REPEL_OFF 130

String *LONG_CALL BagApp_TryUseRepel(void *app, u16 item);
void LONG_CALL Item_GetUseMessage(SaveData *save, String *text, u16 item, u32 heap);

static int ToggleRepel(SaveData *save)
{
    u8 *steps = SaveData_GetRepelPtr(EncDataSave_GetSaveDataPtr(save));
    *steps = *steps ? 0 : REPEL_ALWAYS_ON;
    PlaySE(1535); // SEQ_SE_DP_CARD2
    return *steps ? MSG_REPEL_ON : MSG_REPEL_OFF;
}

String *Bag_ToggleRepel(void *app, u16 item)
{
    if (item != ITEM_REPEL)
        return BagApp_TryUseRepel(app, item);

    // Overlay 15 uses quantity zero for reusable items such as GB Sounds.
    *(u16 *)((u8 *)app + 0x680) = 0;
    MsgData *messages = *(MsgData **)((u8 *)app + 0x2f0);
    return NewString_ReadMsgData(messages, ToggleRepel(SaveBlock2_get()));
}

void RegisteredItem_GetUseMessage(SaveData *save, String *text, u16 item, u32 heap)
{
    if (item != ITEM_REPEL) {
        Item_GetUseMessage(save, text, item, heap);
        return;
    }
    MsgData *messages = NewMsgDataFromNarc(MSGDATA_LOAD_LAZY, ARC_MSG_DATA, BAG_MESSAGE_BANK, heap);
    ReadMsgDataIntoString(messages, ToggleRepel(save), text);
    DestroyMsgData(messages);
}

u16 ALIGN4 CurrentRepelType = 0;

bool32 PlayerStepEvent_RepelCounterDecrement(SaveData *saveData, FieldSystem *fieldSystem)
{
#ifdef HEAL_AFTER_BATTLE
    HealAfterBattle_HealPartyOnFieldStep(saveData);
#endif // HEAL_AFTER_BATTLE

    void *roamerSaveData = EncDataSave_GetSaveDataPtr(saveData);
    u8 *repel_addr = SaveData_GetRepelPtr(roamerSaveData);

    if (*repel_addr != 0 && *repel_addr != REPEL_ALWAYS_ON) {
        (*repel_addr)--;

        if (*repel_addr == 0) {
            BAG_DATA *bag = Sav2_Bag_get(saveData);
            u16 currentRepel = Repel_GetMostRecent();
            if (currentRepel && Bag_HasItem(bag, currentRepel, 1, HEAPID_WORLD)) {
                EventSet_Script(fieldSystem, 2072, NULL);
            } else {
                EventSet_Script(fieldSystem, 2022, NULL);
            }

            return TRUE;
        }
    }

    return FALSE;
}

u16 Repel_GetMostRecent()
{
    Repel_SetCurrentType();
    return CurrentRepelType;
}

BOOL Repel_Use(u16 item_id, u32 heap_id)
{
    SaveData *saveData = SaveBlock2_get();
    void *roamerSaveData = EncDataSave_GetSaveDataPtr(saveData);
    u8 *repel_addr = SaveData_GetRepelPtr(roamerSaveData);

    BAG_DATA *bag = Sav2_Bag_get(saveData);

    item_id = Repel_GetMostRecent();

    if (item_id && Bag_TakeItem(bag, item_id, 1, heap_id)) {
        *repel_addr = Repel_GetSteps(item_id, heap_id);
        return TRUE;
    }

    return FALSE;
}

u8 Repel_GetSteps(u16 item_id, u32 heap_id)
{
    return GetItemData(item_id, ITEM_PARAM_HOLD_EFFECT_PARAM, heap_id);
}
#endif

void Repel_SetCurrentType()
{
#ifdef IMPLEMENT_REUSABLE_REPELS
    u16 item_id = 0;
    BAG_DATA *bag = Sav2_Bag_get(SaveBlock2_get());
    if (Bag_HasItem(bag, ITEM_MAX_REPEL, 1, HEAPID_MAIN_HEAP)) {
        item_id = ITEM_MAX_REPEL;
    } else if (Bag_HasItem(bag, ITEM_SUPER_REPEL, 1, HEAPID_MAIN_HEAP)) {
        item_id = ITEM_SUPER_REPEL;
    }

    CurrentRepelType = item_id;
#endif
}
