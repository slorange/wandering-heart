#ifndef TRAINER_SPECIES_H
#define TRAINER_SPECIES_H

#include "types.h"
#include "constants/species.h"

// Legendary and Mythical Pokemon (including Phione) and Unown. Ordinary
// trainers never have these, in generated teams or following them around.
static inline BOOL IsTrainerBannedSpecies(u32 species)
{
    return (species >= SPECIES_ARTICUNO && species <= SPECIES_MOLTRES)
        || (species >= SPECIES_MEWTWO && species <= SPECIES_MEW)
        || (species >= SPECIES_RAIKOU && species <= SPECIES_SUICUNE)
        || (species >= SPECIES_LUGIA && species <= SPECIES_CELEBI)
        || (species >= SPECIES_REGIROCK && species <= SPECIES_DEOXYS)
        || (species >= SPECIES_UXIE && species <= SPECIES_ARCEUS)
        || species == SPECIES_UNOWN;
}

#endif
