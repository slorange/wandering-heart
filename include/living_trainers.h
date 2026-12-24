#ifndef LIVING_TRAINERS_H
#define LIVING_TRAINERS_H

#include "types.h"

// Regulars on each map.
#define LIVING_TRAINERS_MAX 8

// Maps that can have people at once: the player's and the one next to it.
#define LIVING_TRAINER_MAPS 2

// The first of their scripts, which every map shares, and how many there are.
// They and their text have files of their own. The build writes text file 855 itself.
enum { LIVING_TRAINER_SCRIPTS = 10600, LIVING_TRAINER_SCRIPT_COUNT = 38 };
enum { LIVING_TRAINER_SCRIPT_FILE = 965, LIVING_TRAINER_TEXT_FILE = 856 };

// What script command living_trainer does. Keep in step with scriptmacros.s.
enum {
    LIVING_TRAINER_TALK,
    LIVING_TRAINER_BATTLE,
    LIVING_TRAINER_BEATEN,
    LIVING_TRAINER_OFFERS,
    LIVING_TRAINER_WANTS,
    LIVING_TRAINER_CHECK,
    LIVING_TRAINER_EXCHANGE,
};

// Everyone who can appear, in the order of sPeople in src/field/route29_runner.c, has
// a second sprite with a fishing rod. scripts/dev/draw_fishing_sprites.py makes these.
enum { LIVING_TRAINER_PEOPLE = 27, LIVING_TRAINER_FISHING_TAGS = 7000, LIVING_TRAINER_FISHING_GRAPHICS = 1862 };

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
    u8 script : 6; // their line of dialogue, and what they are doing, from LIVING_TRAINER_SCRIPTS
    u8 phase;    // PHASE_LEFT
    u8 state[4]; // the first four state bytes
} LivingTrainer;

typedef struct {
    u16 mapId; // 0 when nobody has been rolled
    u16 away;  // frames since the player was near the map
    u8 encounters; // which wild Pokemon the map has, once checked
    LivingTrainer trainers[LIVING_TRAINERS_MAX];
} LivingTrainerVisit;

typedef struct {
    LivingTrainerVisit maps[LIVING_TRAINER_MAPS];
    u8 cooldown;
    u8 team; // picks the team of the living trainer in the current battle, or 0
    u16 spawnTimer; // frames until the next runner may appear
    u32 marks; // which trainers have an exclamation mark, by ID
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

typedef struct {
    u16 x : 15; // the trainer's tile
    u16 side : 1; // whether their Pokemon is on the east or south side, not the west or north
    u16 z : 14;
    u16 water : 2; // direction from both to the water
} LivingTrainerFishing;

// A line that runners follow, from one way out of the map to another.
typedef struct {
    u16 x : 15; // first tile
    u16 fromDoor : 1;
    u16 z : 15;
    u16 toDoor : 1;
    u16 parts : 12; // where its straight parts start in LivingTrainerMap.bytes
    u16 exit : 4;   // the way out it leads to
} LivingTrainerLine;

// The start of each map's part of the file. Runners need the lines all the time,
// so this stays loaded. The places follow it and are only read to roll people.
enum { LIVING_TRAINER_LINE_BYTES = 512 };
typedef struct {
    u16 mapId;
    u16 places; // where the places start: areas of grass, duel areas going east,
                // duel areas going south, trees, then places to fish
    u8 lineCount, grassAreas, duelAreasEast, duelAreasSouth, trees, fishing;
    union {
        // Each straight part is a byte, with the direction in the top two bits
        // and the length below. Ledges count as a tile. A line ends with 0.
        LivingTrainerLine lines[LIVING_TRAINER_LINE_BYTES / 6];
        u8 bytes[LIVING_TRAINER_LINE_BYTES];
    };
} LivingTrainerMap;

// Resident, so it survives battles, menus and other maps. It is not saved.
extern LivingTrainerRoster gLivingTrainers;

#endif
