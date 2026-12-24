#ifndef DAYCARE_TRAINING_H
#define DAYCARE_TRAINING_H

#include "pokemon.h"
#include "script.h"

BOOL DaycareTraining_IsPerfect(struct BoxPokemon *mon);
BOOL LONG_CALL Daycare_SanitizeMon(FieldSystem *field, struct PartyPokemon *mon);
// The slot that the party screen returns for a Pokemon picked from the PC.
#define DAYCARE_BOX_SELECTION 254

BOOL DaycarePC_HandleScript(SCRIPTCONTEXT *ctx, u16 action);
struct BoxPokemon *LONG_CALL DaycarePC_GetSelection(FieldSystem *field, int *box);
void DaycareBreeding_Tick(void *save, Daycare *daycare);
struct DaycareEggQueue;
u8 LONG_CALL DaycareBreeding_GetPendingEggCount(void *save);
BOOL LONG_CALL DaycareBreeding_CollectToParty(struct DaycareEggQueue *queue, struct Party *party, u8 quantity);
void LONG_CALL DaycareBreeding_PopEgg(struct DaycareEggQueue *queue);
u8 DaycareBreeding_CollectAll(void *save);
void DaycareBreeding_DeclineAll(void *save);
#define EV_CAMP_STAT_COUNT 6
#define CAMP_EV_MAX 252

void EVCamp_Tick(FieldSystem *field);
BOOL EVCamp_RunCommand(SCRIPTCONTEXT *ctx, u16 action);

#endif
