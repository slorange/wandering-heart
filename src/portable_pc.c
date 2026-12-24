#include "../include/constants/buttons.h"
#include "../include/constants/save_arrays.h"
#include "../include/constants/sndseq.h"
#include "../include/constants/species.h"
#include "../include/daycare_training.h"
#include "../include/party_menu.h"
#include "../include/pokemon.h"
#include "../include/pokemon_storage_system.h"
#include "../include/sound.h"
#include "../include/system.h"
#include "../include/task.h"
#include "constants/file.h"
#include "overlay.h"

enum {
    FIELD_HEAP = 11,
    PARTY_PICKER_HEAP = 32,
    CHOOSE_POKEMON_MESSAGE = 29,
    PORTABLE_PC_BUTTON_MESSAGE = 263,
    PARTY_MENU_ACTION_PORTABLE_PC = 0xFF,
    PC_BOX_MODE_WITHDRAW = 1,
    PC_BOX_MODE_MOVE_POKEMON = 2,
    PC_BOX_STATE_WITHDRAW_BROWSE = 0x51,
    PC_BOX_MESSAGE_WINDOW = 0x27,
    PC_BOX_WITHDRAW_PROMPT = 18,
    PC_BOX_DAYCARE_PROMPT = 61,
    PC_BOX_DAYCARE_SELECT = 62,
    PC_BOX_DAYCARE_CANCEL = 63,
    PC_BOX_DAYCARE_EGG = 64,
    PC_BOX_DAYCARE_INVALID = 65,
    PC_BOX_TRADE_PROMPT = 66,
    PC_BOX_TRADE_EGG = 67,
    PC_BOX_CURRENT_BOX_OFFSET = 0x1F,
    PC_BOX_UI_OFFSET = 0x34,
    PC_BOX_NAVIGATION_OFFSET = 0x2C,
    FIELD_MENU_INPUT_STATE_OFFSET = 0x10C,
    START_MENU_APP_ARGS_OFFSET = 0x380,
};

struct PCBoxArgs {
    void *saveData;
    void *menuInputState;
    u32 mode;
};

extern void LONG_CALL PCBox_LaunchApp(FieldSystem *field, struct PCBoxArgs *args);
extern void LONG_CALL PartyMenu_PrintWindowMessage(struct PartyMenu *menu, struct Window *window, int msgId, BOOL drawFrame);
extern void LONG_CALL PartyMenu_DrawMessageFrame(struct Window *window, BOOL deferTransfer, u16 tile, u8 palette);
extern int LONG_CALL PartyMenu_RunNormalSelection(struct PartyMenu *menu);
extern BOOL LONG_CALL StartMenu_LaunchPartyTask(TaskManager *task);
extern BOOL LONG_CALL StartMenu_ReturnFromPartyTask(TaskManager *task);
extern void LONG_CALL sub_0203C8F0(void *menu, TaskFunc callback);
extern PartyMenuArgs *LONG_CALL DaycarePC_LaunchPartyPicker(int heap, FieldSystem *field, int cursor);
extern void LONG_CALL DaycarePC_SetupNativeScript(SCRIPTCONTEXT *ctx, ScrCmdFunc callback);
extern BOOL LONG_CALL FieldSystem_ApplicationIsRunning(FieldSystem *field);
extern int LONG_CALL DaycarePC_NativeBrowse(void *work);
extern int LONG_CALL DaycarePC_NativeExit(void *work);
extern int LONG_CALL DaycarePC_NativeTouchSlot(void);
extern int LONG_CALL DaycarePC_NativeBoxInput(void *work);
extern int LONG_CALL DaycarePC_NativeGetCursor(const void *navigation);
extern void LONG_CALL DaycarePC_NativeSetBoxCursor(void *work, int slot);
extern void LONG_CALL DaycarePC_NativePreview(void *work, int slot);
extern int LONG_CALL DaycarePC_NativePreviousBox(void *work, int nextState);
extern int LONG_CALL DaycarePC_NativeNextBox(void *work, int nextState);
extern void LONG_CALL DaycarePC_NativeBoxMessage(void *work, int message, int window);

static struct PCBoxArgs sDaycarePCArgs;
static PartyMenuArgs *sDaycarePartyArgs;
static int sDaycareBox;
static int sDaycareSlot;
static int sDaycareChoice;
// The same picker, for a trade with a living trainer.
static BOOL sPickingForTrade;

enum {
    DAYCARE_CHOICE_CLOSED,
    DAYCARE_CHOICE_SELECT,
    DAYCARE_CHOICE_CANCEL,
};

static BOOL PortablePC_IsStartMenu(const PartyMenuArgs *args)
{
    // The Start Menu's party launcher supplies the field-move context.
    return args->context == PARTY_MENU_CONTEXT_0 && args->fieldMoveCheckData != NULL;
}

static BOOL PortablePC_IsDaycarePicker(const PartyMenuArgs *args)
{
    return (args->context == PARTY_MENU_CONTEXT_18 || args->context == PARTY_MENU_CONTEXT_3) && args == sDaycarePartyArgs;
}

static BOOL PortablePC_IsAvailable(const PartyMenuArgs *args)
{
    return PortablePC_IsStartMenu(args) || PortablePC_IsDaycarePicker(args);
}

void PortablePC_PrintPartyPrompt(struct PartyMenu *menu, int msgId, BOOL drawFrame)
{
    struct Window *window = &menu->windows[PARTY_MENU_WINDOW_ID_32];
    const PartyMenuArgs *args = menu->args;
    // The held-item return redraws this prompt just before restoring field context.
    BOOL returningFromHeldItem = args->context == PARTY_MENU_CONTEXT_10 && args->fieldMoveCheckData != NULL;
    if ((msgId != CHOOSE_POKEMON_MESSAGE && msgId != CHOOSE_POKEMON_MESSAGE + 1)
        || (!PortablePC_IsDaycarePicker(args)
            && (msgId != CHOOSE_POKEMON_MESSAGE || (!PortablePC_IsStartMenu(args) && !returningFromHeldItem)))) {
        PartyMenu_PrintWindowMessage(menu, window, msgId, drawFrame);
        return;
    }

    if (drawFrame)
        PartyMenu_DrawMessageFrame(window, TRUE, 0x2A, 15);

    FillWindowPixelBuffer(window, 15);
    ReadMsgDataIntoString(menu->msgData, PORTABLE_PC_BUTTON_MESSAGE, menu->formattedStrBuf);
    u32 y = (window->height * 8 - 16) / 2;
    AddTextPrinterParameterizedWithColor(window, 1, menu->formattedStrBuf, 0, y,
        TEXT_SPEED_NOTRANSFER, MAKE_TEXT_COLOR(1, 2, 15), NULL);
    ScheduleWindowCopyToVram(window);
}

static BOOL PortablePC_IsButtonTapped(const struct Window *window)
{
    int x = gSystem.touchX - window->tilemapLeft * 8;
    int y = gSystem.touchY - window->tilemapTop * 8;
    return gSystem.touchNew && x >= 0 && x < window->width * 8
        && y >= 0 && y < window->height * 8;
}

int PortablePC_HandlePartyInput(struct PartyMenu *menu)
{
    if (PortablePC_IsAvailable(menu->args) && !menu->contextMenuButtonAnim.active
        && ((gSystem.newKeys & PAD_BUTTON_X) || PortablePC_IsButtonTapped(&menu->windows[PARTY_MENU_WINDOW_ID_32]))) {
        PlaySE(SEQ_SE_DP_SELECT);
        menu->args->selectedAction = PARTY_MENU_ACTION_PORTABLE_PC;
        return PARTY_MENU_STATE_BEGIN_EXIT;
    }

    return PartyMenu_RunNormalSelection(menu);
}

static BOOL PortablePC_ReturnToParty(TaskManager *task)
{
    void **appArgs = (void **)((u8 *)task->env + START_MENU_APP_ARGS_OFFSET);
    sys_FreeMemoryEz(*appArgs);
    return StartMenu_LaunchPartyTask(task);
}

BOOL PortablePC_HandlePartyReturn(TaskManager *task)
{
    void **appArgs = (void **)((u8 *)task->env + START_MENU_APP_ARGS_OFFSET);
    PartyMenuArgs *partyArgs = *appArgs;
    if (!PortablePC_IsStartMenu(partyArgs) || partyArgs->selectedAction != PARTY_MENU_ACTION_PORTABLE_PC)
        return StartMenu_ReturnFromPartyTask(task);

    FieldSystem *field = task->fieldSystem;
    sys_FreeMemoryEz(partyArgs);
    struct PCBoxArgs *storageArgs = sys_AllocMemory(FIELD_HEAP, sizeof(*storageArgs));
    storageArgs->saveData = field->savedata;
    storageArgs->menuInputState = (u8 *)field + FIELD_MENU_INPUT_STATE_OFFSET;
    storageArgs->mode = PC_BOX_MODE_MOVE_POKEMON;

    *appArgs = storageArgs;
    PCBox_LaunchApp(field, storageArgs);
    sub_0203C8F0(task->env, PortablePC_ReturnToParty);
    return FALSE;
}

static PartyMenuArgs *DaycarePC_OpenPartyPicker(FieldSystem *field, int cursor)
{
    PartyMenuArgs *args = DaycarePC_LaunchPartyPicker(PARTY_PICKER_HEAP, field, cursor);
    // The screen starts on the next frame. This context has no Store option.
    if (sPickingForTrade)
        args->context = PARTY_MENU_CONTEXT_3;
    sDaycarePartyArgs = args;
    return args;
}

static BOOL DaycarePC_WaitForPicker(SCRIPTCONTEXT *ctx)
{
    FieldSystem *field = ctx->fsys;
    if (FieldSystem_ApplicationIsRunning(field))
        return FALSE;

    PartyMenuArgs **args = FieldSysGetAttrAddr(field, SCRIPTENV_AC);
    if (*args == (void *)&sDaycarePCArgs) {
        if (sDaycareBox < 0) {
            *args = DaycarePC_OpenPartyPicker(field, ctx->data[0]);
            return FALSE;
        }

        // Native commands 351 and 552 read only the slot and action before freeing these args.
        *args = sys_AllocMemory(FIELD_HEAP, sizeof(**args));
        (*args)->partySlot = DAYCARE_BOX_SELECTION;
        (*args)->selectedAction = 0;
        return TRUE;
    }

    sDaycarePartyArgs = NULL;
    if ((*args)->selectedAction != PARTY_MENU_ACTION_PORTABLE_PC)
        return TRUE;

    ctx->data[0] = (*args)->partySlot;
    sys_FreeMemoryEz(*args);
    sDaycarePCArgs.saveData = field->savedata;
    sDaycarePCArgs.menuInputState = (u8 *)field + FIELD_MENU_INPUT_STATE_OFFSET;
    sDaycarePCArgs.mode = PC_BOX_MODE_WITHDRAW;
    sDaycareChoice = DAYCARE_CHOICE_CLOSED;
    *args = (void *)&sDaycarePCArgs;
    PCBox_LaunchApp(field, &sDaycarePCArgs);
    return FALSE;
}

static BOOL DaycarePC_IsBoxPicker(const void *work)
{
    return *(const struct PCBoxArgs *const *)work == &sDaycarePCArgs;
}

static BOOL DaycarePC_IsEgg(struct BoxPokemon *mon)
{
    u32 speciesOrEgg = GetBoxMonData(mon, MON_DATA_SPECIES_OR_EGG, NULL);
    return speciesOrEgg == SPECIES_EGG || speciesOrEgg == SPECIES_BAD_EGG
        || GetBoxMonData(mon, MON_DATA_SANITY_IS_EGG, NULL)
        || GetBoxMonData(mon, MON_DATA_IS_EGG, NULL);
}

static BOOL DaycarePC_IsEligible(struct BoxPokemon *mon)
{
    return GetBoxMonData(mon, MON_DATA_SPECIES, NULL) != SPECIES_NONE
        && !DaycarePC_IsEgg(mon)
        && !GetBoxMonData(mon, MON_DATA_CHECKSUM_FAILED, NULL)
        && !BoxMonIsHoldingMail(mon);
}

static int DaycarePC_PromptMessage(void)
{
    return sPickingForTrade ? PC_BOX_TRADE_PROMPT : PC_BOX_DAYCARE_PROMPT;
}

void DaycarePC_PrintBoxPrompt(void *work, int message, int window)
{
    if (message == PC_BOX_WITHDRAW_PROMPT && DaycarePC_IsBoxPicker(work))
        message = DaycarePC_PromptMessage();
    DaycarePC_NativeBoxMessage(work, message, window);
}

static void DaycarePC_ShowBoxMessage(void *work, int message)
{
    DaycarePC_NativeBoxMessage(work, message, PC_BOX_MESSAGE_WINDOW);
}

static void DaycarePC_ChooseBoxMon(void *work, int slot)
{
    int box = ((u8 *)work)[PC_BOX_CURRENT_BOX_OFFSET];
    if ((unsigned)box >= NUM_PC_BOXES || (unsigned)slot >= MONS_PER_BOX)
        return;

    PCStorage *storage = SaveArray_Get(sDaycarePCArgs.saveData, SAVE_PC_STORAGE);
    struct BoxPokemon *mon = PCStorage_GetMonByIndexPair(storage, box, slot);
    DaycarePC_NativeSetBoxCursor(work, slot);
    DaycarePC_NativePreview(work, slot);
    if (!DaycarePC_IsEligible(mon)) {
        PlaySE(SEQ_SE_DP_BOX03);
        DaycarePC_ShowBoxMessage(work, !DaycarePC_IsEgg(mon) ? PC_BOX_DAYCARE_INVALID
            : sPickingForTrade ? PC_BOX_TRADE_EGG : PC_BOX_DAYCARE_EGG);
        return;
    }

    sDaycareSlot = slot;
    sDaycareChoice = DAYCARE_CHOICE_SELECT;
    PlaySE(SEQ_SE_DP_SELECT);
    DaycarePC_ShowBoxMessage(work, PC_BOX_DAYCARE_SELECT);
}

static int DaycarePC_BoxChoice(void *work)
{
    u32 keys = gSystem.newKeys;
    BOOL touch = gSystem.touchNew && gSystem.touchY >= 166 && gSystem.touchY < 192
        && gSystem.touchX >= 8 && gSystem.touchX < 132;
    int choice = touch ? (gSystem.touchX < 62 ? DAYCARE_CHOICE_SELECT : DAYCARE_CHOICE_CANCEL)
        : sDaycareChoice;
    if ((keys & PAD_BUTTON_B) || ((touch || (keys & PAD_BUTTON_A)) && choice == DAYCARE_CHOICE_CANCEL)) {
        sDaycareChoice = DAYCARE_CHOICE_CLOSED;
        PlaySE(SEQ_SE_DP_SELECT);
        DaycarePC_ShowBoxMessage(work, DaycarePC_PromptMessage());
    } else if (touch || (keys & PAD_BUTTON_A)) {
        sDaycareChoice = DAYCARE_CHOICE_CLOSED;
        sDaycareBox = ((u8 *)work)[PC_BOX_CURRENT_BOX_OFFSET];
        return DaycarePC_NativeExit(work);
    } else if (keys & (PAD_KEY_LEFT | PAD_KEY_RIGHT)) {
        sDaycareChoice = sDaycareChoice == DAYCARE_CHOICE_SELECT ? DAYCARE_CHOICE_CANCEL : DAYCARE_CHOICE_SELECT;
        DaycarePC_ShowBoxMessage(work, sDaycareChoice == DAYCARE_CHOICE_SELECT
            ? PC_BOX_DAYCARE_SELECT : PC_BOX_DAYCARE_CANCEL);
    }
    return PC_BOX_STATE_WITHDRAW_BROWSE;
}

int DaycarePC_Browse(void *work)
{
    if (!DaycarePC_IsBoxPicker(work))
        return DaycarePC_NativeBrowse(work);
    if (sDaycareChoice != DAYCARE_CHOICE_CLOSED)
        return DaycarePC_BoxChoice(work);

    // Only cursor navigation, box switching, and exit are shared with the storage UI.
    u32 keys = gSystem.newKeys;
    if (gSystem.touchNew) {
        int slot = DaycarePC_NativeTouchSlot();
        if ((unsigned)slot < MONS_PER_BOX) {
            DaycarePC_ChooseBoxMon(work, slot);
            return PC_BOX_STATE_WITHDRAW_BROWSE;
        }
        if (gSystem.touchY >= 16 && gSystem.touchY < 42) {
            if (gSystem.touchX < 24)
                return DaycarePC_NativePreviousBox(work, PC_BOX_STATE_WITHDRAW_BROWSE);
            if (gSystem.touchX >= 232)
                return DaycarePC_NativeNextBox(work, PC_BOX_STATE_WITHDRAW_BROWSE);
        }
        if (gSystem.touchY >= 165 && gSystem.touchX >= 192)
            return DaycarePC_NativeExit(work);
    }

    if (keys & PAD_BUTTON_B)
        return DaycarePC_NativeExit(work);

    int input = DaycarePC_NativeBoxInput(work);
    const u8 *ui = *(const u8 **)((u8 *)work + PC_BOX_UI_OFFSET);
    const void *navigation = *(const void *const *)(ui + PC_BOX_NAVIGATION_OFFSET);
    int cursor = DaycarePC_NativeGetCursor(navigation);
    if ((keys & PAD_BUTTON_L) || input == 0x1F || (cursor == 0x1E && (keys & PAD_KEY_LEFT)))
        return DaycarePC_NativePreviousBox(work, PC_BOX_STATE_WITHDRAW_BROWSE);
    if ((keys & PAD_BUTTON_R) || input == 0x20 || (cursor == 0x1E && (keys & PAD_KEY_RIGHT)))
        return DaycarePC_NativeNextBox(work, PC_BOX_STATE_WITHDRAW_BROWSE);
    if ((keys & PAD_BUTTON_A) && (unsigned)input < MONS_PER_BOX)
        DaycarePC_ChooseBoxMon(work, input);
    else if ((keys & PAD_BUTTON_A) && input == 0x21)
        return DaycarePC_NativeExit(work);
    else if (input == -3 && (unsigned)cursor < MONS_PER_BOX)
        DaycarePC_NativePreview(work, cursor);
    return PC_BOX_STATE_WITHDRAW_BROWSE;
}

// The Pokemon and its box, when the picker returned DAYCARE_BOX_SELECTION.
struct BoxPokemon *DaycarePC_GetSelection(FieldSystem *field, int *box)
{
    *box = sDaycareBox;
    return PCStorage_GetMonByIndexPair(SaveArray_Get(field->savedata, SAVE_PC_STORAGE), sDaycareBox, sDaycareSlot);
}

// The PC app and its asynchronous callback remain resident.
u32 DaycarePCDepositFieldAddr;

BOOL DaycarePC_HandleScript(SCRIPTCONTEXT *ctx, u16 action)
{
    FieldSystem *field = ctx->fsys;
    if (action == 0 || action == 4) {
        sDaycareBox = -1;
        sPickingForTrade = action == 4;
        PartyMenuArgs **args = FieldSysGetAttrAddr(field, SCRIPTENV_AC);
        *args = DaycarePC_OpenPartyPicker(field, sPickingForTrade ? 0 : VarGet(field, 0x800C));
        DaycarePC_SetupNativeScript(ctx, DaycarePC_WaitForPicker);
        return TRUE;
    }

    int box = sDaycareBox;
    if (action != 1)
        sDaycareBox = -1;
    if (action == 3)
        return FALSE;
    VarSet(field, 0x8001, SPECIES_NONE);
    if (box < 0)
        return FALSE;

    PCStorage *storage = SaveArray_Get(field->savedata, SAVE_PC_STORAGE);
    struct BoxPokemon *mon = PCStorage_GetMonByIndexPair(storage, box, sDaycareSlot);
    if (!DaycarePC_IsEligible(mon))
        return FALSE;

    u16 species = GetBoxMonData(mon, MON_DATA_SPECIES, NULL);
    if (action == 1) {
        MessageFormat **format = GetEvScriptWorkMemberAdrs(field, SCRIPTENV_MSGFMT);
        BufferBoxMonNickname(*format, 0, mon);
    } else {
        typedef BOOL (*DaycareFieldDeposit)(FieldSystem *, PCStorage *, struct BoxPokemon *, int);
        if (!DaycarePCDepositFieldAddr || !IsOverlayLoaded(OVERLAY_FIELD_EXTENSION)
            || !((DaycareFieldDeposit)DaycarePCDepositFieldAddr)(field, storage, mon, box))
            return FALSE;
    }
    VarSet(field, 0x8001, species);
    return FALSE;
}
