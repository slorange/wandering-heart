#include "config.h"
#include "debug.h"
#include "constants/ability.h"
#include "constants/battle_message_constants.h"
#include "constants/hold_item_effects.h"
#include "constants/item.h"
#include "constants/species.h"
#include "battle.h"
#include "battle_worker_overlays.h"
#include "field_pickups.h"
#include "pokemon.h"
#include "save.h"

static BOOL CanReceiveBattleRewards(struct PartyPokemon *pp)
{
    return pp != NULL
        && GetMonData(pp, MON_DATA_SPECIES, NULL) != SPECIES_NONE
        && !GetMonData(pp, MON_DATA_IS_EGG, NULL)
        && GetMonData(pp, MON_DATA_HP, NULL) != 0;
}

#ifdef FULL_PARTY_EXP_SHARE
static void FullPartyExpShareMarkEligible(struct BattleStruct *sp, void *bw, int client_no, int exp_client_no, struct Party *party)
{
    int i;

    for (i = 0; i < party->count; i++) {
        struct PartyPokemon *pploop = BattleWorkPokemonParamGet(bw, exp_client_no, i);

        if (CanReceiveBattleRewards(pploop)) {
            sp->obtained_exp_right_flag[client_no] |= No2Bit(i);
        } else {
            sp->obtained_exp_right_flag[client_no] &= ~No2Bit(i);
        }
    }
}

static void FullPartyExpShareAssignExp(struct BattleStruct *sp, u32 totalexp)
{
    sp->obtained_exp = totalexp;
    if (sp->obtained_exp == 0) {
        sp->obtained_exp = 1;
    }
    sp->exp_share_obtained_exp = 0;
}
#endif // FULL_PARTY_EXP_SHARE

// Living party members earn the KO's EVs even when the level cap blocks EXP.
// The vanilla grant inside Task_DistributeExp is nop'd (bytereplacement @ 0x02245B3A).
static void GivePartyEffortValuesForFaint(struct EXP_CALCULATOR *expcalc, int exp_client_no)
{
    struct BattleStruct *sp = expcalc->sp;
    struct Party *party = BattleWorkPokePartyGet(expcalc->bw, exp_client_no);
    int count = BattleWorkPokeCountGet(expcalc->bw, exp_client_no);
    int i;

    for (i = 0; i < count; i++) {
        struct PartyPokemon *mon = BattleWorkPokemonParamGet(expcalc->bw, exp_client_no, i);

        if (!CanReceiveBattleRewards(mon)) {
            continue;
        }
        DistributeEffortValues(party,
            (u32)i,
            sp->battlemon[sp->fainting_client].species,
            sp->battlemon[sp->fainting_client].form_no);
    }
}

#ifdef IMPLEMENT_CAPTURE_EXPERIENCE
static void SelectCaptureExperienceRecipient(struct EXP_CALCULATOR *expcalc, struct BattleExperienceState *state)
{
    int sel_mons_no;
#ifndef FULL_PARTY_EXP_SHARE
    int item, eqp;
#endif
    struct PartyPokemon *pp;

    // grab the pokémon that is actually gaining the experience, factor in experience share here because i don't want to expose the whole main task
    for (sel_mons_no = 0; sel_mons_no < BattleWorkPokeCountGet(expcalc->bw, 0); sel_mons_no++) {
        if (!(state->trackPartyExperience & No2Bit(sel_mons_no))) // if party index has not already been looped over
        {
            pp = BattleWorkPokemonParamGet(expcalc->bw, 0, sel_mons_no);
            if (pp == NULL) {
                expcalc->work[6] = BattleWorkPokeCountGet(expcalc->bw, 0);
                break;
            }
#ifndef FULL_PARTY_EXP_SHARE
            item = GetMonData(pp, MON_DATA_HELD_ITEM, NULL);
            eqp = GetItemData(item, ITEM_PARAM_HOLD_EFFECT, 5);
#endif

#ifdef FULL_PARTY_EXP_SHARE
            if (CanReceiveBattleRewards(pp)) {
                expcalc->work[6] = sel_mons_no;
                state->trackPartyExperience |= No2Bit(sel_mons_no);
                break;
            }
#else
            if (CanReceiveBattleRewards(pp) && ((eqp == HOLD_EFFECT_EXP_SHARE)
                || (expcalc->sp->obtained_exp_right_flag[(expcalc->sp->fainting_client >> 1) & 1] & No2Bit(sel_mons_no)))) {
                expcalc->work[6] = sel_mons_no;
                state->trackPartyExperience |= No2Bit(sel_mons_no);
                break;
            }
#endif
        }
    }
    if (sel_mons_no >= BattleWorkPokeCountGet(expcalc->bw, 0)) { // invalid party index will end the task
        expcalc->work[6] = sel_mons_no;
    }
}
#endif

static void PrepareExperience(struct EXP_CALCULATOR *expcalc, struct BattleExperienceState *state, u8 *evsGiven, BOOL capture)
{
    int sel_mons_no = 0;
    int client_no;
#ifndef FULL_PARTY_EXP_SHARE
    int item;
    int eqp;
#endif
    struct PartyPokemon *pp = NULL;
    int exp_client_no = 0;
    struct BattleStruct *sp = expcalc->sp;

#ifdef IMPLEMENT_CAPTURE_EXPERIENCE
    if (capture && expcalc->seq_no == 0) {
        SelectCaptureExperienceRecipient(expcalc, state);
    }
#else
    (void)capture;
#endif

    client_no = (sp->fainting_client >> 1) & 1;

    if (expcalc->seq_no < 37) {
        // grab the pokémon that is actually gaining the experience
        for (sel_mons_no = expcalc->work[6]; sel_mons_no < BattleWorkPokeCountGet(expcalc->bw, exp_client_no); sel_mons_no++) {
            pp = BattleWorkPokemonParamGet(expcalc->bw, exp_client_no, sel_mons_no);
            if (pp == NULL) {
                return;
            }
#ifdef FULL_PARTY_EXP_SHARE
            if (CanReceiveBattleRewards(pp)) {
                break;
            }
#else
            item = GetMonData(pp, MON_DATA_HELD_ITEM, NULL);
            eqp = GetItemData(item, ITEM_PARAM_HOLD_EFFECT, 5);

            if (CanReceiveBattleRewards(pp)
                && ((eqp == HOLD_EFFECT_EXP_SHARE) || (sp->obtained_exp_right_flag[client_no] & No2Bit(sel_mons_no)))) {
                break;
            }
#endif
        }
    }

#if EXPERIENCE_FORMULA_GEN == 5 || EXPERIENCE_FORMULA_GEN > 6 // scaled exp rate
    struct Party *party = BattleWorkPokePartyGet(expcalc->bw, 0);
    // u32 mons_getting_exp_from_item = 0;
    // u32 mons_getting_exp = 0;
    u32 totalexp = 0;

    // count how many pokémon are getting experience
    if (!expcalc->work[6]) {
        state->monCount = 0;
        state->monCountFromItem = 0;
#ifdef FULL_PARTY_EXP_SHARE
        FullPartyExpShareMarkEligible(sp, expcalc->bw, client_no, exp_client_no, party);
#endif
        for (int i = 0; i < party->count; i++) {
            struct PartyPokemon *pploop = BattleWorkPokemonParamGet(expcalc->bw, exp_client_no, i);
            if (CanReceiveBattleRewards(pploop)) {
#ifdef FULL_PARTY_EXP_SHARE
                state->monCount++;
#else
                if (sp->obtained_exp_right_flag[client_no /*(sp->fainting_client >> 1) & 1*/] & No2Bit(i)) {
                    state->monCount++;
                }

                item = GetMonData(pploop, MON_DATA_HELD_ITEM, NULL);
                eqp = BattleItemDataGet(sp, item, 1);

                if (eqp == HOLD_EFFECT_EXP_SHARE) {
                    state->monCountFromItem++;
                }
#endif
            }
        }
    }

    if (expcalc->seq_no < 37) // either this or switch to below.  this prevents NULL access though (ideally)
    {
        if (sel_mons_no < BattleWorkPokeCountGet(expcalc->bw, exp_client_no)) {
            // actually calculate the experience
            u32 Lp = GetMonData(pp, MON_DATA_LEVEL, NULL); // this should contain the level of the person getting experience
            u32 level = sp->battlemon[sp->fainting_client].level; // need to calculate exp individually for each mon it seems

            u32 base = GetSpeciesBaseExp(sp->battlemon[sp->fainting_client].species, sp->battlemon[sp->fainting_client].form_no); // base experience
            totalexp = (base * level) / 5;

            u32 top = (2 * level + 10) * (2 * level + 10) * sqrt(2 * level + 10);
            u32 bottom = (level + Lp + 10) * (level + Lp + 10) * sqrt(level + Lp + 10);

            u32 result = top * totalexp;
            // top is at minimum 3 (beat a level 3 mon), don't need to worry about it being 0
            if (/*top != 0 && */ (result / top) != totalexp) {
                // the only way that this is possible is if an overflow happened--the top value is going to be really high, so we correct the top to prevent overflow
                // debug_printf("[Task_DistributeExp_Extend] Overflow detected...  result = %d\n", result);
                // so basically the real bL*5 * top = (-1u) + (result + 1)
                // max bL*5 * top = 7840980000 (level 1 manages to beat level 100 blissey)
                // loops around to 3546012704
                // so now we just need to add the results divided by bottom (and add another 1 to correct for what i'm looking at)
                totalexp = result + 1;
                totalexp = (totalexp / bottom) + (-1u / bottom) + 1;
            } else {
                totalexp *= top;
                totalexp /= bottom;
            }

            // debug_printf("[Task_DistributeExp_Extend] L = %d, Lp = %d, b = %d, top = %d, bottom = %d, exp = %d\n", level, Lp, base, top, bottom, totalexp);

#ifdef FULL_PARTY_EXP_SHARE
            FullPartyExpShareAssignExp(sp, totalexp);
#else
            if (state->monCountFromItem) {
                sp->obtained_exp = (totalexp / 2) / state->monCount;
                if (sp->obtained_exp == 0) {
                    sp->obtained_exp = 1;
                }
                sp->exp_share_obtained_exp = (totalexp / 2) / state->monCountFromItem;
                if (sp->exp_share_obtained_exp == 0) {
                    sp->exp_share_obtained_exp = 1;
                }
            } else {
                sp->obtained_exp = totalexp / state->monCount;
                if (sp->obtained_exp == 0) {
                    sp->obtained_exp = 1;
                }
                sp->exp_share_obtained_exp = 0;
            }
#endif
        }
    }

#ifdef DEBUG_PRINT_EXPERIENCE_VALUES
    u8 buf[128];
    sprintf(buf, "[Task_DistributeExp_Extend] Scaled Rate - experience = %d, Lp = %d", sp->obtained_exp, Lp);
    debugsyscall(buf);
    sprintf(buf, ", level = %d, totalexp = %d, ", level, totalexp);
    debugsyscall(buf);
    sprintf(buf, "top = %d, bottom = %d\n", top, bottom);
    debugsyscall(buf);
#endif

#else // EXPERIENCE_FORMULA_GEN < 5 || EXPERIENCE_FORMULA_GEN == 6 // flat exp rate needs to be calculated
    if (expcalc->seq_no < 37) // prevents NULL access
    {
        u32 totalexp;
        struct Party *party = BattleWorkPokePartyGet(expcalc->bw, 0);

        // count how many pokémon are getting experience
        if (!expcalc->work[6]) {
            state->monCount = 0;
            state->monCountFromItem = 0;
#ifdef FULL_PARTY_EXP_SHARE
            FullPartyExpShareMarkEligible(sp, expcalc->bw, client_no, exp_client_no, party);
#endif
            for (int i = 0; i < party->count; i++) {
                struct PartyPokemon *pploop = BattleWorkPokemonParamGet(expcalc->bw, exp_client_no, i);
                if (CanReceiveBattleRewards(pploop)) {
#ifdef FULL_PARTY_EXP_SHARE
                    state->monCount++;
#else
                    if (sp->obtained_exp_right_flag[client_no /*(sp->fainting_client >> 1) & 1*/] & No2Bit(i)) {
                        state->monCount++;
                    }

                    item = GetMonData(pploop, MON_DATA_HELD_ITEM, NULL);
                    eqp = BattleItemDataGet(sp, item, 1);

                    if (eqp == HOLD_EFFECT_EXP_SHARE) {
                        state->monCountFromItem++;
                    }
#endif
                }
            }
        }
        // multiply by 255/390 (map audino to 255) to not get massively inflated experience rates
        totalexp = 255 * GetSpeciesBaseExp(sp->battlemon[sp->fainting_client].species, sp->battlemon[sp->fainting_client].form_no) / 390; // PokePersonalParaGet(sp->battlemon[sp->fainting_client].species, PERSONAL_EXP_YIELD);
        totalexp = (totalexp * sp->battlemon[sp->fainting_client].level) / 7;
#ifdef FULL_PARTY_EXP_SHARE
        FullPartyExpShareAssignExp(sp, totalexp);
#else
        if (state->monCountFromItem) {
            sp->obtained_exp = (totalexp / 2) / state->monCount;
            if (sp->obtained_exp == 0) {
                sp->obtained_exp = 1;
            }
            sp->exp_share_obtained_exp = (totalexp / 2) / state->monCountFromItem;
            if (sp->exp_share_obtained_exp == 0) {
                sp->exp_share_obtained_exp = 1;
            }
        } else {
            sp->obtained_exp = totalexp / state->monCount;
            if (sp->obtained_exp == 0) {
                sp->obtained_exp = 1;
            }
            sp->exp_share_obtained_exp = 0;
        }
#endif
    }

#ifdef DEBUG_PRINT_EXPERIENCE_VALUES
    u8 buf[128];
    sprintf(buf, "[Task_DistributeExp_Extend] Flat Rate - experience = %d", sp->obtained_exp);
#endif

#endif

    // Once per faint (or capture-exp task). seq_no returns to 0 for every party
    // slot, so the flag blocks a second payout; state 38 is the task's done step.
    // A new KO always restarts at slot 0, which clears a flag left by an aborted task.
    if (expcalc->seq_no == 0 && expcalc->work[6] == 0) {
        *evsGiven = 0;
    }
    if (expcalc->seq_no == 0 && !*evsGiven) {
        GivePartyEffortValuesForFaint(expcalc, exp_client_no);
        *evsGiven = 1;
    }
}

extern const u8 sHoneyGatherChanceTable[10];

// Return the actual credited amount for the victory message.
static u32 AwardGameCornerCoins(struct BattleSystem *bw, struct BattleStruct *sp)
{
    if (bw->battleType & (BATTLE_TYPE_NO_EXPERIENCE | BATTLE_TYPE_TUTORIAL)) {
        return 0;
    }

    // Pay Day accumulates 5 yen per level. Convert at 20 yen per Coin,
    // with a 50% boost and a further doubling for Amulet Coin.
    u32 coins = sp->koban_counter * 3 / (sp->amuletCoinActive ? 20 : 40);
    if (sp->koban_counter && !coins) {
        coins = 1;
    }
    if (sp->amuletCoinActive && (bw->battleType & BATTLE_TYPE_TRAINER)) {
        coins += sp->trainerPrizeMoney / 50; // 40% of prize / 20 yen
    }
    if (!coins) {
        return 0;
    }

    u16 *balance = Save_PlayerData_GetCoinsAddr(SaveBlock2_get());
    if (*balance >= 50000) {
        return 0;
    }
    if (coins > 50000u - *balance) {
        coins = 50000u - *balance;
    }
    // Credit Amulet Coin in the message only for extra Coins actually received.
    u32 payDayOnly = sp->koban_counter * 3 / 40;
    if (sp->koban_counter && !payDayOnly) {
        payDayOnly = 1;
    }
    sp->temp_work = coins > payDayOnly;
    *balance += coins;
    return coins;
}

static BOOL GenerateEndOfBattleItem(struct BattleSystem *bw, struct BattleStruct *sp)
{
    int i, j, k;
    u16 species, item;
    u8 ability, lvl;
    struct PartyPokemon *mon;
    u32 quantityPickedUp = 0, partyIndex = 0, itemPickedUp = ITEM_NONE;

    IncrementBattleScriptPtr(sp, 1);
    sp->koban_counter = AwardGameCornerCoins(bw, sp);

    for (i = 0; i < Battle_GetClientPartySize(bw, 0); i++) {
        mon = Battle_GetClientPartyMon(bw, 0, i);
        species = GetMonData(mon, MON_DATA_SPECIES_OR_EGG, 0);
        item = GetMonData(mon, MON_DATA_HELD_ITEM, 0);
        ability = GetMonData(mon, MON_DATA_ABILITY, 0);
        if (ability == ABILITY_PICKUP
            && species != SPECIES_NONE
            && species != SPECIES_EGG
            && item == ITEM_NONE
            && (BattleRand(bw) % 10) == 0) {
            lvl = GetMonData(mon, MON_DATA_LEVEL, 0);
            u32 seed = (u32)BattleRand(bw) << 16;
            seed |= BattleRand(bw);
            item = PickupAbility_Roll(lvl, seed);
            SetMonData(mon, MON_DATA_HELD_ITEM, &item);
            quantityPickedUp++;
            partyIndex = i;
            itemPickedUp = item;
        }
        if (ability == ABILITY_HONEY_GATHER
            && species != SPECIES_NONE
            && species != SPECIES_EGG
            && item == ITEM_NONE) {
            j = 0;
            k = 10;
            lvl = GetMonData(mon, MON_DATA_LEVEL, NULL);
            while (lvl > k) {
                j++;
                k += 10;
            }

            GF_ASSERT(j < 10);

            if ((BattleRand(bw) % 100) < sHoneyGatherChanceTable[j]) {
                item = ITEM_HONEY;
                SetMonData(mon, MON_DATA_HELD_ITEM, &item);
                quantityPickedUp++;
                partyIndex = i;
                itemPickedUp = ITEM_HONEY;
            }
        }
    }

    sp->calc_work = quantityPickedUp;

    if (quantityPickedUp > 1) {
        sp->mp.id = BATTLE_MSG_GENERIC_PICKED_UP_ITEM;
        sp->mp.tag = TAG_NONE;
    } else if (quantityPickedUp > 0) // aka == 1
    {
        sp->mp.id = BATTLE_MSG_PICKED_UP_ITEM;
        sp->mp.tag = TAG_NICKNAME_ITEM;
        sp->mp.param[0] = (partyIndex << 8) | 0;
        sp->mp.param[1] = itemPickedUp;
    }

    return FALSE;
}

const struct BattleRewardsApi gBattleRewardsApi __attribute__((section(".battle_worker_api"))) = {
    .prepareExperience = PrepareExperience,
    .generateEndOfBattleItem = GenerateEndOfBattleItem,
};
