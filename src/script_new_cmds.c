#include "../include/rtc.h"
#include "../include/config.h"
#include "../include/apricorn_craft.h"
#include "../include/apricorn_tree.h"
#include "../include/abra_travel.h"
#include "../include/daycare_training.h"
#include "../include/game_clock.h"
#include "../include/constants/file.h"
#include "../include/constants/item.h"
#include "../include/constants/moves.h"
#include "../include/constants/save_arrays.h"
#include "../include/constants/species.h"
#include "../include/ecology/ecology_script.h"
#include "../include/encounter_overlay.h"
#include "../include/field_pickups.h"
#include "../include/fishing_rod.h"
#include "../include/pokedex.h"
#include "../include/pokemon.h"
#include "../include/pokemon_storage_system.h"
#include "../include/repel.h"
#include "../include/research_rewards.h"
#include "../include/roamer.h"
#include "../include/save.h"
#include "../include/script.h"
#include "../include/types.h"

#define SCRIPT_NEW_CMD_REPEL_USE             0
#define SCRIPT_NEW_CMD_FISHING_ROD_COUNT     1
#define SCRIPT_NEW_CMD_FISHING_ROD_REMAINING 2
#define SCRIPT_NEW_CMD_GIVE_JOHTO_BADGE       3
#define SCRIPT_NEW_CMD_ECOLOGY_GENERATE       4
#define SCRIPT_NEW_CMD_APRICORN_CRAFT         5
#define SCRIPT_NEW_CMD_ABRA_TRAVEL            6
#define SCRIPT_NEW_CMD_CENTER_REST            7
#define SCRIPT_NEW_CMD_FIELD_PICKUP           8
#define SCRIPT_NEW_CMD_APRICORN_TREE          9
#define SCRIPT_NEW_CMD_UNOWN_RESEARCH       10
#define SCRIPT_NEW_CMD_FOSSIL_RESTORATION   26
#define SCRIPT_NEW_CMD_RESEARCH_PROGRESS    27
#define SCRIPT_NEW_CMD_RESEARCH_REWARDS     28
#define SCRIPT_NEW_CMD_RESEARCH_AVAILABLE   29
#define SCRIPT_NEW_CMD_RESEARCH_ADVICE      30
#define SCRIPT_NEW_CMD_FIND_FIELD_MOVE_USER         31
#define SCRIPT_NEW_CMD_BUFFER_FIELD_MOVE_USER       32
#define SCRIPT_NEW_CMD_PLAY_FIELD_MOVE_ANIMATION    33
#define SCRIPT_NEW_CMD_CAVE_FLASH_WARP              34
#define SCRIPT_NEW_CMD_DAYCARE_DEPOSIT_MESSAGE      35
#define SCRIPT_NEW_CMD_DAYCARE_EGG_PICKUP           36
#define SCRIPT_NEW_CMD_DAYCARE_PC                   37
#define SCRIPT_NEW_CMD_DAYCARE_NAMES                38
#define SCRIPT_NEW_CMD_EV_CAMP                      39
#define SCRIPT_NEW_CMD_IS_NIGHT                    40
#define SCRIPT_NEW_CMD_GIFT_EEVEE                  41
#define SCRIPT_NEW_CMD_GAME_CORNER_PRIZE           42
#define SCRIPT_NEW_CMD_SELL_COINS                  43
#define SCRIPT_NEW_CMD_BUY_COINS                   44
#define SCRIPT_NEW_CMD_MAX 256
#define FOSSIL_RESTORATION_FEE             500

extern BOOL LONG_CALL FieldSystem_ApricornTree_HasFruit(FieldSystem *, LocalMapObject *);
extern int LONG_CALL FieldSystem_ApricornTree_GetApricorn(FieldSystem *, LocalMapObject *);
extern int LONG_CALL PokeParty_GetPokeCount(const struct Party *);
extern int LONG_CALL CutAnimation_GetFacing(FIELD_PLAYER_AVATAR *);
extern void *LONG_CALL CutAnimation_Start(FieldSystem *, int, struct PartyPokemon *, int);
extern BOOL LONG_CALL CutAnimation_Wait(SCRIPTCONTEXT *);
extern void LONG_CALL AbraTravel_SetNative(SCRIPTCONTEXT *, ScrCmdFunc);
extern void LONG_CALL StartWaterfallInteraction(FieldSystem *, int);
extern void LONG_CALL FieldWarp_Script(void *task, int map, int warp, int x, int z, int direction);

// The native script compares the result with 6 for "no move user".
// Values starting at 7 encode a box and slot, never a party index.
enum { FIELD_MOVE_NO_USER = 6, FIELD_MOVE_BOX_USER = 7 };

static BOOL BoxMonKnowsFieldMove(struct BoxPokemon *mon, u16 move)
{
    if (!GetBoxMonData(mon, MON_DATA_SPECIES_EXISTS, NULL)
        || GetBoxMonData(mon, MON_DATA_IS_EGG, NULL))
        return FALSE;

    for (int i = 0; i < MAX_MON_MOVES; i++) {
        if (GetBoxMonData(mon, MON_DATA_MOVE1 + i, NULL) == move)
            return TRUE;
    }
    return FALSE;
}

static u16 FindCollectionMoveUser(void *save, u16 move)
{
    struct Party *party = SaveData_GetPlayerPartyPtr(save);
    int count = PokeParty_GetPokeCount(party);
    for (int i = 0; i < count; i++) {
        if (BoxMonKnowsFieldMove(&Party_GetMonByIndex(party, i)->box, move))
            return i;
    }

    PCStorage *storage = SaveArray_Get(save, SAVE_PC_STORAGE);
    for (int box = 0; box < NUM_PC_BOXES; box++) {
        for (int slot = 0; slot < MONS_PER_BOX; slot++) {
            if (BoxMonKnowsFieldMove(PCStorage_GetMonByIndexPair(storage, box, slot), move))
                return FIELD_MOVE_BOX_USER + box * MONS_PER_BOX + slot;
        }
    }
    return FIELD_MOVE_NO_USER;
}

static struct BoxPokemon *GetFieldMoveUser(void *save, u16 user)
{
    if (user < FIELD_MOVE_NO_USER) {
        struct Party *party = SaveData_GetPlayerPartyPtr(save);
        if (user < PokeParty_GetPokeCount(party))
            return &Party_GetMonByIndex(party, user)->box;
    } else if (user >= FIELD_MOVE_BOX_USER && user < FIELD_MOVE_BOX_USER + NUM_PC_BOXES * MONS_PER_BOX) {
        PCStorage *storage = SaveArray_Get(save, SAVE_PC_STORAGE);
        int slot = user - FIELD_MOVE_BOX_USER;
        return PCStorage_GetMonByIndexPair(storage, slot / MONS_PER_BOX, slot % MONS_PER_BOX);
    }
    return NULL;
}

// The A-button shore check only compares the result with 0xFF.
u32 CollectionMoveTerrainCheck(void *save, u16 move)
{
    return FindCollectionMoveUser(save, move) == FIELD_MOVE_NO_USER ? 0xFF : 0;
}

BOOL TryCollectionWaterfall(FieldSystem *field, int direction)
{
    if (FindCollectionMoveUser(field->savedata, MOVE_WATERFALL) == FIELD_MOVE_NO_USER)
        return FALSE;
    StartWaterfallInteraction(field, direction);
    return TRUE;
}

// Overlay 1 keeps this pointer until the traversal animation ends. Its field
// tasks are serialized, so only one boxed traversal performer can be in use.
static struct PartyPokemon sBoxedTraversalPerformer;

struct PartyPokemon *GetTraversalMoveUser(FieldSystem *field, u16 user)
{
    struct BoxPokemon *mon = GetFieldMoveUser(field->savedata, user);
    if (user < FIELD_MOVE_BOX_USER || !mon)
        return (struct PartyPokemon *)mon;

    CopyBoxPokemonToPokemon(mon, &sBoxedTraversalPerformer);
    return &sBoxedTraversalPerformer;
}

static BOOL WaitForBoxedFieldMove(SCRIPTCONTEXT *ctx)
{
    if (!CutAnimation_Wait(ctx))
        return FALSE;
    sys_FreeMemoryEz((void *)ctx->data[3]);
    ctx->data[3] = 0;
    return TRUE;
}

static BOOL PlayFieldMoveAnimation(SCRIPTCONTEXT *ctx, u16 user)
{
    struct BoxPokemon *mon = GetFieldMoveUser(ctx->fsys->savedata, user);
    if (!mon)
        return FALSE;

    // The native animation retains the PokÃ©mon until its wait callback completes.
    struct PartyPokemon *performer;
    ScrCmdFunc wait = CutAnimation_Wait;
    if (user < FIELD_MOVE_NO_USER) {
        performer = (struct PartyPokemon *)mon;
    } else {
        performer = sys_AllocMemory(HEAPID_WORLD, sizeof(*performer));
        if (!performer)
            return FALSE;
        CopyBoxPokemonToPokemon(mon, performer);
        ctx->data[3] = (u32)performer;
        wait = WaitForBoxedFieldMove;
    }
    void **work = GetEvScriptWorkMemberAdrs(ctx->fsys, SCRIPTENV_GENERIC_WORK_PTR);
    *work = CutAnimation_Start(ctx->fsys, 0, performer, CutAnimation_GetFacing(ctx->fsys->playerAvatar));
    AbraTravel_SetNative(ctx, wait);
    return TRUE;
}

// Indexed by the seven consecutive fossil item IDs, starting at Root Fossil.
static const u16 sFossilSpecies[] = {
    SPECIES_LILEEP, SPECIES_ANORITH, SPECIES_OMANYTE, SPECIES_KABUTO,
    SPECIES_AERODACTYL, SPECIES_SHIELDON, SPECIES_CRANIDOS,
};

// Keep these flags in sync with scr_seq_center_plates.s.
#define RESEARCH_FIRST_PLATE_FLAG 2895
#define RESEARCH_PLATE_COUNT 17
#define VAR_RESEARCH_REPORTED_UNOWN 0x4168
#define VAR_RESEARCH_REPORTED_PLATES 0x4169
#define VAR_RESEARCH_REPORTED_DEX 0x416A
#define VAR_RESEARCH_REPORTED_LETTER_HINT 0x416B
#define VAR_RESEARCH_TOKENS_ISSUED 0x416E
#define RESEARCH_TOKENS_IN_BAG 0x8000

// Index 0 is the 2% milestone. Never reorder entries once saves use this chain.
static const u8 sResearchTokenTiers[] = {
    1, 1, 1, 2, 1, 1, 2, 1, 2, 1,
    2, 1, 3, 2, 1, 3, 2, 1, 3, 4,
    3, 1, 2, 2, 5, 3, 2, 4, 1, 3,
    2, 3, 4, 2, 5, 3, 5, 4, 5, 3,
    5, 4, 5, 3, 5, 4, 5, 4, 4, 4,
};

static const u16 sResearchDexExtras[] = {
    SPECIES_SYLVEON, SPECIES_KLEAVOR, SPECIES_WYRDEER, SPECIES_URSALUNA,
    SPECIES_ANNIHILAPE, SPECIES_FARIGIRAF, SPECIES_DUDUNSPARCE,
    SPECIES_LARVESTA, SPECIES_VOLCARONA,
};

#define RESEARCH_DEX_COUNT (SPECIES_ARCEUS + NELEMS(sResearchDexExtras))

static BOOL DeliverResearchTokens(void *save, SCRIPT_STATE *state, u16 first, u16 end, u16 redeemed)
{
    u16 quantities[5] = {0};
    for (u16 i = first; i < end; i++)
        quantities[sResearchTokenTiers[i] - 1]++;
    quantities[0] = redeemed < quantities[0] ? quantities[0] - redeemed : 0;

    BAG_DATA *bag = Sav2_Bag_get(save);
    BAG_DATA *trial = sys_AllocMemory(HEAPID_WORLD, sizeof(*trial));
    if (trial == NULL)
        return FALSE;
    Sav2_Bag_copy(bag, trial);
    BOOL delivered = TRUE;
    for (u16 i = 0; i < NELEMS(quantities); i++) {
        if (quantities[i] && !Bag_AddItem(trial, ITEM_RESEARCH_TOKEN_T1 + i, quantities[i], HEAPID_WORLD)) {
            delivered = FALSE;
            break;
        }
    }
    if (delivered) {
        Sav2_Bag_copy(trial, bag);
        SetScriptVarPassSave(state, VAR_RESEARCH_TOKENS_ISSUED, RESEARCH_TOKENS_IN_BAG | end);
    }
    sys_FreeMemoryEz(trial);
    return delivered;
}

static void CountResearch(void *save, u16 *plates, u16 *unown, u16 *caught)
{
    SCRIPT_STATE *state = SavArray_Flags_get(save);
    struct Save_DexData *dex = SaveData_GetDexPtr(save);
    *plates = 0;
    *caught = 0;
    *unown = Pokedex_CountCaughtUnown(dex);

    for (u16 index = 0; index < RESEARCH_PLATE_COUNT; index++)
        *plates += CheckScriptFlagPassSave(state, RESEARCH_FIRST_PLATE_FLAG + index) != 0;
    for (u16 species = SPECIES_BULBASAUR; species <= SPECIES_ARCEUS; species++)
        *caught += GetCaughtFlag(dex, species) != 0;
    for (u16 index = 0; index < NELEMS(sResearchDexExtras); index++)
        *caught += GetCaughtFlag(dex, sResearchDexExtras[index]) != 0;
}

static u16 ResearchMissingLetter(struct Save_DexData *dex)
{
    u16 letter = 0;
    while (letter < 26 && Pokedex_HasCaughtUnownForm(dex, letter))
        letter++;
    return letter;
}

static void ReadResearchAdvice(void *save)
{
    SCRIPT_STATE *state = SavArray_Flags_get(save);
    const u8 plateClues[] = { 3, 10, 16, 15, 5, 1, 4, 13, 14 };
    u16 plate = 0;
    while (plate < NELEMS(plateClues)
           && CheckScriptFlagPassSave(state, RESEARCH_FIRST_PLATE_FLAG + plateClues[plate]))
        plate++;

    SetScriptVar(0x8000, GetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_UNOWN));
    SetScriptVar(0x8001, GetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_PLATES));
    SetScriptVar(0x8002, GetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_DEX));
    // Letter and Plate hints are consecutive texts, followed by the fallback.
    SetScriptVar(0x8003, 216 + GetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_LETTER_HINT));
    SetScriptVar(0x8004, 243 + plate);
}

static void ReadResearchProgress(void *save)
{
    SCRIPT_STATE *state = SavArray_Flags_get(save);
    u16 plates, unown, caught;
    CountResearch(save, &plates, &unown, &caught);
    u16 oldUnown = GetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_UNOWN);
    u16 oldPlates = GetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_PLATES);
    u16 oldDex = GetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_DEX);
    SetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_UNOWN, unown);
    SetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_PLATES, plates);
    SetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_DEX, caught);
    SetScriptVarPassSave(state, VAR_RESEARCH_REPORTED_LETTER_HINT,
                         ResearchMissingLetter(SaveData_GetDexPtr(save)));

    u16 progress = 2 * plates + unown + (38 * caught) / RESEARCH_DEX_COUNT;
    u16 milestone = progress / 2;
    u16 stored = GetScriptVarPassSave(state, VAR_RESEARCH_TOKENS_ISSUED);
    u16 issued = stored & ~RESEARCH_TOKENS_IN_BAG;
    if (issued > NELEMS(sResearchTokenTiers))
        issued = NELEMS(sResearchTokenTiers);
    BOOL migrated = (stored & RESEARCH_TOKENS_IN_BAG) != 0;
    u16 end = issued > milestone ? issued : milestone;
    u16 first = migrated ? issued : 0;
    u16 redeemed = migrated ? 0 : GetScriptVarPassSave(state, VAR_RESEARCH_CANDY_CLAIMS);
    BOOL pending = end > first;
    BOOL delivered = !pending || DeliverResearchTokens(save, state, first, end, redeemed);

    SetScriptVar(0x8000, plates);
    SetScriptVar(0x8001, unown);
    SetScriptVar(0x8002, caught);
    SetScriptVar(0x8003, progress);
    SetScriptVar(0x8004, RESEARCH_DEX_COUNT);
    SetScriptVar(0x8005, delivered && end - first > redeemed ? end - first - redeemed : 0);
    SetScriptVar(0x8006, !delivered);
    SetScriptVar(0x8007, unown > oldUnown ? unown - oldUnown : 0);
    SetScriptVar(0x8008, plates > oldPlates ? plates - oldPlates : 0);
    SetScriptVar(0x8009, caught > oldDex ? caught - oldDex : 0);
    // The field's variable-message command still uses an eight-bit text index.
    static const u8 totalMessages[] = {80, 81, 83, 84, 85, 86, 87, 88};
    u8 reveal = (unown >= 24) | ((plates >= 14) << 1) | ((caught >= 450) << 2);
    SetScriptVar(0x800B, totalMessages[reveal]);
}

static u16 RestoreFossil(void *save, u16 item)
{
    struct PlayerProfile *profile = Sav2_PlayerData_GetProfileAddr(save);
    struct Party *party = SaveData_GetPlayerPartyPtr(save);
    BAG_DATA *bag = Sav2_Bag_get(save);

    if (item < ITEM_ROOT_FOSSIL || item > ITEM_SKULL_FOSSIL)
        return 0;
    if (profile->money < FOSSIL_RESTORATION_FEE)
        return 3;
    if (party->count >= party->maxPossibleCount
        && PCStorage_CountEmptySpotsInAllBoxes(SaveArray_Get(save, SAVE_PC_STORAGE)) == 0)
        return 4;

    BAG_DATA *trial = sys_AllocMemory(HEAPID_WORLD, sizeof(*trial));
    if (trial == NULL)
        return 0;
    Sav2_Bag_copy(bag, trial);
    int delivery = 0;
    if (Bag_TakeItem(trial, item, 1, HEAPID_WORLD)) {
        delivery = GiveMonWithStorage(HEAPID_WORLD, save, sFossilSpecies[item - ITEM_ROOT_FOSSIL],
                                      20, ITEM_POKE_BALL, 0);
        if (delivery) {
            Sav2_Bag_copy(trial, bag);
            profile->money -= FOSSIL_RESTORATION_FEE;
        }
    }
    sys_FreeMemoryEz(trial);
    return delivery;
}

static void CheckApricornHarvest(FieldSystem *field)
{
    LocalMapObject **tree = FieldSysGetAttrAddr(field, SCRIPTENV_LAST_TALKED);
    u16 *result = GetVarPointer(field, 0x800C);
    // 0 = empty, 1 = ready, 2 = Bag full. The animation marks the tree picked.
    *result = 0;
    if (tree == NULL || !FieldSystem_ApricornTree_HasFruit(field, *tree))
        return;

    int colour = FieldSystem_ApricornTree_GetApricorn(field, *tree);
    u16 item = ITEM_RED_APRICORN + colour;
    if (colour == APRICORN_TYPE_PURPLE - 1)
        item = ITEM_PURPLE_APRICORN;
    else if (colour == APRICORN_TYPE_GREY - 1)
        item = ITEM_GREY_APRICORN;
    *GetVarPointer(field, 0x8004) = item;
    u16 quantity = 2 + gf_rand() % 2;
    *GetVarPointer(field, 0x8005) = quantity;
    *result = Bag_HasSpaceForItem(Sav2_Bag_get(field->savedata), item, quantity, HEAPID_WORLD) ? 1 : 2;
}

BOOL Script_RunNewCmd(SCRIPTCONTEXT *ctx)
{
    u8 sw = ScriptReadByte(ctx);
    u16 UNUSED arg0 = ScriptReadHalfword(ctx);

    if (sw >= SCRIPT_NEW_CMD_GYM_POKEMON_HINT && sw <= SCRIPT_NEW_CMD_BLAINE_POKEMON_HINT) {
        u16 choice = VarGet(ctx->fsys, arg0);
        BOOL owned;
        const struct EncounterOverlayApi *api = EncounterOverlay_Open(&owned);
        if (api == NULL) {
            SetScriptVar(0x800C, 0);
        } else {
            api->runGymHint(sw, choice);
            EncounterOverlay_Close(owned);
        }
        return FALSE;
    }

    switch (sw) {
    case SCRIPT_NEW_CMD_BUY_COINS:
    case SCRIPT_NEW_CMD_SELL_COINS: {
        void *save = ctx->fsys->savedata;
        struct PlayerProfile *profile = Sav2_PlayerData_GetProfileAddr(save);
        u16 *coins = Save_PlayerData_GetCoinsAddr(save);
        BOOL buy = sw == SCRIPT_NEW_CMD_BUY_COINS;
        u32 amount = arg0 * (buy ? 20u : 10u);
        // 0 = insufficient funds, 2 = destination full, 1 = exchanged.
        if ((arg0 != 50 && arg0 != 500) || (buy ? profile->money < amount : *coins < arg0)) {
            SetScriptVar(0x800C, 0);
        } else if (buy ? *coins > 50000u - arg0 : profile->money > 999999u - amount) {
            SetScriptVar(0x800C, 2);
        } else {
            if (buy) {
                profile->money -= amount;
                *coins += arg0;
            } else {
                *coins -= arg0;
                profile->money += amount;
            }
            SetScriptVar(0x800C, 1);
        }
        break;
    }
    case SCRIPT_NEW_CMD_GAME_CORNER_PRIZE:
        // Both clerks store the confirmed species in 0x4002.
        SetScriptVar(0x800C, GiveMonWithStorage(HEAPID_WORLD, ctx->fsys->savedata,
                                              VarGet(ctx->fsys, 0x4002), arg0, ITEM_POKE_BALL, 0));
        break;
    case SCRIPT_NEW_CMD_GIFT_EEVEE:
        // 0 = no room, 1 = party, 2 = PC.
        SetScriptVar(0x800C, GiveMonWithStorage(HEAPID_WORLD, ctx->fsys->savedata,
                                              SPECIES_EEVEE, arg0, ITEM_POKE_BALL, 0));
        break;
    case SCRIPT_NEW_CMD_IS_NIGHT:
        SetScriptVar(0x800C, IsNighttime());
        break;
    case SCRIPT_NEW_CMD_DAYCARE_PC:
        return DaycarePC_HandleScript(ctx, arg0);
#ifdef ALLOW_SAVE_CHANGES
    case SCRIPT_NEW_CMD_EV_CAMP:
        return EVCamp_RunCommand(ctx, arg0);
    case SCRIPT_NEW_CMD_DAYCARE_EGG_PICKUP: {
        void *save = ctx->fsys->savedata;
        if (arg0 == 2) {
            DaycareBreeding_DeclineAll(save);
            SetScriptVar(0x800C, 0);
        } else {
            u16 result = arg0 == 0 ? DaycareBreeding_GetPendingEggCount(save) : DaycareBreeding_CollectAll(save);
            SetScriptVar(0x800C, result);
        }
        break;
    }
#endif
    case SCRIPT_NEW_CMD_DAYCARE_NAMES: {
        Daycare *daycare = Save_Daycare_Get(ctx->fsys->savedata);
        MessageFormat **format = GetEvScriptWorkMemberAdrs(ctx->fsys, SCRIPTENV_MSGFMT);
        for (int i = 0; i < 2; i++) {
            struct BoxPokemon *mon = &daycare->mons[i].mon;
            if (GetBoxMonData(mon, MON_DATA_SPECIES, NULL) != SPECIES_NONE) {
                BufferBoxMonNickname(*format, arg0++, mon);
            }
        }
        break;
    }
    case SCRIPT_NEW_CMD_DAYCARE_DEPOSIT_MESSAGE: {
        Daycare *daycare = Save_Daycare_Get(ctx->fsys->savedata);
        struct BoxPokemon *mon = &daycare->mons[1].mon;
        if (GetBoxMonData(mon, MON_DATA_SPECIES, NULL) == SPECIES_NONE) {
            mon = &daycare->mons[0].mon;
        }
        SetScriptVar(0x8002, DaycareTraining_IsPerfect(mon) ? 51 : arg0);
        break;
    }
    case SCRIPT_NEW_CMD_FIND_FIELD_MOVE_USER:
        // The move index takes the final byte of the replaced CheckMoveInParty.
        SetScriptVar(0x800C, FindCollectionMoveUser(ctx->fsys->savedata,
                     arg0 | ((u16)ScriptReadByte(ctx) << 8)));
        break;
    case SCRIPT_NEW_CMD_BUFFER_FIELD_MOVE_USER: {
        struct BoxPokemon *mon = GetFieldMoveUser(ctx->fsys->savedata, VarGet(ctx->fsys, arg0));
        MessageFormat **format = GetEvScriptWorkMemberAdrs(ctx->fsys, SCRIPTENV_MSGFMT);
        if (mon)
            BufferBoxMonNickname(*format, 0, mon);
        break;
    }
    case SCRIPT_NEW_CMD_PLAY_FIELD_MOVE_ANIMATION:
        return PlayFieldMoveAnimation(ctx, VarGet(ctx->fsys, arg0));
    case SCRIPT_NEW_CMD_CAVE_FLASH_WARP:
        FieldWarp_Script(ctx->taskman, VarGet(ctx->fsys, 0x8000),
                         VarGet(ctx->fsys, 0x8001), 0, 0, VarGet(ctx->fsys, 0x8002));
        return TRUE;
    case SCRIPT_NEW_CMD_RESEARCH_PROGRESS:
        ReadResearchProgress(ctx->fsys->savedata);
        break;
    case SCRIPT_NEW_CMD_RESEARCH_REWARDS: {
        struct ResearchRewardReceipt receipt;
        u16 result = ResearchReward_Redeem(ctx->fsys->savedata, VarGet(ctx->fsys, arg0), &receipt);
        if (result == REWARD_GIVEN || result == REWARD_SENT_TO_PC) {
            for (u16 i = 0; i < receipt.count; i++) {
                SetScriptVar(0x8000 + 2 * i, receipt.items[i].id);
                SetScriptVar(0x8001 + 2 * i, receipt.items[i].quantity);
            }
            SetScriptVar(0x800A, receipt.count);
            SetScriptVar(0x800B, receipt.kind);
        }
        SetScriptVar(0x800C, result);
        break;
    }
    case SCRIPT_NEW_CMD_RESEARCH_AVAILABLE:
        SetScriptVar(0x800C, ResearchReward_IsAvailable(ctx->fsys->savedata, arg0));
        break;
    case SCRIPT_NEW_CMD_RESEARCH_ADVICE:
        ReadResearchAdvice(ctx->fsys->savedata);
        break;
    case SCRIPT_NEW_CMD_FOSSIL_RESTORATION: {
        void *save = ctx->fsys->savedata;
        if (arg0 != 0) {
            SetScriptVar(0x800C, RestoreFossil(save, VarGet(ctx->fsys, arg0)));
            break;
        }
        BAG_DATA *bag = Sav2_Bag_get(save);
        u16 count = 0;
        u16 found = ITEM_NONE;
        for (u16 item = ITEM_ROOT_FOSSIL; item <= ITEM_SKULL_FOSSIL; item++) {
            if (Bag_HasItem(bag, item, 1, HEAPID_WORLD)) {
                found = item;
                count++;
            }
        }
        SetScriptVar(0x8000, found);
        SetScriptVar(0x800C, count);
        break;
    }
    case SCRIPT_NEW_CMD_UNOWN_RESEARCH: {
        void *save = ctx->fsys->savedata;
        u8 count = Pokedex_CountCaughtUnown(SaveData_GetDexPtr(save));
        SetScriptVar(0x800C, arg0 == 0 ? count : 0);
        break;
    }
    case SCRIPT_NEW_CMD_APRICORN_TREE:
        CheckApricornHarvest(ctx->fsys);
        break;
    case SCRIPT_NEW_CMD_FIELD_PICKUP:
        FieldPickup_Run(ctx, arg0);
        break;
    case SCRIPT_NEW_CMD_CENTER_REST:
#ifdef IMPLEMENT_ACCELERATED_GAME_CLOCK
        SetScriptVar(0x800C, GameClock_RestUntilHour(GetScriptVar(arg0)));
#else
        SetScriptVar(0x800C, FALSE);
#endif
        break;
    case SCRIPT_NEW_CMD_ABRA_TRAVEL:
        return AbraTravel_Command(ctx, arg0);
    case SCRIPT_NEW_CMD_APRICORN_CRAFT: {
        u16 total, feeHundreds;
        u16 status = ApricornCraft_Run(ctx->fsys->savedata, arg0 != 0, &total, &feeHundreds);
        SetScriptVar(0x8000, total);
        SetScriptVar(0x8001, feeHundreds);
        SetScriptVar(0x800C, status);
        break;
    }
    case SCRIPT_NEW_CMD_REPEL_USE:;
#ifdef IMPLEMENT_REUSABLE_REPELS
        u16 most_recent_repel = Repel_GetMostRecent();
        SetScriptVar(arg0, most_recent_repel);
        Repel_Use(most_recent_repel, HEAPID_MAIN_HEAP);
#endif
        break;

    case SCRIPT_NEW_CMD_FISHING_ROD_COUNT:
        SetScriptVar(arg0, CountCaughtWaterTypeFamilies(ctx->fsys->savedata));
        break;

    case SCRIPT_NEW_CMD_FISHING_ROD_REMAINING:
        SetScriptVar(arg0, FishingRod_RemainingForNextTier(ctx->fsys->savedata));
        break;

    case SCRIPT_NEW_CMD_GIVE_JOHTO_BADGE: {
        u16 badgeId = arg0;
        struct PlayerProfile *profile = Sav2_PlayerData_GetProfileAddr(ctx->fsys->savedata);

        if (badgeId < 8) {
            profile->johtoBadges |= (u8)(1u << badgeId);
        } else if (badgeId < 16) {
            profile->kantoBadges |= (u8)(1u << (badgeId - 8));
        }
        break;
    }

#ifdef IMPLEMENT_ECOLOGY_GENERATION
    case SCRIPT_NEW_CMD_ECOLOGY_GENERATE:
        EcologyRunNewGameGeneration(ctx->fsys->savedata);
        break;
#endif

    default:
        break;
    }

    return FALSE;
}

#ifdef EXPAND_ROAMERS
BOOL LONG_CALL ScrCmd_CreateRoamer(SCRIPTCONTEXT *ctx)
{
    u8 roamerNo = ScriptReadByte(ctx);
    Save_CreateRoamerByID(ctx->fsys->savedata, roamerNo);
    return FALSE;
}
#endif // EXPAND_ROAMERS
