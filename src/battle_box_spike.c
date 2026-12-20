#include "../include/battle.h"
#include "heal_after_battle.h"
#include "battle_box_picker.h"
#include "overlay.h"
#include "../include/constants/buttons.h"
#include "../include/constants/file.h"
#include "../include/constants/sndseq.h"
#include "../include/message.h"
#include "../include/pokemon.h"
#include "../include/pokemon_storage_system.h"
#include "../include/sound.h"
#include "../include/sprite.h"
#include "../include/system.h"
#include "../include/window.h"

enum {
    MENU_PALETTE_OFFSET = 0x1E8,
    MENU_MESSAGE_BANK_OFFSET = 0x1FA8,
    MENU_PROMPT_WINDOW_OFFSET = 0x2050,
    MENU_PARTY_CACHE_OFFSET = 4,
    MENU_PARTY_CACHE_ROW_SIZE = 0x50,
    MENU_WAIT_FOR_PARTY_INPUT = 1,
    PARTY_MENU_VOLUNTARY_SWITCH = 0,
    PARTY_MENU_FORCED_REPLACEMENT = 1,
    NARC_MESSAGE_DATA = 27,
    PARTY_MESSAGE_BANK = 300,
    PC_BUTTON_MESSAGE = 263,
};

static struct BattleSetup *sBattleSetup;
static struct Party *sBattleParty;
struct BattleBoxRoster gBattleBoxRoster = { .previewRow = -1 };

static u32 sReturnedField;
static int sFieldCount;
static struct PartyPokemon sPendingCapture;
static BOOL sHasPendingCapture;
static BOOL sReopenPicker;

struct BattleBoxPicker *gBattleBoxPicker;
static BOOL sOwnsPickerOverlay;
static volatile BOOL sActionPageReady;
static u32 sActionPlanes;

extern void LONG_CALL BattleBoxSpike_NativeLaunch(FieldSystem *field, struct BattleSetup *setup);
extern void LONG_CALL BattleBoxSpike_NativePartyCopy(const struct Party *from, struct Party *to);
extern int LONG_CALL BattleBoxSpike_NativeMenuInput(void *menu);
extern int LONG_CALL BattleBoxSpike_NativeActionPage(void *menu);
extern void LONG_CALL BattleBoxSpike_NativeBattleBgTransfer(void *bgConfig);
extern int LONG_CALL BattleBoxSpike_NativePartyPage(void *menu);
extern BOOL LONG_CALL BattleBoxSpike_NativeValidateShift(void *menu);
extern int LONG_CALL BattleBoxSpike_NativeCycleMon(void *menu, int selection, int direction);
extern void LONG_CALL BattleBoxSpike_NativePrompt(void *menu, int message);
extern void LONG_CALL BattleBoxSpike_RefreshMenuData(void *menu);
extern void LONG_CALL BattleBoxSpike_CreateMenuSprites(void *menu);
extern void LONG_CALL BattleBoxSpike_DestroyMenuSprites(void *menu);
extern BOOL LONG_CALL BattleBoxSpike_MenuIsFading(void *palette);
extern BOOL LONG_CALL Party_RemoveMon(struct Party *party, int slot);
extern void LONG_CALL CopyPokemonToPokemon(const struct PartyPokemon *from, struct PartyPokemon *to);
extern BOOL PCStorage_PlaceMonInBoxByIndexPair(PCStorage *storage, u32 box, u32 slot, struct BoxPokemon *mon);

static BOOL BattleBoxSpike_SupportsBattle(u32 battleType)
{
    return battleType == BATTLE_TYPE_WILD_MON || (battleType & ~BATTLE_TYPE_CAN_LOSE) == BATTLE_TYPE_TRAINER;
}

static void BattleBoxSpike_ReleaseRoster(void)
{
    if (gBattleBoxRoster.displaced != NULL) {
        sys_FreeMemoryEz(gBattleBoxRoster.displaced);
        gBattleBoxRoster.displaced = NULL;
    }
    sBattleSetup = NULL;
    sBattleParty = NULL;
    sHasPendingCapture = FALSE;
}

// The last call in the native BattleSetup destructor frees the setup itself.
// Clean up here if an exit skipped party writeback.
void BattleBoxSpike_FreeSetup(struct BattleSetup *setup)
{
    if (setup == sBattleSetup)
        BattleBoxSpike_ReleaseRoster();
    sys_FreeMemoryEz(setup);
}

void BattleBoxSpike_Launch(FieldSystem *field, struct BattleSetup *setup)
{
    sBattleSetup = BattleBoxSpike_SupportsBattle(setup->battleType) ? setup : NULL;
    sBattleParty = NULL;
    memset(gBattleBoxRoster.loans, 0, sizeof(gBattleBoxRoster.loans));
    sReturnedField = 0;
    gBattleBoxRoster.entered = 0;
    sFieldCount = sBattleSetup != NULL ? setup->party[BATTLER_PLAYER]->count : 0;
    sHasPendingCapture = FALSE;
    gBattleBoxRoster.previewRow = -1;
    sReopenPicker = FALSE;
    BattleBoxSpike_NativeLaunch(field, setup);
}

static BOOL BattleBoxSpike_HasMenu(const struct BattleBoxSpikeMenuArgs *args)
{
    return (args->mode == PARTY_MENU_VOLUNTARY_SWITCH || args->mode == PARTY_MENU_FORCED_REPLACEMENT)
        && args->battler == BATTLER_PLAYER
        && BattleBoxSpike_SupportsBattle(args->battle->battleType);
}

void LONG_CALL BattleBoxSpike_RecordSendOut(struct BattleSystem *battle, int client, int slot)
{
    if (sBattleSetup != NULL && client == BATTLER_PLAYER && slot >= 0 && slot < 6
        && battle->storage == sBattleSetup->storagePC)
        gBattleBoxRoster.entered |= 1U << slot;
}

BOOL BattleBoxSpike_ValidateShift(void *menu)
{
    if (!BattleBoxSpike_NativeValidateShift(menu))
        return FALSE;
    if (gBattleBoxRoster.previewRow < 0)
        return TRUE;

    struct BattleBoxSpikeMenuArgs *args = *(struct BattleBoxSpikeMenuArgs **)menu;
    struct BattleSystem *battle = args->battle;
    struct Party *party = BattleWorkPokePartyGet(battle, BATTLER_PLAYER);
    struct PartyPokemon *candidate = Party_GetMonByIndex(args->displayParty, gBattleBoxRoster.previewRow);
    int slot = gBattleBoxRoster.previewSlot;
    if (gBattleBoxRoster.previewReplacesRow) {
        struct PartyPokemon *last = Party_GetMonByIndex(party, slot);
        CopyPokemonToPokemon(last, &gBattleBoxRoster.displaced[slot]);
        CopyPokemonToPokemon(candidate, last);
        for (unsigned i = 0; i < NELEMS(battle->sp->obtained_exp_right_flag); i++)
            battle->sp->obtained_exp_right_flag[i] &= ~(1U << slot);
    } else {
        if (!Party_AddMon(party, candidate))
            return FALSE;

        // The picker serializes six indices. Ensure the new index is in its visible range.
        u8 *order = battle->sp->list_row[BATTLER_PLAYER];
        for (int i = slot + 1; i < (int)NELEMS(party->members); i++) {
            if (order[i] == slot) {
                order[i] = order[slot];
                break;
            }
        }
        order[slot] = slot;
    }
    sBattleParty = party;
    struct BattleBoxLoan *loan = &gBattleBoxRoster.loans[slot];
    loan->used = TRUE;
    loan->box = gBattleBoxRoster.browseBox;
    loan->boxSlot = gBattleBoxRoster.browseSlot;
    loan->fieldOrigin = gBattleBoxRoster.previewOrigin;
    loan->displaced = gBattleBoxRoster.previewReplacesRow ? slot : -1;
    gBattleBoxRoster.boxOccupant[slot] = loan->displaced;
    if (gBattleBoxRoster.previewOrigin >= 0) {
        sReturnedField |= 1U << gBattleBoxRoster.previewOrigin;
        // The original loan owns this coordinate. Update its visible occupant.
        for (int i = 0; i < 6; i++) {
            if (i != slot && gBattleBoxRoster.loans[i].used && gBattleBoxRoster.loans[i].fieldOrigin < 0
                && gBattleBoxRoster.loans[i].box == loan->box && gBattleBoxRoster.loans[i].boxSlot == loan->boxSlot) {
                gBattleBoxRoster.boxOccupant[i] = loan->displaced;
                break;
            }
        }
        loan->startItem = GetMonData(Party_GetMonByIndex(sBattleSetup->party[BATTLER_PLAYER], gBattleBoxRoster.previewOrigin),
            MON_DATA_HELD_ITEM, NULL);
    } else {
        loan->startItem = GetMonData(candidate, MON_DATA_HELD_ITEM, NULL);
    }
    gBattleBoxRoster.previewRow = -1;
    return TRUE;
}

int BattleBoxSpike_CycleMon(void *menu, int selection, int direction)
{
    if (gBattleBoxRoster.previewRow >= 0)
        return 0xFF;
    return BattleBoxSpike_NativeCycleMon(menu, selection, direction);
}

void BattleBoxSpike_PrintPrompt(void *menu, int message)
{
    const struct BattleBoxSpikeMenuArgs *args = *(struct BattleBoxSpikeMenuArgs **)menu;
    if (!BattleBoxSpike_HasMenu(args)) {
        BattleBoxSpike_NativePrompt(menu, message);
        return;
    }

    MsgData *pcMessages = NewMsgDataFromNarc(MSGDATA_LOAD_LAZY, NARC_MESSAGE_DATA, PARTY_MESSAGE_BANK, args->heap);
    if (pcMessages == NULL) {
        BattleBoxSpike_NativePrompt(menu, message);
        return;
    }

    MsgData **messages = (MsgData **)((u8 *)menu + MENU_MESSAGE_BANK_OFFSET);
    MsgData *nativeMessages = *messages;
    *messages = pcMessages;
    BattleBoxSpike_NativePrompt(menu, PC_BUTTON_MESSAGE);
    *messages = nativeMessages;
    DestroyMsgData(pcMessages);
}

static BOOL BattleBoxSpike_TappedPrompt(const struct Window *window)
{
    int x = gSystem.touchX - window->tilemapLeft * 8;
    int y = gSystem.touchY - window->tilemapTop * 8;
    return gSystem.touchNew && x >= 0 && x < window->width * 8 && y >= 0 && y < window->height * 8;
}

void BattleBoxSpike_CommitBattleDisplay(void *bgConfig)
{
    BattleBoxSpike_NativeBattleBgTransfer(bgConfig);
    if (sActionPageReady) {
        SUB_DISPLAY_CONTROL = (SUB_DISPLAY_CONTROL & ~SUB_DISPLAY_PLANES) | sActionPlanes;
        sActionPageReady = FALSE;
    }
}

static void BattleBoxSpike_RefreshParty(void *menu, int removedRow)
{
    BattleBoxSpike_DestroyMenuSprites(menu);
    // The native refresh only visits rows below the current party count.
    if (removedRow >= 0)
        memset((u8 *)menu + MENU_PARTY_CACHE_OFFSET + removedRow * MENU_PARTY_CACHE_ROW_SIZE, 0, MENU_PARTY_CACHE_ROW_SIZE);
    BattleBoxSpike_RefreshMenuData(menu);
    BattleBoxSpike_CreateMenuSprites(menu);
}

int BattleBoxSpike_ReturnToParty(void *menu)
{
    if (gBattleBoxRoster.previewRow >= 0) {
        struct BattleBoxSpikeMenuArgs *args = *(struct BattleBoxSpikeMenuArgs **)menu;
        if (gBattleBoxRoster.previewReplacesRow)
            CopyPokemonToPokemon(&gBattleBoxRoster.previewOriginal, Party_GetMonByIndex(args->displayParty, gBattleBoxRoster.previewRow));
        else
            Party_RemoveMon(args->displayParty, gBattleBoxRoster.previewRow);
        args->slotMap[gBattleBoxRoster.previewRow] = gBattleBoxRoster.previousSlotMap;
        args->selection = gBattleBoxRoster.previousSelection;
        int removedRow = gBattleBoxRoster.previewReplacesRow ? -1 : gBattleBoxRoster.previewRow;
        gBattleBoxRoster.previewRow = -1;
        sReopenPicker = TRUE;
        BattleBoxSpike_RefreshParty(menu, removedRow);
    }
    return BattleBoxSpike_NativePartyPage(menu);
}

static int BattleBoxSpike_ShowAction(void *menu, int selection)
{
    struct BattleBoxSpikeMenuArgs *args = *(struct BattleBoxSpikeMenuArgs **)menu;
    BattleBoxSpike_RefreshParty(menu, -1);
    args->selection = selection;
    PlaySE(SEQ_SE_DP_SELECT);
    int state = BattleBoxSpike_NativeActionPage(menu);
    // The battle VBlank handler reveals the new page after uploading its maps
    // and OAM. Until then the party graphics are only used as working data.
    sActionPageReady = TRUE;
    return state;
}

static const struct BattleBoxPickerApi *const sPickerApi = (const void *)BATTLE_BOX_PICKER_ADDRESS;

static void BattleBoxSpike_ReleasePickerOverlay(void)
{
    if (sOwnsPickerOverlay) {
        UnloadOverlayByID(OVERLAY_BATTLE_BOX_PICKER);
        sOwnsPickerOverlay = FALSE;
    }
}

int BattleBoxSpike_HandleMenu(void *menu)
{
    struct BattleBoxSpikeMenuArgs *args = *(struct BattleBoxSpikeMenuArgs **)menu;
    struct Window *prompt = (struct Window *)((u8 *)menu + MENU_PROMPT_WINDOW_OFFSET);
    if (!BattleBoxSpike_HasMenu(args))
        return BattleBoxSpike_NativeMenuInput(menu);
    if (gBattleBoxPicker != NULL) {
        int result = sPickerApi->input(args, &sActionPlanes);
        if (result == BATTLE_BOX_PICKER_ACTIVE)
            return MENU_WAIT_FOR_PARTY_INPUT;
        BattleBoxSpike_ReleasePickerOverlay();
        if (result >= 0)
            return BattleBoxSpike_ShowAction(menu, result);
        return MENU_WAIT_FOR_PARTY_INPUT;
    }
    if (!sReopenPicker && !(gSystem.newKeys & PAD_BUTTON_X) && !BattleBoxSpike_TappedPrompt(prompt))
        return BattleBoxSpike_NativeMenuInput(menu);
    struct BattleBoxPaletteBuffer *palette = *(void **)((u8 *)menu + MENU_PALETTE_OFFSET);
    if (BattleBoxSpike_MenuIsFading(palette))
        return MENU_WAIT_FOR_PARTY_INPUT;

    BOOL reopen = sReopenPicker;
    sReopenPicker = FALSE;
    if (sBattleSetup != NULL && sBattleSetup->storagePC != NULL
        && HandleLoadOverlay(OVERLAY_BATTLE_BOX_PICKER, 2)) {
        sOwnsPickerOverlay = TRUE;
        if (sPickerApi->open(args->heap, prompt, palette, sBattleSetup->storagePC,
            reopen ? gBattleBoxRoster.browseBox : -1, reopen ? gBattleBoxRoster.browseSlot : 0)) {
            if (!reopen)
                PlaySE(SEQ_SE_DP_SELECT);
            return MENU_WAIT_FOR_PARTY_INPUT;
        }
        BattleBoxSpike_ReleasePickerOverlay();
    }

    PlaySE(SEQ_SE_DP_CUSTOM06);
    return MENU_WAIT_FOR_PARTY_INPUT;
}

static void BattleBoxSpike_DepositResult(struct PartyPokemon *mon, PCStorage *storage, int box, int slot)
{
    struct BoxPokemon result = mon->box;
    struct BoxPokemon *original = PCStorage_GetMonByIndexPair(storage, box, slot);
    if (!result.party_lock && !result.box_lock
        && result.pid == original->pid
        && GetBoxMonData(&result, MON_DATA_SPECIES, NULL) != SPECIES_NONE
        && !result.checksum_fail
        && !GetBoxMonData(&result, MON_DATA_IS_EGG, NULL)
        && GetBoxMonData(&result, MON_DATA_OTID, NULL) == GetBoxMonData(original, MON_DATA_OTID, NULL))
        PCStorage_PlaceMonInBoxByIndexPair(storage, box, slot, &result);
}

u16 BattleBoxSpike_GetStartItem(const struct Party *party, int slot, u16 startItem)
{
    if (party == sBattleParty && gBattleBoxRoster.loans[slot].used)
        return gBattleBoxRoster.loans[slot].startItem;
    return startItem;
}

struct PartyPokemon *BattleBoxSpike_GetParkedMon(const struct Party *party, int slot)
{
    if (party == sBattleParty && gBattleBoxRoster.loans[slot].used && gBattleBoxRoster.loans[slot].displaced >= 0
        && !(sReturnedField & (1U << slot)))
        return &gBattleBoxRoster.displaced[slot];
    return NULL;
}

int BattleBoxSpike_CapturePartyCount(const struct Party *party)
{
    return party == sBattleParty ? sFieldCount : party->count;
}

BOOL BattleBoxSpike_AddCapturedMon(struct Party *party, struct PartyPokemon *caught)
{
    if (Party_AddMon(party, caught))
        return TRUE;

    if (party != sBattleParty || sFieldCount >= 6 || sHasPendingCapture)
        return FALSE;

    // The box Pokémon still needs its battle slot for capture rewards. Reuse that slot at writeback.
    CopyPokemonToPokemon(caught, &sPendingCapture);
    sHasPendingCapture = TRUE;
    return TRUE;
}

void BattleBoxSpike_CopyPartyResult(struct Party *from, struct Party *to)
{
    if (sBattleSetup != NULL && from == sBattleSetup->party[BATTLER_PLAYER]) {
        if (gBattleBoxPicker != NULL) {
            sPickerApi->close(NULL);
            BattleBoxSpike_ReleasePickerOverlay();
        }
        int count = from->count < 6 ? from->count : 6;
        for (int i = 0; i < count; i++) {
            const struct BattleBoxLoan *loan = &gBattleBoxRoster.loans[i];
            if (!loan->used)
                continue;
            struct PartyPokemon *mon = Party_GetMonByIndex(from, i);
            if (loan->fieldOrigin >= 0)
                CopyPokemonToPokemon(mon, &gBattleBoxRoster.displaced[loan->fieldOrigin]);
            else
                BattleBoxSpike_DepositResult(mon, sBattleSetup->storagePC, loan->box, loan->boxSlot);
        }
        for (int i = count - 1; i >= 0; i--) {
            if (!gBattleBoxRoster.loans[i].used)
                continue;
            if (gBattleBoxRoster.loans[i].displaced >= 0)
                CopyPokemonToPokemon(&gBattleBoxRoster.displaced[i], Party_GetMonByIndex(from, i));
            else
                Party_RemoveMon(from, i);
        }
        if (sHasPendingCapture)
            Party_AddMon(from, &sPendingCapture);
        BattleBoxSpike_ReleaseRoster();
    }
    BattleBoxSpike_NativePartyCopy(from, to);
#ifdef HEAL_AFTER_BATTLE
    // ARM9 020523E2 writes the final roster to the save party, including
    // captures. Heal that destination before the field selects a follower.
    // Keep this outside the loan branch so other encounter types heal too.
    HealParty(to);
#endif
}
