#include "pokemon.h"
#include "constants/maps.h"
#include "constants/pokemon.h"
#include "constants/species.h"
#include "constants/wandering_dex.h"
#include "living_trainers.h"
#include "map_events_internal.h"
#include "npc_trade.h"
#include "daycare_training.h"
#include "trainer_species.h"

// The first stage of a species, including babies. Also used for eggs.
u16 LONG_CALL Species_GetFirstStage(u16 species);
void LONG_CALL Runner_SetFacing(LocalMapObject *obj, int direction);
u32 LONG_CALL Runner_CheckStep(LocalMapObject *obj, int direction);
u32 LONG_CALL Runner_CheckTile(LocalMapObject *obj, int x, int height, int z, int direction);
BOOL LONG_CALL Field_IsSolid(FieldSystem *fsys, int x, int z);
void LONG_CALL Runner_StartMovement(LocalMapObject *obj, int command);
BOOL LONG_CALL Runner_TickMovement(LocalMapObject *obj);
FieldSystem *LONG_CALL Runner_GetFieldSystem(LocalMapObject *obj);
void LONG_CALL PlayerAvatar_UpdateMovement(void *avatar);
void LONG_CALL Field_InitFollower(FieldSystem *fsys);
u8 LONG_CALL MapHeader_GetWildEncounterBank(u32 mapId);
// Resident code. Without LONG_CALL the linker emits a broken ARM veneer.
#define ENCOUNTER_OVERLAY_CALL LONG_CALL
#include "encounter_overlay.h"
#include "encounter.h"
#include "constants/generated/ecology_compat.h"
#include "constants/file.h"
#include "script.h"

// One entry of a map's event list.
typedef struct {
    u16 id, gfxId, movement, type, flag, script, facing, param[3], xRange, zRange, x, z;
    s32 height;
} ObjectEvent;

LocalMapObject *LONG_CALL MapObject_CreateFromEvent(void *manager, const ObjectEvent *event, u32 mapId);
void LONG_CALL MapObject_Hide(LocalMapObject *obj);
void LONG_CALL MapObject_FreeGraphics(void *manager, u32 gfxId, LocalMapObject *ignore);
void LONG_CALL MapObject_Remove(LocalMapObject *obj);

enum { NORTH, SOUTH, WEST, EAST };
// Cyclists take three frames for a step, and runners four.
enum { RUN_NORTH = 0x10, JUMP_NORTH_TWO = 0x38, RIDE_NORTH = 0x50 };
// Set while a character is in a doorway but not to be seen, because they went
// in or have not come out yet.
enum { INSIDE = MAPOBJECTFLAG_UNK9 };
// Without this, the game removes a character when the player walks onto another
// map. The player and their follower have it too.
enum { KEEP_ON_NEXT_MAP = MAPOBJECTFLAG_UNK10 };
static const s8 sDX[] = {0, 0, -1, 1};
static const s8 sDZ[] = {-1, 1, 0, 0};
static const u8 sRight[] = {EAST, WEST, NORTH, SOUTH};
// The ground behaviour of a ledge that can be jumped in each direction.
static const u8 sLedges[] = {0x3A, 0x3B, 0x39, 0x38};

// Only use the native 16 bytes of saved movement data. A runner heads for tile
// AIM of their line. The top bit of LINE says which of the two maps it is on. A detour is a stack of COUNT steps leading there, with four
// steps to a byte. Always recheck the next tile before committing.
enum { RADIUS = 5, WIDTH = 2 * RADIUS + 1, CENTER = RADIUS * WIDTH + RADIUS, MAX_STEPS = 16 };
enum { OWN_LINE, OPEN_LINE, TURN_BACK, NO_SCORE = -0x100 };
enum { AIM, LINE, WAIT_FRAMES, BLOCKED, COUNT, STEPS, TRAINER_DONE = 13 };
enum { OTHER_MAP = 0x80 };
_Static_assert(STEPS + MAX_STEPS / 4 <= TRAINER_DONE, "runners need more state");
_Static_assert(LIVING_TRAINER_MAPS == 2, "OTHER_MAP is one bit");

// Trainers searching the grass have no path. They reuse the runners' state
// bytes for a direction, the steps left before turning and the line's length.
// While stepping over to another line, SEARCH_DIR also holds SEARCH_SHIFTING
// and the direction to run in once there, in bits 2 and 3.
enum { SEARCH_DIR = AIM, SEARCH_LEFT = LINE, SEARCH_LENGTH = BLOCKED, TILE_GRASS = 2, TILE_TALL_GRASS = 3 };
enum { SEARCH_SHIFTING = 0x10, SHORTEST_LINE = 3 };

// Where a trainer finds wild Pokemon. In a visit's ENCOUNTERS, the bit 2 << kind
// tells whether the map has any.
enum { WILD_GRASS, WILD_TREE, WILD_WATER, WILD_KINDS };
enum { ENCOUNTERS_KNOWN = 1 };

// Distances in tiles from the player. The camera shows about 9 tiles to each
// side, 9 north and 7 south, and a tall Pokemon can reach in from further
// south. The game has at least 16 tiles of ground loaded in every direction.
enum { HIDDEN_X = 11, HIDDEN_Z = 13,
    // Runners are gone for good beyond this distance from the player.
    RUNNER_NEAR = 13, SEEN_X = 8, SEEN_Z = 7, APPROACH = 10,
    // Everyone else has map objects within this distance.
    NEAR = 15,
    // The map next to the player's gets its people from this distance.
    MAP_NEAR = NEAR + 1 };

// The people on a map are forgotten after three minutes away from it.
enum { FORGET_FRAMES = 3 * 60 * 30 };

// Trainers in a battle stand still and animate both Pokemon. PHASE_LEFT counts
// the steps until a searcher looks for a battle, then the attacks until it ends.
// While FALLING counts down, the wild Pokemon is still dropping out of a tree.
enum { PHASE_LEFT = STEPS + 1, FOE_TURN, LUNGE_FRAME, FIGHT_DIR, FALLING, PIXEL = 0x1000 };

// Headbutters stand still. Their first state byte is the direction from their
// Pokemon to the tree. PHASE_LEFT counts the hits until a wild one drops out.
enum { TREE_DIR = AIM, HITS_PER_DROP = 2, FALL_FRAMES = 10 };

// People fishing work the same way, with a tug on the rod for a hit. Both they and
// their Pokemon face the water, side by side. While FALLING counts down, the wild
// one is jumping out of it.
enum { WATER_DIR = TREE_DIR };

// Traders stand still. Their first four state bytes are a number that everything
// about their trade follows from. Each list has up to this many Pokemon.
enum { TRADE_LIST = 6 };

// The script a trainer runs when talked to, counted from LIVING_TRAINER_SCRIPTS
// (see Role). Each is one line of dialogue, and
// the range it is in says what the trainer is doing. All but duelists, traders and runners
// switch to the line LINES further on for a wild battle. Keep these in step
// with scr_seq_living_trainers.s.
enum {
    LINES = 4,
    SCRIPT_RUNNER = 0,
    SCRIPT_SEARCH = 6,
    SCRIPT_SEARCH_BATTLE = SCRIPT_SEARCH + LINES,
    SCRIPT_DUEL = SCRIPT_SEARCH_BATTLE + LINES,
    SCRIPT_HEADBUTT = SCRIPT_DUEL + LINES,
    SCRIPT_HEADBUTT_BATTLE = SCRIPT_HEADBUTT + LINES,
    SCRIPT_FISH = SCRIPT_HEADBUTT_BATTLE + LINES,
    SCRIPT_FISH_BATTLE = SCRIPT_FISH + LINES,
    SCRIPT_TRADE = SCRIPT_FISH_BATTLE + LINES,
    SCRIPT_END = SCRIPT_TRADE + LINES,
};
_Static_assert(SCRIPT_END == LIVING_TRAINER_SCRIPT_COUNT, "must match the script file");

// Saved with every character, in the lowest bits of param[1]. Raise it after
// changing the IDs or scripts. A continued game then replaces characters from an
// older version. For trainers, the rest of param[1] holds their Badge count,
// whether the player beat them or traded with them, and which team they have. Leave the top bit clear.
enum { LAYOUT = 5, TAG_LAYOUT = 7, TAG_BADGES = 3, TAG_BEATEN = 1 << 8, TAG_TEAM = 9, TEAMS = 64 };
enum { MAX_BADGES = 16, MATCH_ODDS = 4 };

// The first lines that offer a battle: with no Badges, one Badge, then OFFERS
// lines for more.
enum { MSG_OFFER = 26, OFFERS = 4 };
// The first line that says what a trader wants, for one Pokemon. More follow.
enum { MSG_WANTS = 59 };

// Nobody is in the map's event list. ManageTrainers creates everyone near the
// player. Runners are only passing through. The regulars, who are everyone else,
// each have a record in gLivingTrainers, so the player finds them again.
// Runners come first, then the regulars, then every trainer's Pokemon in the
// same order, then the regulars' wild opponents. Two duelists have
// neighbouring IDs, and the first one is an even number of IDs from FIRST_REGULAR.
// The regulars of the first map in gLivingTrainers come before those of the second.
// The game's own objects outdoors go up to 24, and its special ones start at 250.
enum {
    FIRST_ID = 64,
    RUNNERS = 6,
    // The most runners at once. Each ID has its own line of dialogue.
    RUNNERS_SHOWN = 3,
    REGULARS = LIVING_TRAINERS_MAX * LIVING_TRAINER_MAPS,
    FIRST_REGULAR = FIRST_ID + RUNNERS,
    TRAINERS = RUNNERS + REGULARS,
    FIRST_WILD = FIRST_ID + 2 * TRAINERS,
};
_Static_assert(SCRIPT_RUNNER + RUNNERS == SCRIPT_SEARCH, "each runner needs a line");

// Duelists and headbutters keep this far from each other, on one axis.
// People fishing may stand closer to others, because shores are short, and so may traders.
enum { SPREAD = 12, CLOSE_SPREAD = 6 };

// Character graphics slots to use at most, out of 29. Harvesting an Apricorn
// tree needs two more.
enum { GRAPHICS_LIMIT = 27 };

// Largest texture sizes. TEXTURE_SPARE is for the player's follower and field
// effects. The game does not notice when texture memory runs out. It would draw
// the new sprite over the map's textures.
enum { TRAINER_TEXTURE = 0x1800, POKEMON_TEXTURE = 0x4000, TEXTURE_SPARE = 0x4000 };

typedef struct TextureBlock {
    u32 address, size;
    struct TextureBlock *prev, *next;
} TextureBlock;
extern TextureBlock *gFreeTextures;

// Pixels towards the opponent on each frame, for the attacker and its target.
static const s8 sLunge[] = {1, 3, 6, 6, 4, 3, 2, 1, 0};
static const s8 sRecoil[] = {0, 0, -1, -3, -3, -2, -1, -1, 0};
// Towards the tree, after a short run-up.
static const s8 sHeadbutt[] = {-1, -2, -3, -4, -4, 2, 8, 7, 4, 2, 1, 0};
// Something pulls on the rod twice.
static const s8 sTug[] = {1, 2, 2, 1, 0, 0, 1, 3, 3, 2, 1, 0};
_Static_assert(NELEMS(sTug) == NELEMS(sHeadbutt), "LureWild uses either");

// Everyone who can appear, with the trainer entry for battles against them. The
// cyclists at the end only replace runners, one in CYCLIST_ODDS. Keep
// to the standard 6,760-byte person format in a/0/8/1. Must hold more entries
// than TRAINERS. After a change, run scripts/dev/draw_fishing_sprites.py.
enum { FISHERMAN = 347, CYCLIST = 38, CYCLISTS = 2, CYCLIST_ODDS = 6 };
static const struct { u16 sprite, trainer; } sPeople[] = {
    {146, 504}, // Schoolboy
    {220, 87}, // Sage
    {227, 40}, // Firebreather
    {317, 511}, // Youngster
    {318, 514}, // Bug Catcher
    {319, 442}, // Girl, brown hair
    {320, 443}, // Girl, blonde pigtails
    {321, 529}, // Girl, short hair
    {322, 473}, // Man, brown hair
    {323, 105}, // Man, blond hair
    {324, 106}, // Man, spiky hair
    {325, 180}, // Woman, ponytail
    {326, 207}, // Woman, long hair
    {327, 107}, // Woman, hair in a bun
    {328, 208}, // Middle-aged man
    {332, 168}, // Big man
    {333, 524}, // Hiker
    {338, 474}, // Scientist
    {341, 338}, // Gentleman
    {344, 169}, // Black Belt
    {345, 138}, // Camper
    {346, 519}, // Picnicker
    {347, 516}, // Fisherman
    {348, 170}, // Sailor
    {351, 171}, // Psychic
    {377, 475}, // Maniac
    {378, 476}, // Juggler
    {CYCLIST, 506}, // Cyclist, man
    {CYCLIST + 1, 508}, // Cyclist, woman
};
_Static_assert(NELEMS(sPeople) == LIVING_TRAINER_PEOPLE + CYCLISTS, "everyone else needs a fishing sprite");

static int Role(const LocalMapObject *obj)
{
    return obj->scriptId - LIVING_TRAINER_SCRIPTS;
}

static BOOL IsTrainer(const LocalMapObject *obj)
{
    int role = Role(obj);
    if (obj->movement != 1 || obj->id < FIRST_ID || obj->id >= FIRST_ID + TRAINERS)
        return FALSE;
    return obj->id < FIRST_REGULAR ? role >= SCRIPT_RUNNER && role < SCRIPT_SEARCH
        : role >= SCRIPT_SEARCH && role < SCRIPT_END;
}

static BOOL IsCyclist(const LocalMapObject *obj)
{
    return obj->gfxId >= CYCLIST && obj->gfxId < CYCLIST + CYCLISTS;
}

static BOOL IsSearcher(int script)
{
    return script >= SCRIPT_SEARCH && script < SCRIPT_DUEL;
}

static BOOL IsDuelist(int script)
{
    return script >= SCRIPT_DUEL && script < SCRIPT_HEADBUTT;
}

static BOOL IsHeadbutter(int script)
{
    return script >= SCRIPT_HEADBUTT && script < SCRIPT_FISH;
}

static BOOL IsFisher(int script)
{
    return script >= SCRIPT_FISH && script < SCRIPT_TRADE;
}

static BOOL IsTrader(int script)
{
    return script >= SCRIPT_TRADE;
}

static BOOL IsInWildBattle(int script)
{
    return (script >= SCRIPT_SEARCH_BATTLE && script < SCRIPT_DUEL)
        || (script >= SCRIPT_HEADBUTT_BATTLE && script < SCRIPT_FISH) || (script >= SCRIPT_FISH_BATTLE && script < SCRIPT_TRADE);
}

static int WildKind(int script)
{
    return IsFisher(script) ? WILD_WATER : IsHeadbutter(script) ? WILD_TREE : WILD_GRASS;
}

static BOOL IsPokemon(const LocalMapObject *obj)
{
    return obj->movement == 1 && obj->id >= FIRST_ID + TRAINERS
        && obj->id < FIRST_WILD + REGULARS && obj->scriptId == 0;
}

// Replaces the native check, which only allows the player's follower and the
// two Day Care Pokemon to be shiny.
BOOL FieldPokemon_IsShiny(LocalMapObject *obj)
{
    return (obj->id == 0xFD || obj->id == 0xFA || obj->id == 0xFB || IsPokemon(obj))
        && (obj->param[2] & 1);
}

// The lines of both maps in gLivingTrainers and how many places they have.
static LivingTrainerMap sMaps[LIVING_TRAINER_MAPS] __attribute__((section(".data"))) = {0};
// The start of the file: a bit for each map that has living trainers. Bit 0 is
// always set, to tell that it is loaded.
static u32 sHasPlaces[17] __attribute__((section(".data"))) = {0};

static void ReadPlaces(void *data, u32 offset, u32 size)
{
    ReadFromNarcMemberByIdPair(data, ARC_CODE_ADDONS, CODE_ADDON_LIVING_TRAINER_PLACES, offset, size);
}

static BOOL HasPlaces(u32 mapId)
{
    if (!sHasPlaces[0])
        ReadPlaces(sHasPlaces, 0, sizeof(sHasPlaces));
    return mapId && mapId < 32 * NELEMS(sHasPlaces) && (sHasPlaces[mapId / 32] >> mapId % 32 & 1);
}

// Where a map's part of the file starts.
static u32 PlacesOffset(u32 mapId)
{
    u32 offset;
    ReadPlaces(&offset, sizeof(sHasPlaces) + mapId * sizeof(offset), sizeof(offset));
    return offset;
}

// Read the lines once for each map. Overlay 131 starts over with every field reload.
static void LoadMap(int slot)
{
    u32 mapId = gLivingTrainers.maps[slot].mapId;
    LivingTrainerMap *map = &sMaps[slot];
    if (map->mapId == mapId)
        return;
    map->lineCount = 0;
    if (mapId)
        ReadPlaces(map, PlacesOffset(mapId), sizeof(*map));
    map->mapId = mapId;
}

// A line by its number in LINE.
static const LivingTrainerLine *Line(int line)
{
    return &sMaps[line / OTHER_MAP].lines[line % OTHER_MAP];
}

// A tile of a runner's line.
typedef struct {
    const u8 *part; // the straight part it is on
    int left;       // tiles until that part ends
    int index, x, z;
} LineTile;

static LineTile FirstTile(int line)
{
    const LivingTrainerLine *start = Line(line);
    const u8 *part = &sMaps[line / OTHER_MAP].bytes[start->parts];
    return (LineTile){part, *part & 0x3F, 0, start->x, start->z};
}

static BOOL NextTile(LineTile *tile)
{
    if (!tile->left) {
        if (!tile->part[1])
            return FALSE;
        tile->left = *++tile->part & 0x3F;
    }
    tile->left--;
    tile->index++;
    tile->x += sDX[*tile->part >> 6];
    tile->z += sDZ[*tile->part >> 6];
    return TRUE;
}

// Which of the two maps a regular belongs to.
static int Slot(int id)
{
    return (id - FIRST_REGULAR) / LIVING_TRAINERS_MAX;
}

static LivingTrainer *Record(int id)
{
    return &gLivingTrainers.maps[Slot(id)].trainers[(id - FIRST_REGULAR) % LIVING_TRAINERS_MAX];
}

static int Random(int count)
{
    return (gf_rand() * count) >> 16;
}

static int PlayerBadges(void)
{
    return PlayerProfile_CountBadges(Sav2_PlayerData_GetProfileAddr(SaveBlock2_get()));
}

// Roll 0 to 16 Badges. The player's own count is four times as likely as the
// others.
static int RollTag(void)
{
    int badges = Random(MAX_BADGES + MATCH_ODDS);
    if (badges > MAX_BADGES)
        badges = PlayerBadges();
    return LAYOUT | badges << TAG_BADGES | Random(TEAMS) << TAG_TEAM;
}

// The place in sPeople of someone with this sprite, fishing or not.
static int FindPerson(int gfxId)
{
    unsigned person = gfxId - LIVING_TRAINER_FISHING_TAGS;
    if (person < LIVING_TRAINER_PEOPLE)
        return person;
    for (person = 0; person < NELEMS(sPeople); person++) {
        if (sPeople[person].sprite == gfxId)
            return person;
    }
    return 0;
}

// The given person, or the next one who is not here yet. Never a cyclist.
static int FreePerson(void *manager, int person)
{
    for (int id = FIRST_ID; id < FIRST_ID + TRAINERS; id++) {
        LocalMapObject *runner = id < FIRST_REGULAR ? GetMapObjectByID(manager, id) : NULL;
        int taken = id >= FIRST_REGULAR ? Record(id)->gfxId : runner ? runner->gfxId : 0;
        if (taken && FindPerson(taken) == person) {
            // Check everyone again for the next person.
            person = (person + 1) % LIVING_TRAINER_PEOPLE;
            id = FIRST_ID - 1;
        }
    }
    return person;
}

// Base forms already have entries in the field's expanded graphics table.
static u16 RollCompanion(void)
{
    unsigned species;
    do {
        unsigned slot = (gf_rand() * (SPECIES_ARCEUS + NELEMS(sWanderingDexExtras))) >> 16;
        species = slot < SPECIES_ARCEUS ? slot + 1 : sWanderingDexExtras[slot - SPECIES_ARCEUS];
    } while (IsTrainerBannedSpecies(species));
    // One in 64 of the trainers' Pokemon are shiny.
    return (MON_OVERWORLD_TAG_START + species) | (gf_rand() < 0x10000 / 64 ? LIVING_TRAINER_SHINY : 0);
}

// Whether the wild encounter generator has Pokemon for this map and method.
// Without any it does not fail, but returns its placeholder species.
static BOOL HasWildPokemon(const struct EncounterOverlayApi *api, u32 mapId, int kind, int rod)
{
    static const u8 sMethods[] = {ECOLOGY_METHOD_LAND, ECOLOGY_METHOD_HEADBUTT, ECOLOGY_METHOD_OLD_ROD};
    return api->rollSpecies(MapHeader_GetWildEncounterBank(mapId), sMethods[kind] + (kind == WILD_WATER ? rod : 0), mapId) != 0;
}

// Roll a wild Pokemon exactly as an encounter on this map would, in the grass or
// from a tree, then keep only its sprite and whether it is shiny. This never returns a roamer. Keep the
// overlay open throughout, so that it only loads once.
static BOOL RollWild(FieldSystem *fsys, ObjectEvent *event, int kind, int rod)
{
    static const u8 sTypes[] = {WILD_ENCOUNTERTYPE_LAND, WILD_ENCOUNTERTYPE_HEADBUTT, WILD_ENCOUNTERTYPE_FISH};
    BOOL owned;
    struct PartyPokemon *mon = NULL;
    const struct EncounterOverlayApi *api = EncounterOverlay_Open(&owned);
    if (!api)
        return FALSE;
    if (HasWildPokemon(api, fsys->location->mapId, kind, rod)) {
        // Refresh the level cap, which can be left over from the previous map.
        api->cacheCap(fsys);
        mon = api->createWild(sTypes[kind], kind == WILD_WATER ? rod : 255, 32);
    }
    EncounterOverlay_Close(owned);
    if (!mon)
        return FALSE;
    event->gfxId = get_mon_ow_tag(GetMonData(mon, MON_DATA_SPECIES, NULL), GetMonData(mon, MON_DATA_FORM, NULL),
        GetMonData(mon, MON_DATA_GENDER, NULL) == POKEMON_GENDER_FEMALE);
    event->param[2] = MonIsShiny(mon) != 0;
    sys_FreeMemoryEz(mon);
    return TRUE;
}

// Whether anyone is less than this far from a tile, on both axes.
static BOOL IsAnyoneNear(int x, int z, int distance)
{
    for (int id = FIRST_REGULAR; id < FIRST_ID + TRAINERS; id++) {
        const LivingTrainer *trainer = Record(id);
        int dx = trainer->x - x, dz = trainer->z - z;
        if (trainer->gfxId && dx > -distance && dx < distance && dz > -distance && dz < distance)
            return TRUE;
    }
    return FALSE;
}

// Pick four tiles in a row inside an area. Set X and Z to the first one and
// return the direction to the others.
static int PickRow(const LivingTrainerArea *area, BOOL vertical, int *x, int *z)
{
    int dir = vertical ? SOUTH : EAST;
    *x = area->x + Random(area->width - 3 * sDX[dir]);
    *z = area->z + Random(area->height - 3 * sDZ[dir]);
    if (gf_rand() & 1) {
        *x += 3 * sDX[dir];
        *z += 3 * sDZ[dir];
        dir ^= 1;
    }
    return dir;
}

// Roll a new person, their Pokemon and a line that nobody else on the map has. SCRIPT is
// the first script for what they are doing.
static LivingTrainer *RollTrainer(void *manager, int id, int script, int x, int z, int behind)
{
    LivingTrainer *trainer = Record(id);
    int line = Random(LINES);
    int first = FIRST_REGULAR + Slot(id) * LIVING_TRAINERS_MAX;
    for (int i = first; i < first + LIVING_TRAINERS_MAX; i++) {
        int taken = Record(i)->script;
        if (IsInWildBattle(taken))
            taken -= LINES;
        if (taken == script + line) {
            line = (line + 1) % LINES;
            i = first - 1;
        }
    }
    int person = Random(LIVING_TRAINER_PEOPLE);
    if (script == SCRIPT_FISH) {
        if (gf_rand() & 1)
            person = FindPerson(FISHERMAN);
        trainer->gfxId = LIVING_TRAINER_FISHING_TAGS + FreePerson(manager, person);
    } else {
        trainer->gfxId = sPeople[FreePerson(manager, person)].sprite;
    }
    trainer->pokemon = RollCompanion();
    trainer->tag = RollTag();
    trainer->x = x;
    trainer->z = z;
    trainer->behind = behind;
    trainer->script = script + line;
    return trainer;
}
// RollRegulars never gives more people the same role.
_Static_assert(LINES >= 4, "everyone needs their own line");

// Place a searcher in a random grass area where nobody is yet.
static void RollSearcher(void *manager, int id, const LivingTrainerArea *areas)
{
    const LivingTrainerMap *map = &sMaps[Slot(id)];
    int first = Random(map->grassAreas);
    for (int i = 0; i < map->grassAreas; i++) {
        const LivingTrainerArea *area = &areas[(first + i) % map->grassAreas];
        BOOL taken = FALSE;
        for (int other = FIRST_REGULAR; other < FIRST_ID + TRAINERS; other++) {
            const LivingTrainer *trainer = Record(other);
            taken |= trainer->gfxId && trainer->x >= area->x && trainer->x < area->x + area->width
                && trainer->z >= area->z && trainer->z < area->z + area->height;
        }
        if (taken)
            continue;
        BOOL vertical = area->width < 4 || (area->height >= 4 && (gf_rand() & 1));
        int x, z, dir = PickRow(area, vertical, &x, &z);
        // Their Pokemon is on the first tile.
        LivingTrainer *trainer = RollTrainer(manager, id, SCRIPT_SEARCH, x + sDX[dir], z + sDZ[dir], dir ^ 1);
        trainer->state[SEARCH_DIR] = dir;
        trainer->state[SEARCH_LENGTH] = trainer->state[SEARCH_LEFT] = SHORTEST_LINE + Random(4);
        trainer->phase = 8 + Random(32);
        return;
    }
}

// Place two duelists and their Pokemon in a clear row, away from other pairs.
static void RollDuel(void *manager, int id, const LivingTrainerArea *areas)
{
    const LivingTrainerMap *map = &sMaps[Slot(id)];
    int count = map->duelAreasEast + map->duelAreasSouth;
    for (int tries = 0; count && tries < 16; tries++) {
        int area = Random(count);
        int x, z, dir = PickRow(&areas[area], area >= map->duelAreasEast, &x, &z);
        if (IsAnyoneNear(x, z, SPREAD))
            continue;
        RollTrainer(manager, id, SCRIPT_DUEL, x, z, dir);
        RollTrainer(manager, id + 1, SCRIPT_DUEL, x + 3 * sDX[dir], z + 3 * sDZ[dir], dir ^ 1);
        return;
    }
}

// Place a headbutter's Pokemon next to a tree, with its trainer on one side and
// room for a wild one on the other.
static void RollHeadbutter(void *manager, int id, const LivingTrainerTree *trees)
{
    const LivingTrainerMap *map = &sMaps[Slot(id)];
    for (int tries = 0; map->trees && tries < 16; tries++) {
        const LivingTrainerTree *spot = &trees[Random(map->trees)];
        if (IsAnyoneNear(spot->x, spot->z, SPREAD))
            continue;
        int side = sRight[spot->tree] ^ (gf_rand() & 1);
        LivingTrainer *trainer = RollTrainer(manager, id, SCRIPT_HEADBUTT,
            spot->x + sDX[side], spot->z + sDZ[side], side ^ 1);
        trainer->state[TREE_DIR] = spot->tree;
        trainer->phase = HITS_PER_DROP;
        return;
    }
}

// Place someone at the water with their Pokemon beside them.
static void RollFisher(void *manager, int id, const LivingTrainerFishing *places)
{
    const LivingTrainerMap *map = &sMaps[Slot(id)];
    for (int tries = 0; tries < 16; tries++) {
        const LivingTrainerFishing *spot = &places[Random(map->fishing)];
        if (IsAnyoneNear(spot->x, spot->z, CLOSE_SPREAD))
            continue;
        int first = spot->water < WEST ? WEST : NORTH;
        LivingTrainer *trainer = RollTrainer(manager, id, SCRIPT_FISH, spot->x, spot->z, first + spot->side);
        trainer->state[WATER_DIR] = spot->water;
        trainer->phase = HITS_PER_DROP;
        return;
    }
}

// Place a trader anywhere that has room for a duel. Their Pokemon is beside or behind them.
static void RollTrader(void *manager, int id, const LivingTrainerArea *areas)
{
    const LivingTrainerMap *map = &sMaps[Slot(id)];
    int count = map->duelAreasEast + map->duelAreasSouth;
    for (int tries = 0; count && tries < 16; tries++) {
        int area = Random(count);
        int x, z, dir = PickRow(&areas[area], area >= map->duelAreasEast, &x, &z);
        if (IsAnyoneNear(x, z, CLOSE_SPREAD))
            continue;
        if (dir == SOUTH) {
            z++;
            dir = NORTH;
        }
        LivingTrainer *trainer = RollTrainer(manager, id, SCRIPT_TRADE, x, z, dir);
        for (int i = 0; i < (int)NELEMS(trainer->state); i++)
            trainer->state[i] = gf_rand();
        return;
    }
}

// Fill a map's empty records with four or three searchers and one duel, or with
// two searchers and two duels, plus one or two headbutters and one
// or two traders. At the water, one or two people fish, with fewer searchers. Leave out those that the map has no
// place for.
static void RollRegulars(void *manager, int slot)
{
    const LivingTrainerMap *map = &sMaps[slot];
    int first = FIRST_REGULAR + slot * LIVING_TRAINERS_MAX;
    int areas = map->grassAreas + map->duelAreasEast + map->duelAreasSouth;
    if (!areas && !map->trees && !map->fishing)
        return;
    LivingTrainerArea *grass = AllocAndReadFromNarcMemberByIdPair(ARC_CODE_ADDONS, CODE_ADDON_LIVING_TRAINER_PLACES,
        HEAPID_DEFAULT, PlacesOffset(map->mapId) + map->places, areas * sizeof(LivingTrainerArea)
            + map->trees * sizeof(LivingTrainerTree) + map->fishing * sizeof(LivingTrainerFishing));
    if (!grass)
        return;
    // Towns have no grass, but often squares with room for more duels.
    enum { ROOMY = 8 };
    int mix = !map->grassAreas && areas >= ROOMY ? 2 : Random(3);
    int searchers = 4 - mix, duels = mix == 2 ? 2 : 1, headbutters = 1 + Random(2);
    int fishers = map->fishing ? 1 + Random(2) : 0;
    // With two duels, leave room for a searcher.
    int traders = mix == 2 ? 1 : 1 + Random(2);
    for (int id = first; id < first + LIVING_TRAINERS_MAX; id++) {
        // A continued game can already have some.
        int script = Record(id)->script;
        if (IsDuelist(script))
            duels -= (id - FIRST_REGULAR) & 1;
        else if (IsHeadbutter(script))
            headbutters--;
        else if (IsFisher(script))
            fishers--;
        else if (IsTrader(script))
            traders--;
        else if (IsSearcher(script))
            searchers--;
    }
    // Place duels first, because they keep their distance from everyone.
    for (int id = first + LIVING_TRAINERS_MAX - 2; id >= first; id -= 2) {
        if (duels > 0 && !Record(id)->gfxId && !Record(id + 1)->gfxId) {
            RollDuel(manager, id, grass + map->grassAreas);
            duels--;
        }
    }
    for (int id = first; id < first + LIVING_TRAINERS_MAX; id++) {
        if (Record(id)->gfxId)
            continue;
        // One of each first, in case there is no room for everyone.
        if (headbutters > 0 && headbutters >= traders && headbutters >= fishers) {
            RollHeadbutter(manager, id, (LivingTrainerTree *)(grass + areas));
            headbutters--;
        } else if (traders > 0 && traders >= fishers) {
            RollTrader(manager, id, grass + map->grassAreas);
            traders--;
        } else if (fishers > 0) {
            RollFisher(manager, id, (LivingTrainerFishing *)((LivingTrainerTree *)(grass + areas) + map->trees));
            fishers--;
        } else if (searchers > 0) {
            RollSearcher(manager, id, grass);
            searchers--;
        }
    }
    sys_FreeMemoryEz(grass);
}

// Ignore only the object collision on our partner's tile. The paired step
// moves it onto the trainer's tile, even when turning around in a dead end.
static BOOL CanSwap(const LocalMapObject *mon, u32 collision, int x, int z)
{
    return collision == 4 && mon && mon->xCurr == x && mon->yCurr == z;
}

// Whether someone is on a tile or just leaving it.
static BOOL IsOccupied(void *manager, int x, int z)
{
    const LocalMapObject *objects = *(LocalMapObject **)((u8 *)manager + 0x124);
    int max = *(int *)((u8 *)manager + 4);
    for (int i = 0; i < max; i++) {
        const LocalMapObject *obj = &objects[i];
        // The second flag means that others can walk through them.
        if ((obj->flags & (MAPOBJECTFLAG_ACTIVE | MAPOBJECTFLAG_UNK18)) == MAPOBJECTFLAG_ACTIVE
            && ((obj->xCurr == x && obj->yCurr == z) || (obj->xPrev == x && obj->yPrev == z)))
            return TRUE;
    }
    return FALSE;
}

static BOOL IsGrass(const LocalMapObject *obj, int x, int z)
{
    int ground = GetMetatileBehaviorAt(Runner_GetFieldSystem((LocalMapObject *)obj), x, z);
    return ground == TILE_GRASS || ground == TILE_TALL_GRASS;
}

// What stops a runner from using a tile: 2 for the ground, 4 for someone there, or both. The
// native Runner_CheckTile overlooks people one tile up or down steep stairs, blocks everything
// more than a tile higher or lower, and lets trainers walk on water.
static u32 CheckTile(LocalMapObject *obj, int x, int z)
{
    FieldSystem *fsys = Runner_GetFieldSystem(obj);
    return ((GetMetatileBehaviorAt(fsys, x, z) && !IsGrass(obj, x, z)) || Field_IsSolid(fsys, x, z) ? 2 : 0)
        | (IsOccupied((void *)obj->unkB4, x, z) ? 4 : 0);
}

// Whether a tile is a ledge that can be jumped in this direction.
static BOOL IsLedge(LocalMapObject *obj, int x, int z, int dir)
{
    return GetMetatileBehaviorAt(Runner_GetFieldSystem(obj), x, z) == sLedges[dir];
}

// Only call this when blocked. Look for a way around to:
// OWN_LINE:  the runner's own line. Of all the tiles they can get to, choose the
//            one that leaves the fewest steps in total, and the furthest one if
//            several do. A detour that already leads the right way never goes back.
// OPEN_LINE: another line that is clear for as far as this can see, preferably
//            one to the same exit.
// TURN_BACK: any line to another exit.
static BOOL FindPass(LocalMapObject *obj, LocalMapObject *mon, int facing, int mode)
{
    u8 *state = obj->unkD8;
    // Steps to each tile, plus one.
    u8 queue[WIDTH * WIDTH], steps[WIDTH * WIDTH] = {0};
    int head = 0, tail = 1;
    steps[CENTER] = 1;
    queue[0] = CENTER;
    while (head < tail) {
        int cell = queue[head++];
        if (steps[cell] > MAX_STEPS)
            break;
        for (int dir = NORTH; dir <= EAST; dir++) {
            int x = cell % WIDTH + sDX[dir], z = cell / WIDTH + sDZ[dir];
            if ((unsigned)x >= WIDTH || (unsigned)z >= WIDTH || steps[z * WIDTH + x])
                continue;
            int left = obj->xCurr - RADIUS, top = obj->yCurr - RADIUS;
            BOOL jump = IsLedge(obj, left + x, top + z, dir);
            if (jump) {
                x += sDX[dir];
                z += sDZ[dir];
                if ((unsigned)x >= WIDTH || (unsigned)z >= WIDTH || steps[z * WIDTH + x])
                    continue;
            }
            int next = z * WIDTH + x;
            u32 collision = CheckTile(obj, left + x, top + z);
            if (collision && (jump || !CanSwap(mon, collision, left + x, top + z)))
                continue;
            steps[next] = steps[cell] + 1;
            queue[tail++] = next;
        }
    }

    int own = state[LINE], first = mode == OWN_LINE ? state[AIM] + !state[COUNT] : 0;
    int best = NO_SCORE, goal = CENTER;
    int slot = own / OTHER_MAP;
    for (int line = slot * OTHER_MAP; line < slot * OTHER_MAP + sMaps[slot].lineCount; line++) {
        BOOL sameWay = Line(line)->exit == Line(own)->exit;
        if (mode == TURN_BACK ? sameWay : (line == own) != (mode == OWN_LINE))
            continue;
        int lineBest = NO_SCORE, lineGoal = CENTER, aim = 0;
        LineTile tile = FirstTile(line);
        do {
            int x = tile.x - obj->xCurr + RADIUS, z = tile.z - obj->yCurr + RADIUS;
            if (tile.index < first || (unsigned)x >= WIDTH || (unsigned)z >= WIDTH)
                continue;
            int cell = z * WIDTH + x;
            // On another line, take the nearest tile.
            int score = (mode == OWN_LINE ? tile.index : sameWay * WIDTH) - steps[cell];
            if (!steps[cell]) {
                // Blocked here, so only the tiles after this one are any use.
                if (mode == OPEN_LINE && !IsLedge(obj, tile.x, tile.z, *tile.part >> 6))
                    lineBest = NO_SCORE;
            } else if (cell != CENTER && score >= lineBest) {
                lineBest = score;
                lineGoal = cell;
                aim = tile.index;
            }
        } while (NextTile(&tile));
        if (lineBest > best) {
            best = lineBest;
            goal = lineGoal;
            state[AIM] = aim;
            state[LINE] = line;
        }
    }
    if (best == NO_SCORE)
        return FALSE;

    // Trace the steps back. Go straight where possible. Otherwise keep to the
    // right for as long as possible, so that two runners do not meet again.
    int side = sRight[facing];
    int order[] = {0, side ^ 1, facing, side, facing ^ 1};
    int dir = facing;
    state[COUNT] = 0;
    while (goal != CENTER) {
        order[0] = state[COUNT] ? dir : side ^ 1;
        for (int i = 0; i < 5; i++) {
            dir = order[i];
            int x = goal % WIDTH - sDX[dir], z = goal / WIDTH - sDZ[dir];
            if (IsLedge(obj, obj->xCurr - RADIUS + x, obj->yCurr - RADIUS + z, dir)) {
                x -= sDX[dir];
                z -= sDZ[dir];
            }
            if ((unsigned)x < WIDTH && (unsigned)z < WIDTH && steps[goal] > 1
                && steps[z * WIDTH + x] == steps[goal] - 1) {
                goal = z * WIDTH + x;
                break;
            }
        }
        int count = state[COUNT]++;
        u8 *four = &state[STEPS + count / 4];
        *four = (*four & ~(3 << count % 4 * 2)) | dir << count % 4 * 2;
    }
    return TRUE;
}

static LocalMapObject *Partner(LocalMapObject *obj)
{
    // Look up the live object each time. Field reloads can replace both objects.
    LocalMapObject *mon = GetMapObjectByID((void *)obj->unkB4, obj->id + TRAINERS);
    return mon && IsPokemon(mon) ? mon : NULL;
}

static void RunStep(LocalMapObject *obj, int dir, BOOL jump)
{
    obj->flags &= ~INSIDE;
    Runner_SetFacing(obj, dir);
    Runner_StartMovement(obj, (jump ? JUMP_NORTH_TWO : IsCyclist(obj) ? RIDE_NORTH : RUN_NORTH) + dir);
    obj->flags |= MAPOBJECTFLAG_SINGLE_MOVEMENT;
    // The first frame moves them to the new tile. Do it now, or someone else could
    // start a step to the same tile.
    Runner_TickMovement(obj);
}

// Send the companion onto the tile its trainer is about to leave. Call this
// before moving the trainer. Others still see both members as obstacles.
static void Follow(LocalMapObject *obj, LocalMapObject *mon)
{
    if (!mon)
        return;
    for (int dir = NORTH; dir <= EAST; dir++) {
        int x = mon->xCurr + sDX[dir], z = mon->yCurr + sDZ[dir];
        BOOL jump = x + sDX[dir] == obj->xCurr && z + sDZ[dir] == obj->yCurr && IsLedge(mon, x, z, dir);
        if (jump || (x == obj->xCurr && z == obj->yCurr)) {
            RunStep(mon, dir, jump);
            return;
        }
    }
}

// Count the clear grass tiles in a row from the tile after X, Z, up to MAX.
static int ClearGrass(LocalMapObject *obj, const LocalMapObject *mon, int x, int z, int dir, int max)
{
    int count = 0;
    while (count < max) {
        x += sDX[dir];
        z += sDZ[dir];
        if (!IsGrass(obj, x, z))
            break;
        u32 collision = Runner_CheckTile(obj, x, obj->hCurr, z, dir);
        if (collision && !CanSwap(mon, collision, x, z))
            break;
        count++;
    }
    return count;
}

// Step over one or two tiles, then run in direction NEXT.
static BOOL StepOver(LocalMapObject *obj, const LocalMapObject *mon, int next, int roll)
{
    u8 *state = obj->unkD8;
    for (int i = 0; i < 4; i++) {
        int option = i ^ (roll & 3);
        int side = sRight[next] ^ (option & 1), width = 1 + (option >> 1);
        if (ClearGrass(obj, mon, obj->xCurr, obj->yCurr, side, width) == width
            && ClearGrass(obj, mon, obj->xCurr + width * sDX[side], obj->yCurr + width * sDZ[side],
                next, SHORTEST_LINE) == SHORTEST_LINE) {
            state[SEARCH_DIR] = side | next << 2 | SEARCH_SHIFTING;
            state[SEARCH_LEFT] = width;
            return TRUE;
        }
    }
    return FALSE;
}

// Run a line across the current one.
static BOOL TurnAcross(LocalMapObject *obj, const LocalMapObject *mon, int dir, int roll)
{
    for (int i = 0; i < 2; i++) {
        int side = sRight[dir] ^ i ^ (roll & 1);
        if (ClearGrass(obj, mon, obj->xCurr, obj->yCurr, side, SHORTEST_LINE) == SHORTEST_LINE) {
            obj->unkD8[SEARCH_DIR] = side;
            obj->unkD8[SEARCH_LEFT] = obj->unkD8[SEARCH_LENGTH];
            return TRUE;
        }
    }
    return FALSE;
}

// Choose what to do at the end of a line. Mostly run back along it. Sometimes
// switch to a line next to it (20%) or across it (10%). If someone is IN_WAY,
// go around them or switch, and only run back if no other line is free.
static void ChooseLine(LocalMapObject *obj, const LocalMapObject *mon, int dir, BOOL inWay)
{
    u8 *state = obj->unkD8;
    int choice = (gf_rand() * 10) >> 16;
    u16 roll = gf_rand();
    int length = state[SEARCH_LENGTH];
    state[SEARCH_LENGTH] = SHORTEST_LINE + ((roll >> 4) & 3);
    if (inWay && StepOver(obj, mon, dir, roll))
        return;
    if ((inWay || choice == 7 || choice == 8) && StepOver(obj, mon, dir ^ 1, roll))
        return;
    if ((inWay || choice == 9) && TurnAcross(obj, mon, dir, roll))
        return;
    state[SEARCH_DIR] = dir ^ 1;
    state[SEARCH_LEFT] = state[SEARCH_LENGTH] = length;
}

// Run back and forth over a short stretch of grass. A line ends after its
// length, at the edge of the grass or at an obstacle. Never stop between lines.
static void SearchGrass(LocalMapObject *obj)
{
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    for (int tries = 0; tries < 4; tries++) {
        int dir = state[SEARCH_DIR] & 3;
        int x = obj->xCurr + sDX[dir], z = obj->yCurr + sDZ[dir];
        BOOL inWay = FALSE;
        if (state[SEARCH_LEFT] && IsGrass(obj, x, z)) {
            u32 collision = Runner_CheckStep(obj, dir);
            if (!collision || CanSwap(mon, collision, x, z)) {
                state[SEARCH_LEFT]--;
                if (state[PHASE_LEFT])
                    state[PHASE_LEFT]--;
                state[TRAINER_DONE] = 0;
                Follow(obj, mon);
                RunStep(obj, dir, FALSE);
                return;
            }
            inWay = collision == 4;
        }
        if (state[SEARCH_DIR] & SEARCH_SHIFTING) {
            // Start the new line, even if the way over got blocked.
            state[SEARCH_DIR] = (state[SEARCH_DIR] >> 2) & 3;
            state[SEARCH_LEFT] = state[SEARCH_LENGTH];
        } else {
            ChooseLine(obj, mon, dir, inWay);
        }
    }
    // Boxed in on every side.
    state[WAIT_FRAMES] = 4 + obj->id - FIRST_ID;
}

// Only a drawing offset changes, so each Pokemon keeps its tile. The native
// hop would play the ledge-jump sound on every attack. Use the second offset
// because the game clears faceVec on a standing Pokemon every frame.
static void Nudge(LocalMapObject *mon, int dir, int pixels)
{
    mon->unk88[0] = sDX[dir] * pixels * PIXEL;
    mon->unk88[2] = sDZ[dir] * pixels * PIXEL;
}

// Draw a Pokemon in the air, as it is this many frames before it lands.
// Lift a wild Pokemon that is still dropping out of a tree or jumping out of the water.
static void Raise(LocalMapObject *mon, int frames, int kind)
{
    mon->unk88[1] = frames * (kind == WILD_WATER ? FALL_FRAMES - frames : frames) * PIXEL / 2;
}

static ObjectEvent MakeEvent(int id, int gfxId, int script, int x, int z, int facing)
{
    ObjectEvent event = { .id = id, .gfxId = gfxId & ~LIVING_TRAINER_SHINY, .movement = 1, .script = script,
        .facing = facing, .param = {0, LAYOUT, gfxId / LIVING_TRAINER_SHINY}, .xRange = 0xFFFF, .zRange = 0xFFFF,
        .x = x, .z = z };
    return event;
}

static LocalMapObject *Create(void *manager, const ObjectEvent *event, u32 mapId)
{
    LocalMapObject *obj = MapObject_CreateFromEvent(manager, event, mapId);
    if (obj)
        obj->flags |= KEEP_ON_NEXT_MAP;
    return obj;
}

// Whether the graphics slots and texture memory can take more characters,
// whichever sprites they roll.
static BOOL HasRoom(void *manager, int trainers, int pokemon)
{
    const LocalMapObject *objects = *(LocalMapObject **)((u8 *)manager + 0x124);
    int max = *(int *)((u8 *)manager + 4);
    int used = 0;
    for (int i = 0; i < max; i++) {
        if (!(objects[i].flags & MAPOBJECTFLAG_ACTIVE))
            continue;
        int j = 0;
        while (j < i && (!(objects[j].flags & MAPOBJECTFLAG_ACTIVE) || objects[j].gfxId != objects[i].gfxId))
            j++;
        used += j == i;
    }
    if (used + trainers + pokemon > GRAPHICS_LIMIT)
        return FALSE;
    u32 need = TEXTURE_SPARE + trainers * TRAINER_TEXTURE + pokemon * POKEMON_TEXTURE;
    for (const TextureBlock *block = gFreeTextures; block; block = block->next) {
        if (block->size >= need)
            return TRUE;
    }
    return FALSE;
}

// The game only frees a character's graphics on a map change. Follow what it
// does when it swaps a sprite, or the graphics slots would slowly fill up.
static void Remove(LocalMapObject *obj)
{
    void *manager = (void *)obj->unkB4;
    u32 gfxId = obj->gfxId;
    MapObject_Hide(obj);
    MapObject_FreeGraphics(manager, gfxId, obj);
    MapObject_Remove(obj);
}

static BOOL Within(const LocalMapObject *player, int x, int z, int width, int height)
{
    x -= player->xCurr;
    z -= player->yCurr;
    return x >= -width && x <= width && z >= -height && z <= height;
}

static void EndBattle(LocalMapObject *obj, LocalMapObject *foe)
{
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    if (mon)
        Nudge(mon, NORTH, 0);
    if (foe)
        Remove(foe);
    obj->scriptId -= LINES;
    state[WAIT_FRAMES] = 20;
    state[LUNGE_FRAME] = 0;
    state[PHASE_LEFT] = WildKind(Role(obj)) != WILD_GRASS ? HITS_PER_DROP : 20 + (gf_rand() >> 11);
}

// Return the direction from a trainer to their Pokemon, or -1 if they are not
// side by side.
static int FindPartner(const LocalMapObject *obj, const LocalMapObject *mon)
{
    for (int dir = NORTH; dir <= EAST; dir++) {
        if (obj->xCurr + sDX[dir] == mon->xCurr && obj->yCurr + sDZ[dir] == mon->yCurr)
            return dir;
    }
    return -1;
}

// Turn to face the Pokemon and have a wild one appear beyond it, in the grass
// or falling out of the tree.
static BOOL StartBattle(LocalMapObject *obj)
{
    void *manager = (void *)obj->unkB4;
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    int wildId = obj->id - FIRST_REGULAR + FIRST_WILD;
    LocalMapObject *player = GetMapObjectByID(manager, 0xFF);
    if (!mon || !player || GetMapObjectByID(manager, wildId)
        || !Within(player, obj->xCurr, obj->yCurr, HIDDEN_X, HIDDEN_Z))
        return FALSE;
    // Wild Pokemon are rolled for the player's map.
    if (obj->unkC != (int)Runner_GetFieldSystem(obj)->location->mapId)
        return FALSE;
    int kind = WildKind(Role(obj));
    int dir = FindPartner(obj, mon);
    if (dir < 0)
        return FALSE;
    if (kind == WILD_WATER)
        dir = state[WATER_DIR] & 3;
    int x = mon->xCurr + sDX[dir], z = mon->yCurr + sDZ[dir];
    // In the water, only others can be in the way.
    if ((kind == WILD_GRASS && !IsGrass(obj, x, z))
        || (Runner_CheckStep(mon, dir) & (kind == WILD_WATER ? 4 : ~0)) || !HasRoom(manager, 0, 1))
        return FALSE;
    ObjectEvent event = MakeEvent(wildId, 0, 0, x, z, dir ^ 1);
    // Trainers with more Badges have a better rod.
    int badges = (obj->param[1] >> TAG_BADGES) & 31;
    if (!RollWild(Runner_GetFieldSystem(obj), &event, kind, (badges >= 4) + (badges >= 8)))
        return FALSE;
    LocalMapObject *wild = Create(manager, &event, obj->unkC);
    if (!wild)
        return FALSE;
    state[FALLING] = kind != WILD_GRASS ? FALL_FRAMES : 0;
    Raise(wild, state[FALLING], kind);
    Runner_SetFacing(obj, dir);
    Runner_SetFacing(mon, dir);
    obj->scriptId += LINES;
    state[FIGHT_DIR] = dir;
    state[LUNGE_FRAME] = 0;
    state[WAIT_FRAMES] = 30;
    u16 roll = gf_rand();
    state[FOE_TURN] = roll & 1;
    state[PHASE_LEFT] = 4 + (roll >> 13);
    return TRUE;
}

// Take turns attacking. Duelists battle for the whole visit. A wild battle
// ends when the trainer's Pokemon lands the last attack.
static void Fight(LocalMapObject *obj)
{
    u8 *state = obj->unkD8;
    int foeId = obj->id - FIRST_REGULAR + FIRST_WILD;
    BOOL duel = IsDuelist(Role(obj));
    if (duel) {
        // The first duelist of each pair runs the battle for both.
        if ((obj->id - FIRST_REGULAR) & 1)
            return;
        foeId = obj->id + 1 + TRAINERS;
    }
    LocalMapObject *mon = Partner(obj);
    LocalMapObject *foe = GetMapObjectByID((void *)obj->unkB4, foeId);
    if (!mon || !foe || !IsPokemon(foe)) {
        if (!duel)
            EndBattle(obj, NULL);
        return;
    }
    if (state[FALLING])
        Raise(foe, --state[FALLING], WildKind(Role(obj)));
    if (state[WAIT_FRAMES]) {
        state[WAIT_FRAMES]--;
        return;
    }
    int frame = state[LUNGE_FRAME];
    if (frame >= (int)NELEMS(sLunge))
        frame = 0;
    int dir = state[FIGHT_DIR] & 3;
    BOOL foeTurn = state[FOE_TURN];
    Nudge(mon, dir, foeTurn ? sRecoil[frame] : sLunge[frame]);
    Nudge(foe, dir ^ 1, foeTurn ? sLunge[frame] : sRecoil[frame]);
    if (++frame == NELEMS(sLunge)) {
        frame = 0;
        state[FOE_TURN] = !foeTurn;
        state[WAIT_FRAMES] = 24 + (gf_rand() & 31);
        if (!duel) {
            if (state[PHASE_LEFT])
                state[PHASE_LEFT]--;
            if (!state[PHASE_LEFT] && !foeTurn) {
                EndBattle(obj, foe);
                return;
            }
        }
    }
    state[LUNGE_FRAME] = frame;
}

// Have the Pokemon ram the tree, or the trainer hold on to a tugging rod. A wild
// one appears every other time.
static void LureWild(LocalMapObject *obj)
{
    u8 *state = obj->unkD8;
    LocalMapObject *mon = Partner(obj);
    int dir = mon ? FindPartner(obj, mon) : -1;
    if (dir < 0)
        return;
    BOOL fishing = IsFisher(Role(obj));
    int frame = state[LUNGE_FRAME], target = state[TREE_DIR] & 3;
    if (!frame) {
        // They may have turned for a battle or to talk to the player.
        Runner_SetFacing(obj, fishing ? target : dir);
        Runner_SetFacing(mon, target);
    }
    Nudge(fishing ? obj : mon, target, (fishing ? sTug : sHeadbutt)[frame]);
    if (++frame < (int)NELEMS(sHeadbutt)) {
        state[LUNGE_FRAME] = frame;
        return;
    }
    state[LUNGE_FRAME] = 0;
    state[WAIT_FRAMES] = fishing ? 90 + (gf_rand() & 127) : 40 + (gf_rand() & 31);
    if (state[PHASE_LEFT])
        state[PHASE_LEFT]--;
    // If there is no room or the player is in the way, try after two more hits.
    if (!state[PHASE_LEFT] && !StartBattle(obj))
        state[PHASE_LEFT] = HITS_PER_DROP;
}

// Out of view, on loaded ground and not on top of anyone.
static BOOL CanAppear(LocalMapObject *player, int x, int z)
{
    enum { NOT_LOADED = 0xFF };
    FieldSystem *fsys = Runner_GetFieldSystem(player);
    return !Within(player, x, z, HIDDEN_X - 1, HIDDEN_Z - 1)
        && GetMetatileBehaviorAt(fsys, x, z) != NOT_LOADED && !Field_IsSolid(fsys, x, z)
        && !IsOccupied((void *)player->unkB4, x, z);
}

// Pick a random tile of a line, just out of view, from which a runner soon
// passes the player. If the line starts at a door in view, use that instead.
// Their Pokemon then starts on the same tile. Return FALSE if there is no place.
static BOOL PickStart(LocalMapObject *player, int line, LineTile *start, LineTile *behind)
{
    int found = 0;
    LineTile tile = FirstTile(line), last = tile;
    if (Line(line)->fromDoor && Within(player, tile.x, tile.z, HIDDEN_X - 1, HIDDEN_Z - 1)
        && !Within(player, tile.x, tile.z, 2, 2)) {
        void *manager = (void *)player->unkB4;
        LineTile outside = tile;
        NextTile(&outside);
        if (IsOccupied(manager, tile.x, tile.z) || IsOccupied(manager, outside.x, outside.z))
            return FALSE;
        *start = *behind = tile;
        return TRUE;
    }
    for (; NextTile(&tile); last = tile) {
        // The Pokemon starts one tile behind.
        if (!Within(player, tile.x, tile.z, RUNNER_NEAR, RUNNER_NEAR)
            || !CanAppear(player, tile.x, tile.z) || !CanAppear(player, last.x, last.z))
            continue;
        LineTile ahead = tile;
        for (int i = 0; i < APPROACH && NextTile(&ahead); i++) {
            if (Within(player, ahead.x, ahead.z, SEEN_X, SEEN_Z)) {
                if (Random(++found) == 0) {
                    *start = tile;
                    *behind = last;
                }
                break;
            }
        }
    }
    return found != 0;
}

// Someone for a new runner. There is only one cyclist at a time, because there are
// so few of them that they would stand out.
static int RollRunner(void *manager)
{
    BOOL cyclist = Random(CYCLIST_ODDS) == 0;
    for (int id = FIRST_ID; id < FIRST_REGULAR; id++) {
        const LocalMapObject *obj = GetMapObjectByID(manager, id);
        if (obj && IsCyclist(obj))
            cyclist = FALSE;
    }
    return cyclist ? CYCLIST + Random(CYCLISTS) : sPeople[FreePerson(manager, Random(LIVING_TRAINER_PEOPLE))].sprite;
}

// Have a runner appear on a random line of either map.
static BOOL SpawnRunner(void *manager, LocalMapObject *player, int id)
{
    int first = sMaps[0].lineCount, count = first + sMaps[1].lineCount;
    if (!count)
        return FALSE;
    // If this line is not near, try the next.
    int number = Random(count), tries = 0, line;
    LineTile start, behind;
    while (line = number < first ? number : number - first + OTHER_MAP, !PickStart(player, line, &start, &behind)) {
        if (++tries == count)
            return FALSE;
        number = (number + 1) % count;
    }
    u32 mapId = sMaps[line / OTHER_MAP].mapId;
    int facing = *start.part >> 6;
    ObjectEvent event = MakeEvent(id, RollRunner(manager),
        LIVING_TRAINER_SCRIPTS + SCRIPT_RUNNER + id - FIRST_ID, start.x, start.z, facing);
    event.param[1] = RollTag();
    LocalMapObject *runner = Create(manager, &event, mapId);
    if (!runner)
        return FALSE;
    memset(runner->unkD8, 0, sizeof(runner->unkD8));
    runner->unkD8[AIM] = start.index;
    runner->unkD8[LINE] = line;
    if (IsCyclist(runner))
        return TRUE; // no Pokemon can keep up
    event = MakeEvent(id + TRAINERS, RollCompanion(), 0, behind.x, behind.z, facing);
    LocalMapObject *mon = Create(manager, &event, mapId);
    if (mon && start.index == 0)
        mon->flags |= INSIDE;
    return TRUE;
}

static int GroupSize(int id)
{
    return id >= FIRST_REGULAR && IsDuelist(Record(id)->script) ? 2 : 1;
}

// Copy a trainer's map objects into their record, so that it is up to date
// whenever they are removed, even by the game on a map change.
static void Remember(LocalMapObject *obj)
{
    LivingTrainer *trainer = Record(obj->id);
    trainer->gfxId = obj->gfxId;
    trainer->script = Role(obj);
    trainer->tag = obj->param[1];
    trainer->x = obj->xCurr;
    trainer->z = obj->yCurr;
    memcpy(trainer->state, obj->unkD8, sizeof(trainer->state));
    trainer->phase = obj->unkD8[PHASE_LEFT];
    LocalMapObject *mon = Partner(obj);
    if (mon) {
        trainer->pokemon = mon->gfxId | (mon->param[2] & 1 ? LIVING_TRAINER_SHINY : 0);
        int dir = FindPartner(obj, mon);
        if (dir >= 0)
            trainer->behind = dir;
    } else if (!trainer->pokemon) {
        trainer->pokemon = RollCompanion();
    }
    trainer->wild = 0;
    if (IsInWildBattle(Role(obj))) {
        LocalMapObject *foe = GetMapObjectByID((void *)obj->unkB4, obj->id - FIRST_REGULAR + FIRST_WILD);
        if (foe)
            trainer->wild = foe->gfxId | (foe->param[2] & 1 ? LIVING_TRAINER_SHINY : 0);
    }
}

// Take the whole group away once everyone in it is far from the player: a
// trainer or a pair of duelists, their Pokemon and any wild opponent. With a
// distance of -1, do it wherever they are.
static BOOL HideIfFar(void *manager, LocalMapObject *player, int id, int distance)
{
    for (int pass = 0; pass < 2; pass++) {
        for (int i = id; i < id + GroupSize(id); i++) {
            int ids[] = {i + TRAINERS, i, i - FIRST_REGULAR + FIRST_WILD};
            for (int j = 0; j < (i >= FIRST_REGULAR ? 3 : 2); j++) {
                LocalMapObject *obj = GetMapObjectByID(manager, ids[j]);
                if (!obj)
                    continue;
                if (pass)
                    Remove(obj);
                else if (distance >= 0 && Within(player, obj->xCurr, obj->yCurr, distance, distance))
                    return FALSE;
            }
        }
    }
    return TRUE;
}

// Remove all characters of one of the two maps.
static void RemoveEveryone(void *manager, int slot)
{
    for (int id = FIRST_ID; id < FIRST_ID + TRAINERS; id++) {
        LocalMapObject *obj = GetMapObjectByID(manager, id);
        if (obj && slot == (id < FIRST_REGULAR ? obj->unkD8[LINE] / OTHER_MAP : Slot(id)))
            HideIfFar(manager, NULL, id, -1);
    }
}

// From a trainer's Pokemon to their wild opponent. Everyone else is in a row.
static int WildDirection(const LivingTrainer *trainer)
{
    return IsFisher(trainer->script) ? trainer->state[WATER_DIR] & 3 : trainer->behind;
}

// Give a trainer or a pair of duelists their map objects back, as they were.
// While the screen is still black they can appear in view. The ground may not
// be loaded yet, so then only keep clear of the player and other characters.
static BOOL ShowIfNear(void *manager, LocalMapObject *player, int id, BOOL arriving)
{
    int count = GroupSize(id), wild = 0;
    u32 mapId = gLivingTrainers.maps[Slot(id)].mapId;
    for (int i = id; i < id + count; i++) {
        const LivingTrainer *trainer = Record(i);
        wild += trainer->wild != 0;
        int x = trainer->x, z = trainer->z;
        for (int j = 0; j < (trainer->wild ? 3 : 2); j++) {
            if (j) {
                int dir = j == 1 ? trainer->behind : WildDirection(trainer);
                x += sDX[dir];
                z += sDZ[dir];
            }
            if (!Within(player, x, z, NEAR, NEAR)
                || (arriving ? Within(player, x, z, 1, 1) || IsOccupied(manager, x, z) : !CanAppear(player, x, z)))
                return FALSE;
        }
    }
    if (!HasRoom(manager, count, count + wild))
        return FALSE;

    for (int i = id; i < id + count; i++) {
        LivingTrainer *trainer = Record(i);
        BOOL battle = IsDuelist(trainer->script) || IsInWildBattle(trainer->script);
        BOOL headbutt = IsHeadbutter(trainer->script);
        int dir = trainer->behind, foeDir = WildDirection(trainer);
        int x = trainer->x + sDX[dir], z = trainer->z + sDZ[dir];
        // Searchers have their Pokemon behind them. People fishing face the water, and the others
        // their Pokemon. Traders face the camera.
        int facing = IsTrader(trainer->script) ? SOUTH
            : battle || headbutt || IsFisher(trainer->script) ? foeDir : dir ^ 1;
        ObjectEvent event = MakeEvent(i, trainer->gfxId, LIVING_TRAINER_SCRIPTS + trainer->script,
            trainer->x, trainer->z, facing);
        event.param[1] = trainer->tag;
        LocalMapObject *obj = Create(manager, &event, mapId);
        if (!obj)
            return FALSE;
        u8 *state = obj->unkD8;
        memset(state, 0, sizeof(obj->unkD8));
        memcpy(state, trainer->state, sizeof(trainer->state));
        state[PHASE_LEFT] = trainer->phase;
        if (battle) {
            u16 roll = gf_rand();
            state[FIGHT_DIR] = foeDir;
            state[FOE_TURN] = roll >> 15;
            state[WAIT_FRAMES] = 20 + (roll & 15);
        }
        if (headbutt && !battle)
            facing = trainer->state[TREE_DIR] & 3;
        event = MakeEvent(i + TRAINERS, trainer->pokemon, 0, x, z, facing);
        Create(manager, &event, mapId);
        if (trainer->wild) {
            event = MakeEvent(i - FIRST_REGULAR + FIRST_WILD, trainer->wild, 0,
                x + sDX[foeDir], z + sDZ[foeDir], foeDir ^ 1);
            Create(manager, &event, mapId);
        }
    }
    return TRUE;
}

// Whether a regular can be on their map. All but duelists and traders need wild Pokemon to find.
static BOOL CanLiveHere(int id)
{
    LivingTrainerVisit *visit = &gLivingTrainers.maps[Slot(id)];
    int script = Record(id)->script;
    if (IsDuelist(script) || IsTrader(script))
        return TRUE;
    if (!visit->encounters) {
        BOOL owned;
        const struct EncounterOverlayApi *api = EncounterOverlay_Open(&owned);
        if (!api)
            return FALSE;
        visit->encounters = ENCOUNTERS_KNOWN;
        for (int kind = 0; kind < WILD_KINDS; kind++) {
            if (HasWildPokemon(api, visit->mapId, kind, 0))
                visit->encounters |= 2 << kind;
        }
        EncounterOverlay_Close(owned);
    }
    return visit->encounters & (2 << WildKind(script));
}

// A continued game brings back the map objects but not the roster. Give regulars
// their map back, as a set of bits for the maps. Remove runners, because
// their lines are not known, and characters from an older version of the hack.
static u32 Adopt(void *manager)
{
    enum { OLD_FIRST_ID = 13, OLD_LAST_ID = 48 };
    LocalMapObject *objects = *(LocalMapObject **)((u8 *)manager + 0x124);
    int max = *(int *)((u8 *)manager + 4);
    u32 found = 0;
    for (int i = 0; i < max; i++) {
        LocalMapObject *obj = &objects[i];
        if (!(obj->flags & MAPOBJECTFLAG_ACTIVE) || obj->movement != 1)
            continue;
        int id = obj->id;
        BOOL old = obj->unkC == MAP_R29 && id >= OLD_FIRST_ID && id <= OLD_LAST_ID;
        BOOL runner = (id >= FIRST_ID && id < FIRST_REGULAR)
            || (id >= FIRST_ID + TRAINERS && id < FIRST_REGULAR + TRAINERS);
        if (old || (id >= FIRST_ID && id < FIRST_WILD + REGULARS
                && (runner || (obj->param[1] & TAG_LAYOUT) != LAYOUT || !HasPlaces(obj->unkC)))) {
            Remove(obj);
            gLivingTrainers.cooldown = 3;
        } else if (id >= FIRST_REGULAR && id < FIRST_ID + TRAINERS) {
            gLivingTrainers.maps[Slot(id)].mapId = obj->unkC;
            found |= 1 << Slot(id);
        }
    }
    return found;
}

// Find the player's map and one next to it, if they have living trainers, and
// give each a place in gLivingTrainers. Set NEAR for them. Return which are new.
static u32 FindMaps(FieldSystem *fsys, const LocalMapObject *player, BOOL *near)
{
    LivingTrainerVisit *maps = gLivingTrainers.maps;
    const u8 *matrix = fsys->map_matrix;
    const u16 *headers = (const u16 *)(matrix + 6);
    u32 fresh = 0;
    // First see which are still there, then replace the others.
    for (int pass = 0; pass < 2; pass++) {
        for (int dir = EAST + 1; dir >= NORTH; dir--) {
            int away = dir > EAST ? 0 : MAP_NEAR;
            int x = (player->xCurr + away * sDX[dir & 3]) >> 5, z = (player->yCurr + away * sDZ[dir & 3]) >> 5;
            if ((unsigned)x >= matrix[0] || (unsigned)z >= matrix[1])
                continue;
            u32 mapId = headers[z * matrix[0] + x];
            if (!HasPlaces(mapId))
                continue;
            int slot = maps[0].mapId == mapId ? 0 : 1;
            if (maps[slot].mapId != mapId) {
                if (!pass || (near[0] && near[1]))
                    continue;
                // Replace the one that the player left first.
                slot = near[0] || (!near[1] && maps[0].mapId && (!maps[1].mapId || maps[1].away > maps[0].away));
                RemoveEveryone(fsys->mapObjectMan, slot);
                memset(&maps[slot], 0, sizeof(maps[slot]));
                maps[slot].mapId = mapId;
                fresh |= 1 << slot;
            }
            near[slot] = TRUE;
        }
    }
    return fresh;
}

// Whether this trainer would battle the player. Those who are already in a
// battle say so when talked to.
static BOOL WantsBattle(const LocalMapObject *obj)
{
    return IsTrainer(obj) && !IsTrader(Role(obj)) && !(obj->flags & INSIDE) && !(obj->param[1] & TAG_BEATEN)
        && ((obj->param[1] >> TAG_BADGES) & 31) == PlayerBadges();
}

// Whether they have something to offer: a battle, or a trade that has not been made.
static BOOL WantsMark(const LocalMapObject *obj)
{
    return WantsBattle(obj) || (IsTrainer(obj) && IsTrader(Role(obj)) && !(obj->param[1] & TAG_BEATEN));
}

// The exclamation mark that appears when a trainer spots the player. The game
// removes it after a moment. This one stays for as long as their offer does.
typedef struct {
    int step, frames, id, mapId, unk10[11];
    LocalMapObject *obj;
    int sprite;
} ExclamationMark;
_Static_assert(sizeof(ExclamationMark) == 0x44, "must match the native effect");

BOOL LONG_CALL ExclamationMark_Init(void *effect, ExclamationMark *mark);
void LONG_CALL ExclamationMark_Delete(void *effect, ExclamationMark *mark);
void LONG_CALL ExclamationMark_Update(void *effect, ExclamationMark *mark);
void LONG_CALL ExclamationMark_Draw(void *effect, ExclamationMark *mark);
struct FieldEffects *LONG_CALL MapObject_GetFieldEffects(LocalMapObject *obj);
void *LONG_CALL FieldEffects_GetGraphics(struct FieldEffects *effects, int type);
void *LONG_CALL FieldEffect_Create(struct FieldEffects *effects, const void *type, const int *position,
    int sound, const void *params, int priority);
void LONG_CALL FieldEffect_Delete(void *effect);
int LONG_CALL MapObject_GetPriority(LocalMapObject *obj);
BOOL LONG_CALL MapObject_Matches(LocalMapObject *obj, int id, int mapId);
BOOL FieldEffects_HasRoom(const struct FieldEffects *effects);
LocalMapObject *LONG_CALL MapObject_GetAt(void *manager, int x, int z, BOOL startingPlace);
void LONG_CALL MapObject_FaceNow(LocalMapObject *obj, int direction);
BOOL LONG_CALL Field_FindPersonInFront(FieldSystem *fsys, LocalMapObject **found);
u32 LONG_CALL Field_FindOtherScript(FieldSystem *fsys);

static void Mark_Update(void *effect, ExclamationMark *mark)
{
    // The native update must not run once the character is gone.
    if (MapObject_Matches(mark->obj, mark->id, mark->mapId) && WantsMark(mark->obj)) {
        ExclamationMark_Update(effect, mark);
        return;
    }
    gLivingTrainers.marks &= ~(1 << (mark->id - FIRST_ID));
    FieldEffect_Delete(effect);
}

static void AddMark(LocalMapObject *obj)
{
    static const struct {
        u32 size;
        BOOL (*init)(void *effect, ExclamationMark *mark);
        void (*delete)(void *effect, ExclamationMark *mark);
        void (*update)(void *effect, ExclamationMark *mark);
        void (*draw)(void *effect, ExclamationMark *mark);
    } sType = {sizeof(ExclamationMark), ExclamationMark_Init, ExclamationMark_Delete, Mark_Update, ExclamationMark_Draw};
    // It moves to the trainer on its first update.
    static const int sPosition[3] = {0};
    enum { EXCLAMATION_GRAPHICS = 9 };

    struct FieldEffects *effects = MapObject_GetFieldEffects(obj);
    int bit = 1 << (obj->id - FIRST_ID);
    if ((gLivingTrainers.marks & bit) || !WantsMark(obj) || !FieldEffects_HasRoom(effects))
        return;
    struct { int doubleMark; void *effects, *graphics; LocalMapObject *obj; } params
        = {0, effects, FieldEffects_GetGraphics(effects, EXCLAMATION_GRAPHICS), obj};
    if (FieldEffect_Create(effects, &sType, sPosition, FALSE, &params, MapObject_GetPriority(obj) + 1))
        gLivingTrainers.marks |= bit;
}

// Turn to the player, who may be a few tiles away and to the side.
static void FacePlayer(LocalMapObject *obj)
{
    const LocalMapObject *player = GetMapObjectByID((void *)obj->unkB4, 0xFF);
    if (!player || IsDuelist(Role(obj)) || IsInWildBattle(Role(obj)) || IsFisher(Role(obj)))
        return;
    int dx = player->xCurr - obj->xCurr, dz = player->yCurr - obj->yCurr;
    int ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz;
    // On a diagonal, face the way the player faces, reversed.
    BOOL sideways = ax == az ? player->curFacing >= WEST : ax > az;
    MapObject_FaceNow(obj, sideways ? (dx < 0 ? WEST : EAST) : (dz < 0 ? NORTH : SOUTH));
}

typedef struct {
    int offered, wanted;
    // Both lists together, first the Pokemon on offer. Each is the first stage of another family.
    u16 species[2 * TRADE_LIST];
} TradeLists;

// Always the same for the same trader.
static void GetTradeLists(const LocalMapObject *obj, TradeLists *lists)
{
    u32 seed = *(const u32 *)obj->unkD8;
#define NEXT(count) ((((seed = seed * 0x41C64E6D + 0x6073) >> 16) * (count)) >> 16)
    lists->offered = 1 + NEXT(TRADE_LIST);
    lists->wanted = 1 + NEXT(TRADE_LIST);
    for (int i = 0; i < lists->offered + lists->wanted;) {
        unsigned slot = NEXT(SPECIES_ARCEUS + NELEMS(sWanderingDexExtras));
        unsigned species = slot < SPECIES_ARCEUS ? slot + 1 : sWanderingDexExtras[slot - SPECIES_ARCEUS];
        // Only first stages count, so every family is equally likely.
        BOOL skip = IsTrainerBannedSpecies(species) || Species_GetFirstStage(species) != species;
        for (int j = 0; j < i; j++)
            skip |= lists->species[j] == species;
        if (!skip)
            lists->species[i++] = species;
    }
#undef NEXT
}

// The trading half of the script command below.
// OFFERS sets 0x8000 to 0x8005 to the Pokemon on offer and 0x8008 to how many there are.
// The result is 2 if they already traded. For the one chosen in 0x8007, WANTS sets 0x8000
// to 0x8005 to what they want for it, 0x8006 to the message for that many and 0x8008 to
// the one chosen. CHECK sets the result to 1 if they take the Pokemon in party slot
// 0x8009, or the one picked from the PC, or 2 if it holds Mail. EXCHANGE changes the trade that load_npc_trade
// prepared into this one.
static void Trade(SCRIPTCONTEXT *ctx, const LocalMapObject *obj, int action)
{
    FieldSystem *fsys = ctx->fsys;
    TradeLists lists;
    GetTradeLists(obj, &lists);
    int choice = VarGet(fsys, 0x8007);
    if (choice >= lists.offered)
        choice = 0;
    if (action == LIVING_TRAINER_OFFERS || action == LIVING_TRAINER_WANTS) {
        BOOL wants = action == LIVING_TRAINER_WANTS;
        int count = wants ? lists.wanted : lists.offered;
        for (int i = 0; i < TRADE_LIST; i++)
            SetScriptVar(0x8000 + i, i < count ? lists.species[i + (wants ? lists.offered : 0)] : SPECIES_NONE);
        SetScriptVar(0x8008, wants ? lists.species[choice] : count);
        if (wants)
            SetScriptVar(0x8006, MSG_WANTS + count - 1);
        SetScriptVar(0x800C, obj->param[1] & TAG_BEATEN ? 2 : 1);
        return;
    }
    int slot = VarGet(fsys, 0x8009), box = 0;
    BOOL inPC = slot == DAYCARE_BOX_SELECTION;
    struct BoxPokemon *mon = inPC ? DaycarePC_GetSelection(fsys, &box)
        : &Party_GetMonByIndex(SaveData_GetPlayerPartyPtr(SaveBlock2_get()), slot)->box;
    int item = GetBoxMonData(mon, MON_DATA_HELD_ITEM, NULL);
    int species = GetBoxMonData(mon, MON_DATA_SPECIES, NULL);
    if (action == LIVING_TRAINER_CHECK) {
        BufferBoxMonSpeciesName(*(MessageFormat **)FieldSysGetAttrAddr(fsys, SCRIPTENV_MSGFMT), 7, mon);
        species = GetBoxMonData(mon, MON_DATA_IS_EGG, NULL) ? SPECIES_NONE : Species_GetFirstStage(species);
        for (int i = lists.offered; i < lists.offered + lists.wanted; i++) {
            if (lists.species[i] == species)
                SetScriptVar(0x800C, IS_ITEM_MAIL(item) ? 2 : 1);
        }
        return;
    }
    // People in sPeople who are girls or women.
    enum { WOMEN = 7 << 5 | 7 << 11 | 1 << 21 };
    NPCTradeWork *work = *(NPCTradeWork **)FieldSysGetAttrAddr(fsys, SCRIPTENV_GENERIC_WORK_PTR);
    int person = FindPerson(obj->gfxId);
    MsgData *names = NewMsgDataFromNarc(MSGDATA_LOAD_LAZY, ARC_MSG_DATA, MSG_DATA_TRAINER_NAMES, HEAPID_WORLD);
    String *name = NewString_ReadMsgData(names, sPeople[person].trainer);
    CopyStringToU16Array(name, work->profile->name, NELEMS(work->profile->name));
    String_Delete(name);
    DestroyMsgData(names);
    work->profile->gender = work->trade->gender = WOMEN >> person & 1;
    work->tradeno = NPC_TRADE_LIVING_TRAINER;
    work->trade->give_species = lists.species[choice];
    work->trade->level = CalcLevelBySpeciesAndExp(species, GetBoxMonData(mon, MON_DATA_EXPERIENCE, NULL));
    work->trade->boxMon = inPC ? mon : NULL;
    work->trade->box = box;
    work->trade->heldItem = item; // the player keeps the item
    work->trade->otId = *(const u32 *)obj->unkD8;
    work->trade->pid = gf_rand() << 16 | gf_rand();
    work->trade->profile = work->profile;
}

// Script command living_trainer, for the trainer being talked to:
// TALK sets the result to 1 if they want a battle or 2 if they lost one, and
// the trainer entry, the Badge count and the offer in 0x8004 to 0x8006.
// BATTLE picks their team and BEATEN records the player's win. TALK and BEATEN
// turn them to the player unless they are busy. A trade also uses BEATEN. For the rest,
// see Trade.
BOOL LivingTrainers_ScriptCommand(SCRIPTCONTEXT *ctx)
{
    int action = ScriptReadByte(ctx);
    LocalMapObject *obj = GetMapObjectByID(ctx->fsys->mapObjectMan, VarGet(ctx->fsys, 0x800D));
    if (action == LIVING_TRAINER_TALK || action == LIVING_TRAINER_CHECK)
        SetScriptVar(0x800C, 0);
    if (!obj || !IsTrainer(obj))
        return FALSE;
    int team = (obj->param[1] >> TAG_TEAM) & (TEAMS - 1);
    if (action <= LIVING_TRAINER_OFFERS && action != LIVING_TRAINER_BATTLE)
        FacePlayer(obj);
    if (action >= LIVING_TRAINER_OFFERS) {
        Trade(ctx, obj, action);
    } else if (action == LIVING_TRAINER_BATTLE) {
        gLivingTrainers.team = team + 1;
    } else if (action == LIVING_TRAINER_BEATEN) {
        obj->param[1] |= TAG_BEATEN;
    } else if (obj->param[1] & TAG_BEATEN) {
        SetScriptVar(0x800C, 2);
    } else if (WantsBattle(obj)) {
        int badges = PlayerBadges();
        SetScriptVar(0x8004, sPeople[FindPerson(obj->gfxId)].trainer);
        SetScriptVar(0x8005, badges);
        SetScriptVar(0x8006, MSG_OFFER + (badges < 2 ? badges : 2 + team % OFFERS));
        SetScriptVar(0x800C, 1);
    }
    return FALSE;
}

// Whether the player can talk across this tile. Trainers and Pokemon do not get in
// the way, and neither do ledges. Objects such as trees do.
static BOOL CanTalkAcross(LocalMapObject *player, int x, int z, int dir)
{
    enum { TERRAIN = 2 | 8, LEDGES = 0x38, FOLLOWER = 253 };
    if ((GetMetatileBehaviorAt(Runner_GetFieldSystem(player), x, z) & ~3) != LEDGES
        && (Runner_CheckTile(player, x, player->hCurr, z, dir) & TERRAIN))
        return FALSE;
    const LocalMapObject *obj = MapObject_GetAt((void *)player->unkB4, x, z, FALSE);
    return !obj || obj->id == FOLLOWER || IsTrainer(obj) || IsPokemon(obj);
}

// Whether the player can talk along a path with one turn. The last tile is the trainer's.
static BOOL CanTalkAlong(LocalMapObject *player, int firstDir, int first, int thenDir, int then)
{
    int x = player->xCurr, z = player->yCurr;
    for (int n = 1; n < first + then; n++) {
        int dir = n <= first ? firstDir : thenDir;
        x += sDX[dir];
        z += sDZ[dir];
        if (!CanTalkAcross(player, x, z, dir))
            return FALSE;
    }
    return TRUE;
}

// The closest trainer up to REACH tiles ahead of the player and REACH_SIDE to
// either side. They move too fast to press A when they are right in front.
static LocalMapObject *TrainerInReach(FieldSystem *fsys)
{
    enum { REACH = 4, REACH_SIDE = 2 };
    LocalMapObject *player = GetMapObjectByID(fsys->mapObjectMan, 0xFF);
    if (!player)
        return NULL;
    int dir = player->curFacing & 3;
    for (int distance = 1; distance <= REACH + REACH_SIDE; distance++) {
        // Straight ahead first, then one and two to each side.
        for (int i = 0; i <= 2 * REACH_SIDE; i++) {
            int side = (i + 1) / 2, ahead = distance - side;
            if (ahead < 1 || ahead > REACH)
                continue;
            int turn = sRight[dir] ^ (i & 1);
            LocalMapObject *obj = MapObject_GetAt(fsys->mapObjectMan,
                player->xCurr + ahead * sDX[dir] + side * sDX[turn],
                player->yCurr + ahead * sDZ[dir] + side * sDZ[turn], FALSE);
            if (obj && IsTrainer(obj) && !(obj->flags & INSIDE) && obj->hCurr == player->hCurr
                && (CanTalkAlong(player, dir, ahead, turn, side) || CanTalkAlong(player, turn, side, dir, ahead)))
                return obj;
        }
    }
    return NULL;
}

// These three wrap the game's handling of an A press, in the order it tries them.
// Pressing A at a trainer's Pokemon, or their wild opponent, talks to the trainer.
BOOL LivingTrainers_FindPersonInFront(FieldSystem *fsys, LocalMapObject **found)
{
    if (!Field_FindPersonInFront(fsys, found))
        return FALSE;
    LocalMapObject *obj = *found;
    if (IsPokemon(obj)) {
        int id = obj->id < FIRST_WILD ? obj->id - TRAINERS : obj->id - FIRST_WILD + FIRST_REGULAR;
        LocalMapObject *trainer = GetMapObjectByID(fsys->mapObjectMan, id);
        if (trainer && IsTrainer(trainer))
            *found = obj = trainer;
    }
    return !(IsTrainer(obj) && (obj->flags & INSIDE));
}

// The last thing the game tries, after people, signs and the terrain.
u32 LivingTrainers_FindOtherScript(FieldSystem *fsys)
{
    u32 script = Field_FindOtherScript(fsys);
    if (script == 0xFFFF) {
        const LocalMapObject *trainer = TrainerInReach(fsys);
        if (trainer)
            script = trainer->scriptId;
    }
    return script;
}

// Runs right after it with that script. The game passes no object.
void LivingTrainers_StartOtherScript(FieldSystem *fsys, u16 script, void *obj)
{
    LocalMapObject *trainer = TrainerInReach(fsys);
    if (trainer && trainer->scriptId == script)
        obj = trainer;
    EventSet_Script(fsys, script, obj);
}

// Decide who has map objects, and keep the records of everyone but the runners
// up to date. ARRIVING means that the screen is still black.
static void ManageTrainers(FieldSystem *fsys, BOOL arriving)
{
    LivingTrainerRoster *roster = &gLivingTrainers;
    void *manager = fsys->mapObjectMan;
    LocalMapObject *player = GetMapObjectByID(manager, 0xFF);
    if (!player)
        return;
    if (arriving) {
        roster->cooldown = 0;
        roster->spawnTimer = 30;
    }
    BOOL near[LIVING_TRAINER_MAPS] = {FALSE, FALSE};
    u32 fresh = roster->maps[0].mapId || roster->maps[1].mapId ? 0 : Adopt(manager);
    fresh |= FindMaps(fsys, player, near);
    for (int slot = 0; slot < LIVING_TRAINER_MAPS; slot++) {
        // Everyone is still there if the player soon returns.
        if (near[slot])
            roster->maps[slot].away = 0;
        else if (roster->maps[slot].mapId && ++roster->maps[slot].away >= FORGET_FRAMES)
            roster->maps[slot].mapId = 0;
        LoadMap(slot);
    }

    u32 shown = 0;
    int runners = 0;
    for (int id = FIRST_ID; id < FIRST_ID + TRAINERS; id++) {
        LocalMapObject *obj = GetMapObjectByID(manager, id);
        if (obj && IsTrainer(obj)) {
            shown |= 1 << (id - FIRST_ID);
            if (id < FIRST_REGULAR)
                runners++;
            else
                Remember(obj);
            // New effects need the field to be running.
            if (!arriving)
                AddMark(obj);
        }
    }
    // Roll everyone who did not come back with a continued game.
    for (int slot = 0; slot < LIVING_TRAINER_MAPS; slot++) {
        if (fresh & (1 << slot))
            RollRegulars(manager, slot);
    }

    // Shadows and rustles notice a removal on their next update. Wait before
    // reusing the ID or they would attach to the new character. Waiting also
    // lets new graphics load, so that HasRoom counts them.
    if (roster->cooldown)
        roster->cooldown--;
    if (roster->spawnTimer)
        roster->spawnTimer--;
    for (int id = FIRST_ID; id < FIRST_ID + TRAINERS; id += GroupSize(id)) {
        if (shown & (1 << (id - FIRST_ID))) {
            // Runners who are inside, and whose Pokemon is too, go at any distance.
            u32 flags = GetMapObjectByID(manager, id)->flags & (INSIDE | MAPOBJECTFLAG_SINGLE_MOVEMENT);
            if (HideIfFar(manager, player, id, id >= FIRST_REGULAR ? NEAR : flags == INSIDE ? -1 : RUNNER_NEAR))
                roster->cooldown = 2;
        } else if (id >= FIRST_REGULAR && near[Slot(id)] && !roster->cooldown && Record(id)->gfxId
            && CanLiveHere(id) && ShowIfNear(manager, player, id, arriving) && !arriving) {
            roster->cooldown = 2;
        }
    }
    if (arriving || roster->spawnTimer || roster->cooldown || !(near[0] || near[1]))
        return;
    // Six to fourteen seconds apart. Try again soon if there is no room, or if
    // the path is not near the player.
    roster->spawnTimer = 15;
    if (runners >= RUNNERS_SHOWN || !HasRoom(manager, 1, 1))
        return;
    int id = FIRST_ID + ((gf_rand() * RUNNERS) >> 16);
    while (shown & (1 << (id - FIRST_ID)))
        id = id + 1 < FIRST_REGULAR ? id + 1 : FIRST_ID;
    if (SpawnRunner(manager, player, id))
        roster->spawnTimer = 180 + (gf_rand() & 255);
}

// The field's main loop calls this once a frame, but only while the player can
// move. Nobody appears or vanishes during a script, a menu or a fade.
void LivingTrainers_FieldFrame(void *avatar)
{
    PlayerAvatar_UpdateMovement(avatar);
    ManageTrainers(gFieldSysPtr, FALSE);
}

// Called while the field loads, on arriving by a warp and after a battle or
// menu. The game has just set up everyone who already exists.
void LivingTrainers_FieldLoad(FieldSystem *fsys)
{
    Field_InitFollower(fsys);
    // The marks went away with the old field, and any battle is over.
    gLivingTrainers.marks = 0;
    gLivingTrainers.team = 0;
    ManageTrainers(fsys, TRUE);
}

// Have a runner in a doorway disappear, then their Pokemon follow them in.
// ManageTrainers removes them once it has.
static void GoInside(LocalMapObject *obj, LocalMapObject *mon)
{
    obj->flags |= INSIDE;
    if (!mon)
        return;
    if (mon->xCurr == obj->xCurr && mon->yCurr == obj->yCurr) {
        mon->flags |= INSIDE;
        return;
    }
    Follow(obj, mon);
    obj->flags |= MAPOBJECTFLAG_SINGLE_MOVEMENT;
    obj->unkD8[TRAINER_DONE] = TRUE;
}

// Everyone is set up when they are created. Keep this entry, because base/arm9.bin holds a
// pointer to it from earlier builds.
void Route29Runner_Init(LocalMapObject *obj UNUSED)
{
}

// At a border, continue on a line of the next map, or turn around if there is
// none. The generator has lines of both maps meet on the same tile.
static void ChangeMap(LocalMapObject *obj)
{
    u8 *state = obj->unkD8;
    int own = state[LINE] & OTHER_MAP, found = 0;
    for (int first = own ^ OTHER_MAP; !found; first = own) {
        for (int line = first; line < first + sMaps[first / OTHER_MAP].lineCount; line++) {
            LineTile tile = FirstTile(line);
            if (tile.x == obj->xCurr && tile.z == obj->yCurr && Random(++found) == 0) {
                state[LINE] = line;
                state[AIM] = 0;
            }
        }
        if (first == own)
            return;
    }
}

void Route29Runner_Update(LocalMapObject *obj)
{
    if (!IsTrainer(obj))
        return;
    if (IsDuelist(Role(obj)) || IsInWildBattle(Role(obj))) {
        Fight(obj);
        return;
    }

    if (IsTrader(Role(obj)))
        return;

    u8 *state = obj->unkD8;
    if (obj->flags & MAPOBJECTFLAG_SINGLE_MOVEMENT) {
        // Tick both from the trainer's task, in order, so neither can start a
        // frame early or take an extra step when the player begins talking.
        LocalMapObject *mon = Partner(obj);
        if (!state[TRAINER_DONE])
            state[TRAINER_DONE] = Runner_TickMovement(obj);
        if (mon && (mon->flags & MAPOBJECTFLAG_SINGLE_MOVEMENT)) {
            if (!Runner_TickMovement(mon))
                return;
            mon->flags &= ~MAPOBJECTFLAG_SINGLE_MOVEMENT;
        }
        if (!state[TRAINER_DONE])
            return;
        obj->flags &= ~MAPOBJECTFLAG_SINGLE_MOVEMENT;
        // Stop for a moment, or a script could not halt them.
        state[WAIT_FRAMES] = IsCyclist(obj) ? 2 : 3;
    }
    if (state[WAIT_FRAMES]) {
        state[WAIT_FRAMES]--;
        return;
    }
    if (IsHeadbutter(Role(obj)) || IsFisher(Role(obj))) {
        LureWild(obj);
        return;
    }
    if (IsSearcher(Role(obj))) {
        if (!state[PHASE_LEFT]) {
            if (StartBattle(obj))
                return;
            // Not near the player, or no room. Try again in a few steps.
            state[PHASE_LEFT] = 1 + (gf_rand() >> 13);
        }
        SearchGrass(obj);
        return;
    }

    if (state[LINE] % OTHER_MAP >= sMaps[state[LINE] / OTHER_MAP].lineCount || state[COUNT] > MAX_STEPS)
        return;
    LocalMapObject *mon = Partner(obj);
    BOOL throughDoor = FALSE;
    int dir;
    if (state[COUNT]) {
        int next = state[COUNT] - 1;
        dir = (state[STEPS + next / 4] >> next % 4 * 2) & 3;
    } else {
        LineTile tile = FirstTile(state[LINE]);
        while (tile.index < state[AIM] && NextTile(&tile))
            ;
        if (obj->xCurr == tile.x && obj->yCurr == tile.z) {
            if (!NextTile(&tile)) {
                if (Line(state[LINE])->toDoor)
                    GoInside(obj, mon);
                else
                    ChangeMap(obj);
                return;
            }
            state[AIM] = tile.index;
        }
        throughDoor = Line(state[LINE])->toDoor && !tile.left && !tile.part[1];
        dir = obj->xCurr == tile.x ? (obj->yCurr > tile.z ? NORTH : SOUTH)
                                   : (obj->xCurr > tile.x ? WEST : EAST);
    }
    // A ledge itself is impassable. Check the landing instead.
    int x = obj->xCurr + sDX[dir], z = obj->yCurr + sDZ[dir];
    BOOL jump = IsLedge(obj, x, z, dir);
    u32 collision = jump ? CheckTile(obj, x + sDX[dir], z + sDZ[dir]) : CheckTile(obj, x, z);
    // Doors of buildings are solid. Only people are in the way there.
    if (throughDoor)
        collision &= 4;
    if (collision && (jump || !CanSwap(mon, collision, x, z))) {
        Runner_SetFacing(obj, dir);
        // Try less often the longer this takes.
        state[WAIT_FRAMES] = 4 + obj->id - FIRST_ID + 2 * state[BLOCKED];
        // Map sections outside the loaded area can fail terrain checks.
        // Wait for them to load instead of repeatedly searching empty space.
        if (!(collision & 4) && !state[COUNT])
            return;
        if (state[BLOCKED] < 12)
            state[BLOCKED]++;
        if (state[BLOCKED] < 2)
            return;
        LineTile door = FirstTile(state[LINE]);
        BOOL inDoorway = Line(state[LINE])->fromDoor && obj->xCurr == door.x && obj->yCurr == door.z;
        // Every line may lead through the blocked spot. Wait there for a while
        // before turning back, which also lets two runners out of a dead end.
        if (FindPass(obj, mon, dir, OWN_LINE)) {
            state[WAIT_FRAMES] = 0;
            state[BLOCKED] = 0;
        } else if (inDoorway) {
            // The player may want to use the door.
            if (state[BLOCKED] >= 4)
                GoInside(obj, mon);
        } else if ((state[BLOCKED] >= 4 && FindPass(obj, mon, dir, OPEN_LINE))
            || (state[BLOCKED] >= 12 && FindPass(obj, mon, dir, TURN_BACK))) {
            state[WAIT_FRAMES] = 0;
            state[BLOCKED] = 0;
        }
        return;
    }
    Follow(obj, mon);
    state[BLOCKED] = 0;
    if (state[COUNT])
        state[COUNT]--;
    else if (jump)
        state[AIM]++; // from the ledge to the landing
    state[TRAINER_DONE] = 0;
    RunStep(obj, dir, jump);
}
