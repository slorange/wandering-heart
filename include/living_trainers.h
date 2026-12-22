#ifndef LIVING_TRAINERS_H
#define LIVING_TRAINERS_H

#include "types.h"

#define LIVING_TRAINERS_MAX 6

// Set in a Pokemon's sprite number when it is shiny.
#define LIVING_TRAINER_SHINY 0x8000

// Everything needed to put a trainer back exactly as the player left them. The
// record exists for the whole visit. Map objects only exist near the player.
// Runners have no record. They are gone once they are out of sight.
typedef struct {
    u16 gfxId;
    u16 pokemon; // their Pokemon's sprite
    u16 wild;    // the wild opponent's sprite, or 0
    u16 x, z;
    u8 behind;   // direction from the trainer to their Pokemon
    u8 phase;    // PHASE_LEFT
    u8 state[4]; // the first four state bytes
} LivingTrainer;

typedef struct {
    u16 mapId; // 0 when nobody has been rolled
    u16 away;  // frames since the player left the map
    u8 grass;  // whether the map has grass encounters, once checked
    u8 cooldown;
    u8 spawnTimer; // frames until the next runner may appear
    LivingTrainer trainers[LIVING_TRAINERS_MAX];
} LivingTrainerRoster;

// Resident, so it survives battles, menus and other maps. It is not saved.
extern LivingTrainerRoster gLivingTrainers;

#endif
