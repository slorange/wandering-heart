#include "living_trainers.h"

// Zeroed when the game starts. The code is in src/field/route29_runner.c.
// Keep this out of .bss. generate_ld.py would take it for a Thumb function and
// give the field overlay an address that is one too high.
LivingTrainerRoster gLivingTrainers __attribute__((section(".data"))) = {0};

u16 LONG_CALL Script_LoadFiles(void *fsys, void *ctx, u16 script);
void LONG_CALL Script_LoadFilesByID(void *fsys, void *ctx, int scriptFile, int textFile);

// Load the files with this script and its text, and return its place in the
// file. The game's own table of shared files has no room for another range.
u16 LivingTrainers_LoadScriptFiles(void *fsys, void *ctx, u16 script)
{
    if (script < LIVING_TRAINER_SCRIPTS || script >= LIVING_TRAINER_SCRIPTS + LIVING_TRAINER_SCRIPT_COUNT)
        return Script_LoadFiles(fsys, ctx, script);
    Script_LoadFilesByID(fsys, ctx, LIVING_TRAINER_SCRIPT_FILE, LIVING_TRAINER_TEXT_FILE);
    return script - LIVING_TRAINER_SCRIPTS;
}
