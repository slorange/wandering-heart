#include "battle.h"
#include "battle_box_picker.h"
#include "constants/buttons.h"
#include "constants/file.h"
#include "constants/sndseq.h"
#include "message.h"
#include "pokemon.h"
#include "shiny_icons.h"
#include "sound.h"
#include "sprite.h"
#include "system.h"
#include "window.h"

enum {
    PICKER_BG = 4,
    PICKER_WIDTH = 32,
    PICKER_HEIGHT = 24,
    PICKER_TILES = PICKER_WIDTH * PICKER_HEIGHT,
    PICKER_COLUMNS = 6,
    PICKER_ROWS = 5,
    PICKER_CELL_WIDTH = 40,
    PICKER_LEFT = 8,
    PICKER_BAR_HEIGHT = 24,
    PICKER_TOP = PICKER_BAR_HEIGHT,
    PICKER_ICON_SIZE = 32,
    PICKER_ROW_PITCH = 28,
    PICKER_ICON_HEIGHT = 26,
    PICKER_GRID_INSET = 3,
    PICKER_CURSOR_STROKE = 2,
    PICKER_CURSOR_EXTEND = 2,
    PICKER_CHAR_BASE = 4,
    PICKER_FOOTER = PICKER_HEIGHT * 8 - PICKER_BAR_HEIGHT,
    // Keep UI bank 11 and save/restore all borrowed sub BG banks.
    ICON_PALETTE_FIRST = 8 - SHINY_ICON_BANKS,
    ICON_PALETTE_COUNT = 3 + SHINY_ICON_BANKS,
    PICKER_PALETTE_COUNT = ICON_PALETTE_COUNT + 1,
    PICKER_UI_PALETTE = ICON_PALETTE_FIRST + ICON_PALETTE_COUNT,
    ICON_PALETTE_COLORS = 16,
    ICON_NCLR_DATA_OFFSET = 40,
    ICON_NCGR_DATA_OFFSET = 48,
};

#define SUB_BG0_CONTROL (*(volatile u16 *)0x04001008)
#define SUB_BG_PALETTE ((volatile u16 *)0x05000400)
#define PICKER_RGB(r, g, b) ((r) | ((g) << 5) | ((b) << 10))

_Static_assert(PICKER_COLUMNS * PICKER_ROWS == MONS_PER_BOX, "Box grid must fit every slot");

struct BattleBoxPicker {
    struct Window window;
    String *text;
    PCStorage *storage;
    volatile u16 *charMemory;
    u16 *bgTilemap;
    u32 hiddenPlanes;
    int box;
    int slot;
    u8 iconPalette[MONS_PER_BOX];
    u16 savedBgControl;
    u16 savedPalette[PICKER_PALETTE_COUNT * ICON_PALETTE_COLORS];
    u16 savedUnfaded[PICKER_PALETTE_COUNT * ICON_PALETTE_COLORS];
    u16 savedFaded[PICKER_PALETTE_COUNT * ICON_PALETTE_COLORS];
    u16 savedBackdrop[3];
    u16 *unfaded;
    u16 *faded;
    u16 tilemap[PICKER_TILES];
    u16 tiles[PICKER_TILES * 32];
};

extern void *LONG_CALL Heap_Alloc(u32 heap, u32 size);

extern void LONG_CALL CopyPokemonToPokemon(const struct PartyPokemon *from, struct PartyPokemon *to);

struct ExpHeapFreeBlock {
    u32 signatureAndFlags;
    u32 size;
    struct ExpHeapFreeBlock *previous;
    struct ExpHeapFreeBlock *next;
};

static BOOL BattleBoxPicker_AllocDisplaced(u32 size)
{
    if (gBattleBoxRoster.displaced != NULL)
        return TRUE;

    // The main heap survives overlay swaps and battle teardown. The native
    // allocator can reset the game on failure, so check a contiguous block
    // including its 16-byte heap header while interrupts are disabled.
    u32 irq = OS_DisableInterrupts();
    const u8 *heap = sHeapInfo.heapHandles[sHeapInfo.heapIdxs[HEAPID_MAIN_HEAP]];
    const struct ExpHeapFreeBlock *block = *(const struct ExpHeapFreeBlock *const *)(heap + 0x24);
    for (; block != NULL; block = block->next) {
        if (block->size >= size + 0x10) {
            gBattleBoxRoster.displaced = Heap_Alloc(HEAPID_MAIN_HEAP, size);
            break;
        }
    }
    OS_RestoreInterrupts(irq);
    return gBattleBoxRoster.displaced != NULL;
}

static struct BoxPokemon *BattleBoxPicker_BoxOccupant(PCStorage *storage, int box, int slot, int *origin)
{
    *origin = -1;
    for (int i = 0; i < 6; i++) {
        if (!gBattleBoxRoster.loans[i].used || gBattleBoxRoster.loans[i].fieldOrigin >= 0 || gBattleBoxRoster.loans[i].box != box || gBattleBoxRoster.loans[i].boxSlot != slot)
            continue;
        if (gBattleBoxRoster.boxOccupant[i] >= 0) {
            *origin = gBattleBoxRoster.boxOccupant[i];
            return &gBattleBoxRoster.displaced[*origin].box;
        }
        return NULL;
    }
    return PCStorage_GetMonByIndexPair(storage, box, slot);
}

static int BattleBoxPicker_Preview(struct BattleBoxSpikeMenuArgs *args, PCStorage *storage, int box, int boxSlot)
{
    struct BattleSystem *battle = args->battle;
    struct Party *party = BattleWorkPokePartyGet(battle, BATTLER_PLAYER);
    int slot = party->count;
    int selection = args->displayParty->count;
    int capacity = NELEMS(party->members);

    if (storage == NULL || battle->storage != storage || slot < 1 || slot > capacity
        || slot != selection
        || args->displayParty == party)
        return -1;

    BOOL full = slot == capacity;
    int active = battle->sp->sel_mons_no[BATTLER_PLAYER];
    BattleBoxSpike_RecordSendOut(battle, BATTLER_PLAYER, active);
    if (full) {
        do {
            slot--;
        } while (slot >= 0 && (slot == active || gBattleBoxRoster.loans[slot].used || (gBattleBoxRoster.entered & (1U << slot))));
        if (slot < 0)
            return -1;
        for (selection = 0; selection < capacity; selection++) {
            if (args->slotMap[selection] == slot)
                break;
        }
        if (selection == capacity)
            return -1;
    } else if (selection >= args->displayParty->maxPossibleCount) {
        return -1;
    }

    int origin;
    struct BoxPokemon *boxed = BattleBoxPicker_BoxOccupant(storage, box, boxSlot, &origin);
    if (boxed == NULL || !GetBoxMonData(boxed, MON_DATA_SPECIES_EXISTS, NULL)
        || GetBoxMonData(boxed, MON_DATA_IS_EGG, NULL) || boxed->checksum_fail)
        return -1;

    if (full && !BattleBoxPicker_AllocDisplaced(sizeof(*gBattleBoxRoster.displaced) * capacity))
        return -1;

    struct PartyPokemon candidate;
    memset(&candidate, 0, sizeof(candidate));
    if (origin >= 0)
        CopyPokemonToPokemon(&gBattleBoxRoster.displaced[origin], &candidate);
    else
        CopyBoxPokemonToPokemon(boxed, &candidate);
    if (full) {
        struct PartyPokemon *row = Party_GetMonByIndex(args->displayParty, selection);
        CopyPokemonToPokemon(row, &gBattleBoxRoster.previewOriginal);
        CopyPokemonToPokemon(&candidate, row);
    } else if (!Party_AddMon(args->displayParty, &candidate)) {
        return -1;
    }
    gBattleBoxRoster.previousSelection = args->selection;
    gBattleBoxRoster.previousSlotMap = args->slotMap[selection];
    args->slotMap[selection] = slot;
    gBattleBoxRoster.previewRow = selection;
    gBattleBoxRoster.previewSlot = slot;
    gBattleBoxRoster.previewOrigin = origin;
    gBattleBoxRoster.previewReplacesRow = full;
    gBattleBoxRoster.browseBox = box;
    gBattleBoxRoster.browseSlot = boxSlot;
    return selection;
}

static void BattleBoxPicker_Draw(void);

// Overlay 8 owns the sub-engine BG0 character memory and its 32x32 text map.
// Keep its backing data intact so the stock party and action screens can resume.
static BOOL BattleBoxPicker_Open(u32 heap, const struct Window *prompt,
    const struct BattleBoxPaletteBuffer *paletteBuffers, PCStorage *storage, int box, int slot)
{
    u16 control = SUB_BG0_CONTROL;
    if (prompt->bgId != PICKER_BG || prompt->pixelBuffer == NULL || (control & 0xC080))
        return FALSE;

    // Each native BgConfig layer is 0x2C bytes, with its tilemap pointer at offset 8.
    u16 *tilemap = *(u16 **)((u8 *)prompt->bgConfig + 8 + PICKER_BG * 0x2C);
    if (tilemap == NULL)
        return FALSE;

    // The battle palette manager uploads its faded buffer during VBlank.
    const struct BattleBoxPaletteBuffer *subBg = &paletteBuffers[1];
    int paletteOffset = ICON_PALETTE_FIRST * ICON_PALETTE_COLORS;
    if (subBg->unfaded == NULL || subBg->faded == NULL
        || subBg->size < (paletteOffset + PICKER_PALETTE_COUNT * ICON_PALETTE_COLORS) * sizeof(u16))
        return FALSE;

    struct BattleBoxPicker *picker = Heap_Alloc(heap, sizeof(*picker));
    if (picker == NULL)
        return FALSE;
    picker->text = String_New(48, heap);
    if (picker->text == NULL) {
        Heap_Free(picker);
        return FALSE;
    }
    WindowTemplate template = {PICKER_BG, 0, 0, PICKER_WIDTH, PICKER_HEIGHT, PICKER_UI_PALETTE, 0};
    memset(&picker->window, 0, sizeof(picker->window));
    AddWindow(prompt->bgConfig, &picker->window, &template);
    if (picker->window.pixelBuffer == NULL) {
        String_Delete(picker->text);
        Heap_Free(picker);
        return FALSE;
    }

    picker->charMemory = (volatile u16 *)(0x06200000 + PICKER_CHAR_BASE * 0x4000);
    picker->savedBgControl = control;
    picker->bgTilemap = tilemap;
    memcpy(picker->tilemap, tilemap, sizeof(picker->tilemap));
    for (unsigned i = 0; i < NELEMS(picker->tiles); i++)
        picker->tiles[i] = picker->charMemory[i];
    volatile u16 *subPalette = SUB_BG_PALETTE + paletteOffset;
    picker->unfaded = subBg->unfaded;
    picker->faded = subBg->faded;
    for (unsigned i = 0; i < NELEMS(picker->savedPalette); i++) {
        picker->savedPalette[i] = subPalette[i];
        picker->savedUnfaded[i] = picker->unfaded[paletteOffset + i];
        picker->savedFaded[i] = picker->faded[paletteOffset + i];
    }
    picker->savedBackdrop[0] = SUB_BG_PALETTE[0];
    picker->savedBackdrop[1] = picker->unfaded[0];
    picker->savedBackdrop[2] = picker->faded[0];
    picker->hiddenPlanes = SUB_DISPLAY_CONTROL & PICKER_HIDDEN_PLANES;
    SUB_DISPLAY_CONTROL &= ~PICKER_HIDDEN_PLANES;
    // Use an 8bpp screen so neighboring scanlines can use different icon palettes.
    SUB_BG0_CONTROL = (control & ~(15 << 2)) | (PICKER_CHAR_BASE << 2) | (1 << 7);
    picker->storage = storage;
    picker->box = box >= 0 ? box : storage->curBox;
    if (picker->box < 0 || picker->box >= NUM_PC_BOXES)
        picker->box = 0;
    picker->slot = slot;
    gBattleBoxPicker = picker;
    BattleBoxPicker_Draw();
    return TRUE;
}

static void BattleBoxPicker_Close(u32 *actionPlanes)
{
    struct BattleBoxPicker *picker = gBattleBoxPicker;
    void *bgConfig = picker->window.bgConfig;
    u32 savedPlanes = (SUB_DISPLAY_CONTROL & SUB_DISPLAY_BG0) | picker->hiddenPlanes;
    SUB_DISPLAY_CONTROL &= ~SUB_DISPLAY_BG0;
    for (unsigned i = 0; i < NELEMS(picker->tiles); i++)
        picker->charMemory[i] = picker->tiles[i];
    for (unsigned i = 0; i < NELEMS(picker->savedPalette); i++) {
        int index = ICON_PALETTE_FIRST * ICON_PALETTE_COLORS + i;
        picker->unfaded[index] = picker->savedUnfaded[i];
        picker->faded[index] = picker->savedFaded[i];
        SUB_BG_PALETTE[index] = picker->savedPalette[i];
    }
    picker->unfaded[0] = picker->savedBackdrop[1];
    picker->faded[0] = picker->savedBackdrop[2];
    SUB_BG_PALETTE[0] = picker->savedBackdrop[0];
    LoadRectToBgTilemapRect(bgConfig, PICKER_BG, picker->tilemap, 0, 0, PICKER_WIDTH, PICKER_HEIGHT);
    // Restore the visible map before switching from the picker's 8bpp tiles
    // back to 4bpp. A scheduled upload leaves the old map live until VBlank.
    u32 screenOffset = ((picker->savedBgControl >> 8) & 31) * 0x800;
    volatile u16 *screen = (volatile u16 *)(0x06200000 + screenOffset);
    for (unsigned i = 0; i < NELEMS(picker->tilemap); i++)
        screen[i] = picker->tilemap[i];
    SUB_BG0_CONTROL = picker->savedBgControl;
    if (actionPlanes != NULL)
        *actionPlanes = savedPlanes;
    else
        SUB_DISPLAY_CONTROL = (SUB_DISPLAY_CONTROL & ~SUB_DISPLAY_PLANES) | savedPlanes;
    RemoveWindow(&picker->window);
    String_Delete(picker->text);
    Heap_Free(picker);
    gBattleBoxPicker = NULL;
}

static void BattleBoxPicker_Print(int x, int y, u32 colors)
{
    AddTextPrinterParameterizedWithColor(&gBattleBoxPicker->window, 1, gBattleBoxPicker->text, x, y, 0xFF, colors, NULL);
}

static void BattleBoxPicker_Label(const char *label, int x, int y)
{
    // English letters and digits are contiguous in the game's text encoding.
    u16 encoded[32];
    int i = 0;
    for (; label[i] && i < 31; i++) {
        char c = label[i];
        if (c >= 'A' && c <= 'Z')
            encoded[i] = 0x12B + c - 'A';
        else if (c >= 'a' && c <= 'z')
            encoded[i] = 0x145 + c - 'a';
        else
            encoded[i] = 0x1DE;
    }
    encoded[i] = 0xFFFF;
    CopyU16ArrayToString(gBattleBoxPicker->text, encoded);
    BattleBoxPicker_Print(x, y, 0x090A06);
}

static void BattleBoxPicker_SetTheme(u8 wallpaper)
{
    static const u16 wallColors[] = {
        PICKER_RGB(25, 29, 22), PICKER_RGB(25, 27, 30), PICKER_RGB(30, 27, 19), PICKER_RGB(28, 28, 19),
        PICKER_RGB(27, 25, 22), PICKER_RGB(30, 24, 20), PICKER_RGB(27, 30, 31), PICKER_RGB(25, 24, 28),
        PICKER_RGB(30, 29, 22), PICKER_RGB(23, 28, 30), PICKER_RGB(24, 29, 27), PICKER_RGB(26, 29, 31),
        PICKER_RGB(30, 25, 26), PICKER_RGB(25, 27, 28), PICKER_RGB(28, 27, 30), PICKER_RGB(28, 29, 27),
        PICKER_RGB(31, 25, 26), PICKER_RGB(27, 25, 30), PICKER_RGB(27, 29, 24), PICKER_RGB(29, 28, 21),
        PICKER_RGB(28, 30, 31), PICKER_RGB(28, 26, 31), PICKER_RGB(31, 29, 21), PICKER_RGB(30, 27, 28),
    };
    unsigned theme = wallpaper;
    if (wallpaper >= BONUS_WALLPAPER_MIN && wallpaper < BONUS_WALLPAPER_MAX)
        theme = DEFAULT_WALLPAPER_MAX + wallpaper - BONUS_WALLPAPER_MIN;
    else if (wallpaper >= DEFAULT_WALLPAPER_MAX)
        theme = WALLPAPER_SIMPLE;
    u16 backdrop = wallColors[theme];
    u16 palettes[PICKER_PALETTE_COUNT * ICON_PALETTE_COLORS] = {0};
    ReadFromNarcMemberByIdPair(palettes, ARC_POKEICON, PokeIconPalArcIndexGet(), ICON_NCLR_DATA_OFFSET,
        3 * ICON_PALETTE_COLORS * sizeof(u16));
    ReadFromNarcMemberByIdPair(palettes + 3 * ICON_PALETTE_COLORS, ARC_POKEICON,
        SHINY_ICON_DIRECTORY, 0, SHINY_ICON_BYTES);
    u16 ui[ICON_PALETTE_COLORS] = {
        0, PICKER_RGB(6, 8, 12), PICKER_RGB(16, 18, 19), backdrop,
        PICKER_RGB(14, 19, 23), PICKER_RGB(15, 23, 30), PICKER_RGB(9, 18, 27), PICKER_RGB(6, 13, 22),
        PICKER_RGB(29, 29, 25), PICKER_RGB(31, 31, 31), PICKER_RGB(4, 10, 18),
    };
    ui[15] = palettes[15]; // Match the original dark outline across UI and icon tiles.
    memcpy(palettes + ICON_PALETTE_COUNT * ICON_PALETTE_COLORS, ui, sizeof(ui));
    for (unsigned i = 0; i < NELEMS(palettes); i++) {
        int index = ICON_PALETTE_FIRST * ICON_PALETTE_COLORS + i;
        gBattleBoxPicker->unfaded[index] = palettes[i];
        gBattleBoxPicker->faded[index] = palettes[i];
        SUB_BG_PALETTE[index] = palettes[i];
    }
    gBattleBoxPicker->unfaded[0] = backdrop;
    gBattleBoxPicker->faded[0] = backdrop;
    SUB_BG_PALETTE[0] = backdrop;
}

static int BattleBoxPicker_IconX(int slot)
{
    return PICKER_LEFT + slot % PICKER_COLUMNS * PICKER_CELL_WIDTH;
}

static int BattleBoxPicker_IconY(int slot)
{
    return PICKER_TOP + PICKER_GRID_INSET + slot / PICKER_COLUMNS * PICKER_ROW_PITCH;
}

static u8 *BattleBoxPicker_TileScanline(u8 *tiles, int width, int tileX, int y)
{
    return tiles + ((y / 8) * width + tileX) * 32 + (y % 8) * 4;
}

static void BattleBoxPicker_DrawIcon(int slot, struct BoxPokemon *mon)
{
    if (mon == NULL || !GetBoxMonData(mon, MON_DATA_SPECIES_EXISTS, NULL))
        return;

    u32 species = GetBoxMonData(mon, MON_DATA_SPECIES, NULL);
    BOOL egg = GetBoxMonData(mon, MON_DATA_IS_EGG, NULL) || mon->checksum_fail;
    u32 form = egg ? 0 : GetBoxMonData(mon, MON_DATA_FORM, NULL);
    u32 member = PokeIconIndexGetByMonsNumber(species, egg, form);
    struct ShinyIconEntry entry;
    u32 palette;
    if (ShinyIcon_Lookup(mon, member, &entry)) {
        member = entry.member;
        palette = 3 + entry.bank;
    } else {
        palette = GetMonIconPalette(species, form, egg);
    }
    if (palette >= ICON_PALETTE_COUNT)
        return;

    // The first frame has 16 row-major 4bpp tiles. Transparent pixels reveal the box backdrop.
    u8 tiles[PICKER_ICON_SIZE * PICKER_ICON_SIZE / 2];
    ReadFromNarcMemberByIdPair(tiles, ARC_POKEICON, member, ICON_NCGR_DATA_OFFSET, sizeof(tiles));
    int first = PICKER_ICON_SIZE;
    int last = -1;
    for (int line = 0; line < PICKER_ICON_SIZE; line++) {
        for (int col = 0; col < PICKER_ICON_SIZE / 8; col++) {
            u8 *src = BattleBoxPicker_TileScanline(tiles, PICKER_ICON_SIZE / 8, col, line);
            if (src[0] || src[1] || src[2] || src[3]) {
                if (first > line)
                    first = line;
                last = line;
                break;
            }
        }
    }
    int height = last - first + 1;
    if (height <= 0)
        return;
    int visible = height < PICKER_ICON_HEIGHT ? height : PICKER_ICON_HEIGHT;
    int x = BattleBoxPicker_IconX(slot);
    int y = BattleBoxPicker_IconY(slot);
    FillWindowPixelRect(&gBattleBoxPicker->window, 0, x, y, PICKER_ICON_SIZE, PICKER_ICON_HEIGHT);
    int top = y + (PICKER_ICON_HEIGHT - visible) / 2;
    for (int line = 0; line < visible; line++) {
        int input = first + line * (height - 1) / (visible > 1 ? visible - 1 : 1);
        for (int col = 0; col < PICKER_ICON_SIZE / 8; col++) {
            u8 *dest = BattleBoxPicker_TileScanline(gBattleBoxPicker->window.pixelBuffer, PICKER_WIDTH, x / 8 + col, top + line);
            u8 *src = BattleBoxPicker_TileScanline(tiles, PICKER_ICON_SIZE / 8, col, input);
            memcpy(dest, src, 4);
        }
    }
    gBattleBoxPicker->iconPalette[slot] = ICON_PALETTE_FIRST + palette;
}

static void BattleBoxPicker_Upload(void)
{
    struct BattleBoxPicker *picker = gBattleBoxPicker;
    int cursorLeft = BattleBoxPicker_IconX(picker->slot) - PICKER_CURSOR_STROKE;
    int cursorRight = cursorLeft + PICKER_ICON_SIZE + 2 * PICKER_CURSOR_STROKE;
    int cursorTop = BattleBoxPicker_IconY(picker->slot) - PICKER_CURSOR_EXTEND;
    int cursorBottom = cursorTop + PICKER_ICON_HEIGHT + 2 * PICKER_CURSOR_EXTEND;
    int cursorInk = PICKER_UI_PALETTE * 16 + 15;

    // The native window is a 4bpp canvas. Expand each scanline into 8bpp VRAM
    // using the palette of the icon covering it, then composite the cursor.
    for (int y = 0; y < PICKER_HEIGHT * 8; y++) {
        int offset = y - PICKER_TOP - PICKER_GRID_INSET;
        int row = offset / PICKER_ROW_PITCH;
        BOOL inIconRow = offset >= 0 && row < PICKER_ROWS && offset % PICKER_ROW_PITCH < PICKER_ICON_HEIGHT;
        BOOL inCursor = y >= cursorTop && y < cursorBottom;
        BOOL cursorEdge = inCursor
            && (y < cursorTop + PICKER_CURSOR_STROKE || y >= cursorBottom - PICKER_CURSOR_STROKE);
        for (int tx = 0; tx < PICKER_WIDTH; tx++) {
            int x = tx * 8;
            int palette = PICKER_UI_PALETTE;
            if (inIconRow && x >= PICKER_LEFT && x < PICKER_LEFT + PICKER_COLUMNS * PICKER_CELL_WIDTH) {
                int col = (x - PICKER_LEFT) / PICKER_CELL_WIDTH;
                int iconPalette = picker->iconPalette[row * PICKER_COLUMNS + col];
                if (iconPalette != 0 && (x - PICKER_LEFT) % PICKER_CELL_WIDTH < PICKER_ICON_SIZE)
                    palette = iconPalette;
            }
            u8 *src = BattleBoxPicker_TileScanline(picker->window.pixelBuffer, PICKER_WIDTH, tx, y);
            volatile u16 *dest = picker->charMemory + ((y / 8) * PICKER_WIDTH + tx) * 32 + (y % 8) * 4;
            for (int pair = 0; pair < 4; pair++, x += 2) {
                int low = src[pair] & 15;
                int high = src[pair] >> 4;
                if (low)
                    low += palette * 16;
                if (high)
                    high += palette * 16;
                // Both cursor edges are even-aligned, as are VRAM writes.
                if (inCursor && x >= cursorLeft && x < cursorRight
                    && (cursorEdge || x < cursorLeft + PICKER_CURSOR_STROKE || x >= cursorRight - PICKER_CURSOR_STROKE))
                    low = high = cursorInk;
                dest[pair] = low | (high << 8);
            }
        }
    }
    for (int i = 0; i < PICKER_TILES; i++)
        picker->bgTilemap[i] = i;
    ScheduleBgTilemapBufferTransfer(picker->window.bgConfig, PICKER_BG);
}

static void BattleBoxPicker_Button(int x, int y, int width, const char *label, int labelX)
{
    struct Window *window = &gBattleBoxPicker->window;
    FillWindowPixelRect(window, 1, x, y, width, PICKER_BAR_HEIGHT);
    FillWindowPixelRect(window, 6, x + 1, y + 1, width - 2, PICKER_BAR_HEIGHT - 2);
    BattleBoxPicker_Label(label, x + labelX, y + 4);
    // Only shade fill pixels. The printer also draws its background color
    // between glyphs, so drawing the bevel first would leave visible gaps.
    for (int line = 0; line < PICKER_BAR_HEIGHT; line++) {
        if (line >= 3 && line < PICKER_BAR_HEIGHT - 3)
            continue;
        int py = y + line;
        int shade = line == 0 || line == PICKER_BAR_HEIGHT - 1 ? 1 : line < 3 ? 5 : 7;
        for (int px = x + 1; px < x + width - 1; px++) {
            u8 *byte = (u8 *)window->pixelBuffer
                + ((py / 8) * PICKER_WIDTH + px / 8) * 32 + (py % 8) * 4 + (px % 8) / 2;
            int shift = (px % 2) * 4;
            if (((*byte >> shift) & 15) == 6)
                *byte = (*byte & ~(15 << shift)) | (shade << shift);
        }
    }
}

static void BattleBoxPicker_Draw(void)
{
    struct BattleBoxPicker *picker = gBattleBoxPicker;
    PCStorage *storage = picker->storage;
    struct Window *window = &picker->window;
    BattleBoxPicker_SetTheme(storage->wallpapers[picker->box]);
    FillWindowPixelBuffer(window, 4);
    FillWindowPixelRect(window, 8, 33, 1, 190, PICKER_BAR_HEIGHT - 2);
    FillWindowPixelRect(window, 3, 2, PICKER_TOP, 252, PICKER_FOOTER - PICKER_TOP);
    BattleBoxPicker_Button(2, 0, 29, "L", 11);
    BattleBoxPicker_Button(225, 0, 29, "R", 11);

    u16 name[BOX_NAME_LENGTH + 1];
    memcpy(name, storage->box_names[picker->box], BOX_NAME_LENGTH * sizeof(u16));
    name[BOX_NAME_LENGTH] = 0xFFFF;
    CopyU16ArrayToString(picker->text, name);
    BattleBoxPicker_Print(34 + FontID_String_GetCenterAlignmentX(1, picker->text, 0, 188), 4, 0x010208);

    memset(picker->iconPalette, 0, sizeof(picker->iconPalette));
    for (int i = 0; i < MONS_PER_BOX; i++) {
        int origin;
        BattleBoxPicker_DrawIcon(i, BattleBoxPicker_BoxOccupant(storage, picker->box, i, &origin));
    }

    BattleBoxPicker_Button(2, PICKER_FOOTER, 74, "A Select", 8);
    BattleBoxPicker_Button(190, PICKER_FOOTER, 64, "B Back", 9);
    BattleBoxPicker_Upload();
}

static int BattleBoxPicker_Input(struct BattleBoxSpikeMenuArgs *args, u32 *actionPlanes)
{
    struct BattleBoxPicker *picker = gBattleBoxPicker;
    int keys = gSystem.newKeys;
    int touchX = gSystem.touchX;
    int touchY = gSystem.touchY;
    BOOL touch = gSystem.touchNew;
    if ((keys & (PAD_BUTTON_B | PAD_BUTTON_X)) || (touch && touchY >= PICKER_FOOTER && touchX >= 190)) {
        BattleBoxPicker_Close(NULL);
        PlaySE(SEQ_SE_DP_SELECT);
        return BATTLE_BOX_PICKER_CLOSED;
    }

    int box = picker->box;
    int slot = picker->slot;
    BOOL select = (keys & PAD_BUTTON_A) != 0 || (touch && touchY >= PICKER_FOOTER && touchX < 76);
    if ((keys & PAD_BUTTON_L) || (touch && touchY < PICKER_TOP && touchX < 32))
        box = (box + NUM_PC_BOXES - 1) % NUM_PC_BOXES;
    else if ((keys & PAD_BUTTON_R) || (touch && touchY < PICKER_TOP && touchX >= 224))
        box = (box + 1) % NUM_PC_BOXES;
    else if (touch && touchY >= PICKER_TOP && touchY < PICKER_FOOTER
        && touchX >= PICKER_LEFT && touchX < PICKER_LEFT + PICKER_COLUMNS * PICKER_CELL_WIDTH) {
        int row = (touchY - PICKER_TOP - PICKER_GRID_INSET / 2) / PICKER_ROW_PITCH;
        if (row >= PICKER_ROWS)
            row = PICKER_ROWS - 1;
        slot = row * PICKER_COLUMNS + (touchX - PICKER_LEFT) / PICKER_CELL_WIDTH;
        select = TRUE;
    } else if (keys & PAD_KEY_LEFT)
        slot = (slot + MONS_PER_BOX - 1) % MONS_PER_BOX;
    else if (keys & PAD_KEY_RIGHT)
        slot = (slot + 1) % MONS_PER_BOX;
    else if (keys & PAD_KEY_UP)
        slot = (slot + MONS_PER_BOX - PICKER_COLUMNS) % MONS_PER_BOX;
    else if (keys & PAD_KEY_DOWN)
        slot = (slot + PICKER_COLUMNS) % MONS_PER_BOX;

    if (select) {
        int selection = BattleBoxPicker_Preview(args, picker->storage, box, slot);
        if (selection >= 0) {
            BattleBoxPicker_Close(actionPlanes);
            return selection;
        }
        PlaySE(SEQ_SE_DP_CUSTOM06);
    }

    if (box != picker->box) {
        picker->box = box;
        picker->slot = slot;
        BattleBoxPicker_Draw();
    } else if (slot != picker->slot) {
        picker->slot = slot;
        BattleBoxPicker_Upload();
    }
    return BATTLE_BOX_PICKER_ACTIVE;
}

const struct BattleBoxPickerApi gBattleBoxPickerApi
    __attribute__((section(".battle_box_picker_api"), used)) = {
    .open = BattleBoxPicker_Open,
    .input = BattleBoxPicker_Input,
    .close = BattleBoxPicker_Close,
};
