#ifndef HEAL_AFTER_BATTLE_H
#define HEAL_AFTER_BATTLE_H

#include "config.h"
#include "types.h"

struct Party;

// Native ARM9 recovery routine shared with the partner encounter path.
void LONG_CALL HealParty(struct Party *party);

#endif
