#ifndef ECOLOGY_ECOLOGY_ENCOUNTER_H
#define ECOLOGY_ECOLOGY_ENCOUNTER_H

#include "../types.h"

extern volatile u8 gEcologyActiveMethod;
#define EcologyActiveMethodRef gEcologyActiveMethod

static inline void EcologyScratchSetActiveMethod(u8 method)
{
    EcologyActiveMethodRef = (u8)(method + 1u);
}

u16 EcologyApplyGrassSpeciesOverride(u16 vanillaSpecies);

u16 EcologyApplySpeciesOverrideForMethod(u16 vanillaSpecies, u8 ecologyMethod);
u16 EcologyRollSpeciesForEncounterBank(u8 encBank, u8 method, u16 mapId);

#endif
