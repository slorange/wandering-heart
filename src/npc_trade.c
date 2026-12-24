#include "../include/npc_trade.h"

#include "../include/constants/file.h"
#include "../include/constants/save_arrays.h"
#include "../include/overlay.h"
#include "../include/pokemon.h"
#include "../include/pokemon_storage_system.h"
#include "../include/save.h"
#include "../include/script.h"
#include "../include/types.h"

void LONG_CALL _CreateTradeMon(struct PartyPokemon *mon, struct NPCTrade *trade_dat, u32 level, u32 tradeno, u32 mapno, u32 met_level_strat, u32 heapId)
{
    u32 ovyId, offset;
    void (*internalFunc)(struct PartyPokemon *, struct NPCTrade *, u32, u32, u32, u32, u32);

    ovyId = OVERLAY_CREATETRADEMON;
    offset = 0x023C0400 | 1;

    HandleLoadOverlay(ovyId, 2);
    internalFunc = (void (*)(struct PartyPokemon *, struct NPCTrade *, u32, u32, u32, u32, u32))offset;
    internalFunc(mon, trade_dat, level, tradeno, mapno, met_level_strat, heapId);
    UnloadOverlayByID(ovyId);
}

// The two steps of the game's trade, wrapped for a Pokemon in the PC. Its party slot is not a real one.
void LONG_CALL NPCTrade_StartAnimation(FieldSystem *fsys, NPCTradeWork *work, int slot, void *anim, struct PartyPokemon *given, struct PartyPokemon *received);
void LONG_CALL NPCTrade_ReceiveMon(FieldSystem *fsys, NPCTradeWork *work, int slot);
void LONG_CALL UpdatePokedexWithReceivedSpecies(void *saveData, struct PartyPokemon *mon);
void LONG_CALL DaycarePC_CopyPokemonToBox(const struct PartyPokemon *mon, struct BoxPokemon *dest);

static BOOL IsFromPC(const NPCTradeWork *work)
{
    return work->tradeno == NPC_TRADE_LIVING_TRAINER && work->trade->boxMon;
}

void PCTrade_StartAnimation(FieldSystem *fsys, NPCTradeWork *work, int slot, void *anim, struct PartyPokemon *given, struct PartyPokemon *received)
{
    BOOL fromPC = IsFromPC(work);
    NPCTrade_StartAnimation(fsys, work, fromPC ? 0 : slot, anim, given, received);
    // The animation shows this copy, which is of the first party member until now.
    if (fromPC)
        CopyBoxPokemonToPokemon(work->trade->boxMon, given);
}

void PCTrade_ReceiveMon(FieldSystem *fsys, NPCTradeWork *work, int slot)
{
    if (!IsFromPC(work)) {
        NPCTrade_ReceiveMon(fsys, work, slot);
        return;
    }
    // The new Pokemon takes the place of the old one in its box.
    DaycarePC_CopyPokemonToBox(work->mon, work->trade->boxMon);
    PCStorage_SetBoxModified(SaveArray_Get(fsys->savedata, SAVE_PC_STORAGE), work->trade->box);
    UpdatePokedexWithReceivedSpecies(fsys->savedata, work->mon);
}
