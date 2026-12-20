#ifndef SHINY_ICONS_H
#define SHINY_ICONS_H

#include "types.h"

struct BoxPokemon;

enum {
    SHINY_ICON_DIRECTORY = 1483,
    SHINY_ICON_BANKS = 6,
    SHINY_ICON_BYTES = SHINY_ICON_BANKS * 32,
};

struct ShinyIconEntry {
    u16 member;
    u8 bank;
    u8 reserved;
};

BOOL LONG_CALL ShinyIcon_Lookup(struct BoxPokemon *mon, u32 member, struct ShinyIconEntry *entry);

#endif
