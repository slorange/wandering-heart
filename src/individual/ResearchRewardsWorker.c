#include "bag.h"
#include "constants/file.h"
#include "constants/save_arrays.h"
#include "constants/species.h"
#include "pokemon.h"
#include "pokemon_storage_system.h"
#include "research_rewards.h"
#include "save.h"

enum RewardKind { REWARD_MON, REWARD_EGG, REWARD_ITEM, REWARD_BUNDLE };
enum Bundle { BUNDLE_APRICORN, BUNDLE_EVOLUTION, BUNDLE_MINT };

struct ResearchReward {
    u16 value;
    u8 tier;
    u8 kind;
    u8 limit;
    u8 claimSlot;
    u8 quantity;
};

#define MON(species, tier) { SPECIES_##species, tier, REWARD_MON, 0, 0, 0 }
#define EGG(species, tier, slot) { SPECIES_##species, tier, REWARD_EGG, 1, slot, 0 }
#define ITEM(item, tier, limit, slot, qty) { ITEM_##item, tier, REWARD_ITEM, limit, slot, qty }
#define BUNDLE(bundle, tier, limit, slot) { BUNDLE_##bundle, tier, REWARD_BUNDLE, limit, slot, 0 }

// IDs start at 1, matching the field menu. Claim slots are persistent.
static const struct ResearchReward sRewards[] = {
    MON(KECLEON, 1),
    MON(DELIBIRD, 1),
    MON(SPINDA, 1),
    MON(CHATOT, 1),
    BUNDLE(APRICORN, 1, 3, 0),
    ITEM(RARE_CANDY, 1, 3, 16, 5),
    BUNDLE(EVOLUTION, 1, 2, 1),
    MON(BULBASAUR, 2),
    MON(CHARMANDER, 2),
    MON(SQUIRTLE, 2),
    MON(CHIKORITA, 2),
    MON(CYNDAQUIL, 2),
    MON(TOTODILE, 2),
    MON(TREECKO, 2),
    MON(TORCHIC, 2),
    MON(MUDKIP, 2),
    MON(TURTWIG, 2),
    MON(CHIMCHAR, 2),
    MON(PIPLUP, 2),
    BUNDLE(EVOLUTION, 2, 1, 2),
    ITEM(BOTTLE_CAP, 2, 1, 3, 3),
    EGG(TOGEPI, 3, 4),
    EGG(WYNAUT, 3, 5),
    EGG(RIOLU, 3, 6),
    MON(LAPRAS, 3),
    EGG(MUNCHLAX, 3, 7),
    MON(SPIRITOMB, 3),
    BUNDLE(EVOLUTION, 3, 1, 8),
    ITEM(BOTTLE_CAP, 3, 1, 9, 3),
    BUNDLE(MINT, 3, 1, 10),
    ITEM(ABILITY_CAPSULE, 3, 1, 11, 1),
    ITEM(ABILITY_PATCH, 4, 3, 12, 1),
    ITEM(GOLD_BOTTLE_CAP, 4, 3, 13, 1),
    BUNDLE(MINT, 4, 3, 14),
};

#define VAR_RESEARCH_CLAIMS_FIRST 0x416C
#define CANDY_CLAIM_SLOT 16
#define REWARD_LEVEL 10

static const u16 sEvolutionBundlePool[] = {
    ITEM_FIRE_STONE, ITEM_WATER_STONE, ITEM_LEAF_STONE, ITEM_THUNDER_STONE,
    ITEM_FIRE_STONE, ITEM_WATER_STONE, ITEM_LEAF_STONE, ITEM_THUNDER_STONE,
    ITEM_SUN_STONE, ITEM_MOON_STONE, ITEM_SHINY_STONE, ITEM_DUSK_STONE,
    ITEM_DAWN_STONE, ITEM_ICE_STONE, ITEM_OVAL_STONE, ITEM_KINGS_ROCK,
    ITEM_METAL_COAT, ITEM_DRAGON_SCALE, ITEM_UP_GRADE, ITEM_DUBIOUS_DISC,
    ITEM_PROTECTOR, ITEM_ELECTIRIZER, ITEM_MAGMARIZER, ITEM_REAPER_CLOTH,
    ITEM_RAZOR_CLAW, ITEM_RAZOR_FANG, ITEM_DEEP_SEA_TOOTH, ITEM_DEEP_SEA_SCALE,
    ITEM_BLACK_AUGURITE, ITEM_PEAT_BLOCK, ITEM_LINKING_CORD, ITEM_PRISM_SCALE,
};

static u16 ReadClaimCount(SCRIPT_STATE *state, const struct ResearchReward *reward)
{
    u8 slot = reward->claimSlot;
    if (slot == CANDY_CLAIM_SLOT)
        return GetScriptVarPassSave(state, VAR_RESEARCH_CANDY_CLAIMS);
    return (GetScriptVarPassSave(state, VAR_RESEARCH_CLAIMS_FIRST + slot / 8)
            >> (2 * (slot % 8))) & 3;
}

static void RecordClaim(SCRIPT_STATE *state, const struct ResearchReward *reward)
{
    u8 slot = reward->claimSlot;
    u16 count = ReadClaimCount(state, reward) + 1;
    if (slot == CANDY_CLAIM_SLOT) {
        SetScriptVarPassSave(state, VAR_RESEARCH_CANDY_CLAIMS, count);
    } else {
        u16 var = VAR_RESEARCH_CLAIMS_FIRST + slot / 8;
        u16 shift = 2 * (slot % 8);
        u16 claims = GetScriptVarPassSave(state, var);
        SetScriptVarPassSave(state, var, (claims & ~(3u << shift)) | (count << shift));
    }
}

static BOOL RewardAvailable(void *save, SCRIPT_STATE *state, const struct ResearchReward *reward)
{
    if ((reward->kind == REWARD_MON || reward->kind == REWARD_EGG)
        && GetCaughtFlag(SaveData_GetDexPtr(save), reward->value))
        return FALSE;
    return reward->limit == 0 || ReadClaimCount(state, reward) < reward->limit;
}

static BOOL IsResearchRewardAvailable(void *save, u16 id)
{
    return id >= 1 && id <= NELEMS(sRewards)
        && RewardAvailable(save, SavArray_Flags_get(save), &sRewards[id - 1]);
}

static BOOL AddRewardItem(BAG_DATA *bag, struct ResearchRewardReceipt *receipt, u16 item, u16 quantity)
{
    if (!Bag_AddItem(bag, item, quantity, HEAPID_WORLD))
        return FALSE;
    for (u16 i = 0; i < receipt->count; i++) {
        if (receipt->items[i].id == item) {
            receipt->items[i].quantity += quantity;
            return TRUE;
        }
    }
    receipt->items[receipt->count].id = item;
    receipt->items[receipt->count++].quantity = quantity;
    return TRUE;
}

static BOOL AddUniqueItems(BAG_DATA *bag, struct ResearchRewardReceipt *receipt,
                           u16 *items, u16 count, u16 draws, u16 quantity)
{
    for (u16 i = 0; i < draws; i++) {
        u16 index = gf_rand() % count;
        u16 item = items[index];
        items[index] = items[--count];
        if (!AddRewardItem(bag, receipt, item, quantity))
            return FALSE;
    }
    return TRUE;
}

static BOOL AddBundle(BAG_DATA *bag, struct ResearchRewardReceipt *receipt, u16 bundle)
{
    if (bundle == BUNDLE_APRICORN) {
        u16 colors[] = {
            ITEM_RED_APRICORN, ITEM_YELLOW_APRICORN, ITEM_BLUE_APRICORN,
            ITEM_GREEN_APRICORN, ITEM_PINK_APRICORN, ITEM_BLACK_APRICORN,
            ITEM_PURPLE_APRICORN, ITEM_GREY_APRICORN,
        };
        return AddUniqueItems(bag, receipt, colors, NELEMS(colors), 4, 5);
    }
    if (bundle == BUNDLE_EVOLUTION) {
        for (u16 i = 0; i < 4; i++) {
            u16 item = sEvolutionBundlePool[gf_rand() % NELEMS(sEvolutionBundlePool)];
            if (!AddRewardItem(bag, receipt, item, 1))
                return FALSE;
        }
        return TRUE;
    }

    if (!AddRewardItem(bag, receipt, ITEM_ADAMANT_MINT, 1)
        || !AddRewardItem(bag, receipt, ITEM_MODEST_MINT, 1))
        return FALSE;
    u16 mints[ITEM_SERIOUS_MINT - ITEM_LONELY_MINT - 1];
    u16 count = 0;
    for (u16 mint = ITEM_LONELY_MINT; mint <= ITEM_SERIOUS_MINT; mint++) {
        if (mint != ITEM_ADAMANT_MINT && mint != ITEM_MODEST_MINT)
            mints[count++] = mint;
    }
    return AddUniqueItems(bag, receipt, mints, count, 3, 1);
}

static u16 GiveResearchEgg(void *save, u16 species)
{
    struct Party *party = SaveData_GetPlayerPartyPtr(save);
    struct PartyPokemon *egg = AllocMonZeroed(HEAPID_WORLD);
    if (egg == NULL)
        return REWARD_RETRY;
    ZeroMonData(egg);
    SetEggStats(egg, species, 1, Sav2_PlayerData_GetProfileAddr(save), 3, sub_02017FE4(1, 13));
    ClearMonMoves(egg);
    InitBoxMonMoveset(&egg->box);
    u16 result = REWARD_STORAGE_FULL;
    if (party->count < party->maxPossibleCount && PokeParty_Add(party, egg)) {
        result = REWARD_GIVEN;
    } else if (PCStorage_PlaceMonInFirstEmptySlotInAnyBox(SaveArray_Get(save, SAVE_PC_STORAGE), &egg->box)) {
        result = REWARD_SENT_TO_PC;
    }
    sys_FreeMemoryEz(egg);
    return result;
}

static u16 DeliverReward(void *save, BAG_DATA *trial, const struct ResearchReward *reward,
                         struct ResearchRewardReceipt *receipt)
{
    switch (reward->kind) {
    case REWARD_ITEM:
        return AddRewardItem(trial, receipt, reward->value, reward->quantity)
            ? REWARD_GIVEN : REWARD_BAG_FULL;
    case REWARD_BUNDLE:
        return AddBundle(trial, receipt, reward->value) ? REWARD_GIVEN : REWARD_BAG_FULL;
    case REWARD_EGG:
        return GiveResearchEgg(save, reward->value);
    default: {
        int result = GiveMonWithStorage(HEAPID_WORLD, save, reward->value, REWARD_LEVEL, ITEM_POKE_BALL, 0);
        return result == 2 ? REWARD_SENT_TO_PC : result ? REWARD_GIVEN : REWARD_STORAGE_FULL;
    }
    }
}

static u16 RedeemResearchReward(void *save, u16 id, struct ResearchRewardReceipt *receipt)
{
    if (id == 0 || id > NELEMS(sRewards))
        return REWARD_UNAVAILABLE;
    const struct ResearchReward *reward = &sRewards[id - 1];
    SCRIPT_STATE *state = SavArray_Flags_get(save);
    BAG_DATA *bag = Sav2_Bag_get(save);
    u16 token = ITEM_RESEARCH_TOKEN_T1 + reward->tier - 1;
    if (!RewardAvailable(save, state, reward))
        return REWARD_UNAVAILABLE;
    if (!Bag_HasItem(bag, token, 1, HEAPID_WORLD))
        return REWARD_NO_TOKEN;

    BAG_DATA *trial = sys_AllocMemory(HEAPID_WORLD, sizeof(*trial));
    if (trial == NULL)
        return REWARD_RETRY;
    Sav2_Bag_copy(bag, trial);
    u16 result = REWARD_NO_TOKEN;
    if (Bag_TakeItem(trial, token, 1, HEAPID_WORLD)) {
        receipt->count = 0;
        receipt->kind = reward->kind;
        result = DeliverReward(save, trial, reward, receipt);
        if (result == REWARD_GIVEN || result == REWARD_SENT_TO_PC) {
            if (reward->kind == REWARD_MON || reward->kind == REWARD_EGG) {
                receipt->items[0].id = reward->value;
                receipt->items[0].quantity = 1;
                receipt->count = 1;
            }
            Sav2_Bag_copy(trial, bag);
            if (reward->limit)
                RecordClaim(state, reward);
        }
    }
    sys_FreeMemoryEz(trial);
    return result;
}

const struct ResearchRewardsApi gResearchRewardsApi __attribute__((section(".research_rewards_api"))) = {
    .isAvailable = IsResearchRewardAvailable,
    .redeem = RedeemResearchReward,
};
