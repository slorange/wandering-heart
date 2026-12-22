#include "living_trainers.h"

// Zeroed when the game starts. The code is in src/field/route29_runner.c.
// Keep this out of .bss. generate_ld.py would take it for a Thumb function and
// give the field overlay an address that is one too high.
LivingTrainerRoster gLivingTrainers __attribute__((section(".data"))) = {0};
