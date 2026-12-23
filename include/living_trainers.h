#ifndef LIVING_TRAINERS_H
#define LIVING_TRAINERS_H

#include "types.h"

#define LIVING_TRAINERS_MAX 8

// Set in a Pokemon's sprite number when it is shiny.
#define LIVING_TRAINER_SHINY 0x8000

// Everything needed to put a trainer back exactly as the player left them. The
// record exists for the whole visit. Map objects only exist near the player.
// Runners have no record. They are gone once they are out of sight.
typedef struct {
    u16 gfxId;   // 0 when there is nobody in this record
    u16 pokemon; // their Pokemon's sprite
    u16 wild;    // the wild opponent's sprite, or 0
    u16 x, z;
    u16 tag;     // Badges, whether the player beat them, and their team
    u8 behind : 2; // direction from the trainer to their Pokemon
    u8 script : 6; // their line of dialogue, and what they are doing
    u8 phase;    // PHASE_LEFT
    u8 state[4]; // the first four state bytes
} LivingTrainer;

typedef struct {
    u16 mapId; // 0 when nobody has been rolled
    u16 away;  // frames since the player left the map
    u8 encounters; // which wild Pokemon the map has, once checked
    u8 cooldown;
    u8 spawnTimer; // frames until the next runner may appear
    u8 team; // picks the team of the living trainer in the current battle, or 0
    u16 marks; // which trainers have an exclamation mark, by ID
    LivingTrainer trainers[LIVING_TRAINERS_MAX];
} LivingTrainerRoster;

// Where trainers can start. gen_living_trainer_spots.py finds these.
typedef struct {
    u16 x, z;
    u8 width, height;
} LivingTrainerArea;

typedef struct {
    u16 x;
    u16 z : 14;
    u16 tree : 2; // direction from this tile to the tree
} LivingTrainerTree;

// Resident, so it survives battles, menus and other maps. It is not saved.
extern LivingTrainerRoster gLivingTrainers;

#endif
