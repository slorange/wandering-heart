#include "shiny_icons.h"
#include "constants/file.h"
#include "pokemon.h"

extern u32 LONG_CALL Boxmon_GetIconNaix(struct BoxPokemon *mon);
extern u32 LONG_CALL Boxmon_GetIconPalette(struct BoxPokemon *mon);
extern void LONG_CALL Party_LoadSpriteResources(void *system, void *manager, void *resources);
extern void LONG_CALL PC_LoadTypeResources(void *context);

BOOL ShinyIcon_Lookup(struct BoxPokemon *mon, u32 member, struct ShinyIconEntry *entry)
{
    // Eggs and unsupported forms keep the original graphics and palette together.
    if (member >= SHINY_ICON_DIRECTORY || member == 501 || member == 502
        || mon->checksum_fail || !BoxMonIsShiny(mon))
        return FALSE;
    ReadFromNarcMemberByIdPair(entry, ARC_POKEICON, SHINY_ICON_DIRECTORY,
        SHINY_ICON_BYTES + member * sizeof(*entry), sizeof(*entry));
    return entry->member != 0;
}

// PartyPokemon starts with BoxPokemon. Only replace the party and PC call
// sites, since other consumers have not reserved these OBJ palette slots.
u32 ShinyIcon_Member(struct BoxPokemon *mon)
{
    struct ShinyIconEntry entry;
    u32 member = Boxmon_GetIconNaix(mon);
    return ShinyIcon_Lookup(mon, member, &entry) ? entry.member : member;
}

u32 ShinyIcon_Palette(struct BoxPokemon *mon)
{
    struct ShinyIconEntry entry;
    if (ShinyIcon_Lookup(mon, Boxmon_GetIconNaix(mon), &entry))
        return 7 + entry.bank; // Callers add 3 on MAIN and 1 on SUB.
    return Boxmon_GetIconPalette(mon);
}

static void LoadShinyPalettes(BOOL party)
{
    u16 colors[SHINY_ICON_BYTES / sizeof(u16)];
    ReadFromNarcMemberByIdPair(colors, ARC_POKEICON, SHINY_ICON_DIRECTORY, 0, sizeof(colors));
    // PC uses MAIN 0-9. Party uses MAIN 0-6 and SUB 0-4.
    volatile u16 *mainObj = (volatile u16 *)0x05000200;
    volatile u16 *subObj = (volatile u16 *)0x05000600;
    for (unsigned i = 0; i < sizeof(colors) / sizeof(u16); i++) {
        mainObj[10 * 16 + i] = colors[i];
        if (party)
            subObj[8 * 16 + i] = colors[i];
    }
}

void ShinyIcon_PartyInit(void *system, void *manager, void *resources)
{
    Party_LoadSpriteResources(system, manager, resources);
    LoadShinyPalettes(TRUE);
}

void ShinyIcon_PCInit(void *context)
{
    PC_LoadTypeResources(context);
    LoadShinyPalettes(FALSE);
}
