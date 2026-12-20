// Overlay 53, state 103. Oak's graphics and save are live, but the field isn't.
#include "system.h"
#include "window.h"
#include "sound.h"
#include "constants/file.h"
#include "constants/species.h"
#include "constants/sndseq.h"

extern int LONG_CALL OakDialog(void *oak, int message, int autoAdvance);
extern void *LONG_CALL SavArray_Flags_get(void *save);
extern u32 LONG_CALL SetScriptVarPassSave(void *state, u16 var, u16 value);

enum { INTRO, PICKING, FAREWELL };
enum { CITY, GRASS, FIRE, WATER, REVIEW };
enum {
    INTRO_PROMPT = 63, TITLE_CITY, JOHTO, KANTO, TITLE_GRASS, TITLE_FIRE, TITLE_WATER,
    TITLE_REVIEW, BACK, CONFIRM, HOME_LABEL, GRASS_LABEL, FIRE_LABEL, WATER_LABEL,
    CITY_HELP, PICK_HELP, REVIEW_HELP
};
enum { CITY_VAR = 0x4031, STARTER_VAR = 0x4030 };
enum { TILE_COUNT = 32 * 24, ICON_SIZE = 512, UI = 12 };
enum { INK = 1, SHADOW, WHITE, SEA, SKY, GOLD, GRASS_GREEN, FIRE_RED, WATER_BLUE, NAVY, PALE };
#define DISPLAY (*(vu32 *)0x04001000)
#define BG0 (*(vu16 *)0x04001008)
#define BLEND (*(vu16 *)0x04001050)
#define PALETTE ((vu16 *)0x05000400)
#define MAP ((vu16 *)0x0620F800)
#define TILES ((vu16 *)0x06210000)

static const u16 species[3][4] = {
    { SPECIES_BULBASAUR, SPECIES_CHIKORITA, SPECIES_TREECKO, SPECIES_TURTWIG },
    { SPECIES_CHARMANDER, SPECIES_CYNDAQUIL, SPECIES_TORCHIC, SPECIES_CHIMCHAR },
    { SPECIES_SQUIRTLE, SPECIES_TOTODILE, SPECIES_MUDKIP, SPECIES_PIPLUP },
};
static const u16 colors[16] = {
    0, RGB(3,6,10), RGB(21,25,27), RGB(31,31,31), RGB(4,14,17),
    RGB(22,29,29), RGB(31,24,7), RGB(4,16,8), RGB(22,6,3), RGB(4,11,23),
    RGB(3,7,12), RGB(30,29,22)
};

// Private overlay BSS, reset each time a new game starts. Bank C is assigned
// to sub BG by Oak. Preserve the map, tiles, and palette for the closing fade.
static struct {
    int phase, page, choice[4], review, editing;
    u32 display;
    u16 control, blend;
    struct Window window;
    MsgData *oak, *mom;
    String *text;
    u16 savedPalette[256], savedMap[TILE_COUNT], savedTiles[TILE_COUNT * 16];
    u16 canvas[TILE_COUNT * 16];
    u16 map[TILE_COUNT];
    u16 icons[3][4][ICON_SIZE / 2];
    u8 fill[3][4], edge[3][4];
} ui;

static void Rect(int x, int y, int w, int h, int color)
{
    FillWindowPixelRect(&ui.window, color, x, y, w, h);
}

static void Card(int x, int y, int width, int height, int selected)
{
    int border = selected ? GOLD : SEA;
    Rect(x + 2, y, width - 4, height, border);
    Rect(x, y + 2, width, height - 4, border);
    Rect(x + 2, y + 2, width - 4, height - 4, selected ? PALE : WHITE);
}

static void Label(MsgData *bank, int id, int center, int y, int dark)
{
    ReadMsgDataIntoString(bank, id, ui.text);
    int x = FontID_String_GetCenterAlignmentX(1, ui.text, 0, center * 2);
    AddTextPrinterParameterizedWithColor(&ui.window, 1, ui.text, x, y, 0xFF,
        dark ? 0x030A00 : 0x010200, NULL);
}

static void Starter(int type, int pick, int x, int y, int nameX, int nameY)
{
    // Each tile has one palette. Use two spare icon colors for the card
    // underneath so transparent pixels preserve both fill and border.
    int bank = type * 4 + pick;
    int selected = ui.page == REVIEW ? ui.review == type + 1 : ui.choice[ui.page] == pick;
    int fill = ui.fill[type][pick], edge = ui.edge[type][pick];
    PALETTE[bank * 16 + fill] = colors[selected ? PALE : WHITE];
    PALETTE[bank * 16 + edge] = colors[selected ? GOLD : SEA];
    for (int row = 0; row < 4; row++) {
        int tile = (y / 8 + row) * 32 + x / 8;
        for (int i = 0; i < 64; i++) {
            u16 pixels = ui.icons[type][pick][row * 64 + i];
            u16 card = ui.canvas[tile * 16 + i];
            for (int shift = 0; shift < 16; shift += 4) {
                if (((pixels >> shift) & 15) == 0) {
                    int bg = (card >> shift) & 15;
                    // Transparent index zero exposes the sky between review rows.
                    if (bg != SKY)
                        pixels |= (bg == SEA || bg == GOLD ? edge : fill) << shift;
                }
            }
            ui.canvas[tile * 16 + i] = pixels;
        }
        for (int i = 0; i < 4; i++)
            ui.map[tile + i] = (tile + i) | (bank << 12);
    }
    static const u8 first[] = { 25, 22, 28, 31 }; // Mom's bank lists Johto first.
    Label(ui.mom, first[pick] + type, nameX, nameY, 0);
}

static void Draw(void)
{
    for (int i = 0; i < TILE_COUNT; i++)
        ui.map[i] = i | (UI << 12);
    FillWindowPixelBuffer(&ui.window, SKY);
    int page = ui.page;
    Rect(0, 0, 256, 24, page == CITY || page == REVIEW ? SEA : GRASS_GREEN + page - 1);
    Rect(0, 168, 256, 24, NAVY);
    if (page == CITY) {
        int region = ui.choice[CITY] >= 9;
        Label(ui.oak, TITLE_CITY, 128, 4, 1);
        for (int i = 0; i < 2; i++) {
            Rect(4 + i * 126, 26, 122, 18, region == i ? SEA : WHITE);
            Label(ui.oak, JOHTO + i, 65 + i * 126, 27, region == i);
        }
        for (int i = 0; i < 9; i++) {
            int x = 4 + (i & 1) * 126, y = 46 + (i / 2) * 24;
            int city = region * 9 + i;
            Card(x, y, 122, 22, ui.choice[CITY] == city);
            Label(ui.mom, 3 + city, x + 61, y + 3, 0);
        }
        if (ui.editing) {
            Label(ui.oak, BACK, 40, 172, 1);
            Label(ui.oak, PICK_HELP, 178, 172, 1);
        } else {
            Label(ui.oak, CITY_HELP, 128, 172, 1);
        }
    } else if (page != REVIEW) {
        Label(ui.oak, TITLE_GRASS + page - 1, 128, 4, 1);
        for (int i = 0; i < 4; i++) {
            int x = 4 + (i & 1) * 128, y = 28 + (i / 2) * 70;
            Card(x, y, 120, 66, i == ui.choice[page]);
            Starter(page - 1, i, x + 44, y + (i < 2 ? 4 : 6), x + 60, y + 42);
        }
        Label(ui.oak, BACK, 40, 172, 1);
        Label(ui.oak, PICK_HELP, 178, 172, 1);
    } else {
        Label(ui.oak, TITLE_REVIEW, 128, 4, 1);
        for (int i = 0; i < 4; i++) {
            int y = 24 + i * 32;
            Card(4, y + 1, 248, 31, ui.review == i);
            Label(ui.oak, HOME_LABEL + i, 42, y + 8, 0);
            if (i == CITY)
                Label(ui.mom, 3 + ui.choice[i], 168, y + 8, 0);
            else
                Starter(i - 1, ui.choice[i], 88, y, 178, y + 8);
        }
        Label(ui.oak, REVIEW_HELP, 128, 152, 0);
        Label(ui.oak, BACK, 40, 172, 1);
        Rect(112, 168, 144, 24, ui.review == 4 ? GOLD : SEA);
        Label(ui.oak, CONFIRM, 184, 172, ui.review != 4);
    }
    for (int i = 0; i < TILE_COUNT * 16; i++)
        TILES[i] = ui.canvas[i];
    for (int i = 0; i < TILE_COUNT; i++)
        MAP[i] = ui.map[i];
}

static void Open(void **oak)
{
    int heap = (int)oak[0];
    ui.oak = NewMsgDataFromNarc(MSGDATA_LOAD_DIRECT, ARC_MSG_DATA, 219, heap);
    ui.mom = NewMsgDataFromNarc(MSGDATA_LOAD_DIRECT, ARC_MSG_DATA, 545, heap);
    ui.text = String_New(48, heap);
    ui.window.bgConfig = oak[6];
    ui.window.bgId = 4;
    ui.window.width = 32;
    ui.window.height = 24;
    ui.window.pixelBuffer = ui.canvas;

    u16 iconColors[48];
    u8 banks[3][4];
    ReadFromNarcMemberByIdPair(iconColors, ARC_POKEICON, 0, 40, sizeof(iconColors));
    for (int t = 0; t < 3; t++) {
        for (int p = 0; p < 4; p++) {
            int id = species[t][p];
            ReadFromNarcMemberByIdPair(ui.icons[t][p], ARC_POKEICON, 7 + id, 48, ICON_SIZE);
            u32 pal = 0;
            ReadFromNarcMemberByIdPair(&pal, ARC_CODE_ADDONS, CODE_ADDON_ICON_PALETTES, id, 1);
            banks[t][p] = pal;
            unsigned used = 1;
            for (int i = 0; i < ICON_SIZE / 2; i++) {
                u16 pixels = ui.icons[t][p][i];
                for (int shift = 0; shift < 16; shift += 4)
                    used |= 1u << ((pixels >> shift) & 15);
            }
            // All twelve idle frames have at least two unused entries.
            for (int i = 1; i < 16; i++) {
                if (used & (1u << i))
                    continue;
                if (!ui.fill[t][p])
                    ui.fill[t][p] = i;
                else {
                    ui.edge[t][p] = i;
                    break;
                }
            }
        }
    }
    ui.control = BG0;
    ui.display = DISPLAY;
    ui.blend = BLEND;
    for (int i = 0; i < 256; i++)
        ui.savedPalette[i] = PALETTE[i];
    for (int i = 0; i < TILE_COUNT; i++)
        ui.savedMap[i] = MAP[i];
    for (int i = 0; i < TILE_COUNT * 16; i++)
        ui.savedTiles[i] = TILES[i];

    DISPLAY = 0x10000;
    BLEND = 0;
    BG0 = (31 << 8) | (4 << 2);
    for (int t = 0; t < 3; t++)
        for (int p = 0; p < 4; p++)
            for (int i = 0; i < 16; i++)
                PALETTE[(t * 4 + p) * 16 + i] = iconColors[banks[t][p] * 16 + i];
    PALETTE[0] = colors[SKY];
    for (int i = 0; i < 16; i++)
        PALETTE[UI * 16 + i] = colors[i];
    Draw();
    DISPLAY = 0x10100;
    ui.phase = PICKING;
}

static void Close(void *save)
{
    DISPLAY = 0x10000;
    for (int i = 0; i < TILE_COUNT * 16; i++)
        TILES[i] = ui.savedTiles[i];
    for (int i = 0; i < TILE_COUNT; i++)
        MAP[i] = ui.savedMap[i];
    for (int i = 0; i < 256; i++)
        PALETTE[i] = ui.savedPalette[i];
    BG0 = ui.control;
    BLEND = ui.blend;
    DISPLAY = ui.display;
    String_Delete(ui.text);
    DestroyMsgData(ui.mom);
    DestroyMsgData(ui.oak);

    // The next overlay sets the Trainer ID. Mom creates the actual party later.
    void *vars = SavArray_Flags_get(save);
    int packed = ui.choice[GRASS] | (ui.choice[FIRE] << 2) | (ui.choice[WATER] << 4);
    if (SetScriptVarPassSave(vars, CITY_VAR, ui.choice[CITY]))
        SetScriptVarPassSave(vars, STARTER_VAR, packed);
    ui.phase = FAREWELL;
}

static void ChangeRegion(void)
{
    ui.choice[CITY] += ui.choice[CITY] < 9 ? 9 : -9;
}

static void Back(void)
{
    if (ui.editing) {
        ui.choice[ui.page] = ui.editing - 1;
        ui.editing = 0;
        ui.page = REVIEW;
    } else if (ui.page > CITY) {
        ui.page--;
    }
}

static void Choose(void **oak)
{
    if (ui.page == REVIEW) {
        if (ui.review == 4) {
            Close(oak[1]);
            return;
        }
        ui.page = ui.review;
        ui.editing = ui.choice[ui.page] + 1;
    } else {
        ui.page = ui.editing ? REVIEW : ui.page + 1;
        ui.editing = 0;
        ui.review = 4;
    }
}

static void Move(int keys)
{
    if (ui.page == REVIEW) {
        if (keys & (PAD_KEY_UP | PAD_KEY_LEFT))
            ui.review = ui.review ? ui.review - 1 : 4;
        else
            ui.review = ui.review == 4 ? 0 : ui.review + 1;
    } else if (ui.page == CITY) {
        int *city = &ui.choice[CITY];
        int base = *city >= 9 ? 9 : 0;
        int pos = *city - base;
        if (keys & (PAD_BUTTON_L | PAD_BUTTON_R)) {
            ChangeRegion();
        } else if (keys & (PAD_KEY_LEFT | PAD_KEY_RIGHT)) {
            if (pos == 8 || ((pos & 1) != 0) == ((keys & PAD_KEY_RIGHT) != 0))
                ChangeRegion();
            else
                *city = base + (pos ^ 1);
        } else if (keys & PAD_KEY_UP) {
            *city = base + (pos < 2 ? 8 : pos - 2);
        } else {
            *city = base + (pos == 8 ? 0 : pos >= 6 ? 8 : pos + 2);
        }
    } else {
        ui.choice[ui.page] ^= keys & (PAD_KEY_LEFT | PAD_KEY_RIGHT) ? 1 : 2;
    }
}

static int Touch(void **oak, int x, int y)
{
    if (y >= 168 && x < 100 && (ui.page || ui.editing)) {
        Back();
    } else if (ui.page == CITY) {
        if (y >= 24 && y < 46) {
            if ((x >= 128) != (ui.choice[CITY] >= 9))
                ChangeRegion();
        } else if (y >= 46 && y < 166) {
            int row = 0;
            while (y >= 70) {
                row++;
                y -= 24;
            }
            int pos = row * 2 + (x >= 128);
            if (pos == 9)
                return 0;
            ui.choice[CITY] = (ui.choice[CITY] >= 9 ? 9 : 0) + pos;
            Choose(oak);
        } else {
            return 0;
        }
    } else if (ui.page == REVIEW) {
        if (y >= 24 && y < 152 && (y - 24) % 32 != 0)
            ui.review = (y - 24) / 32;
        else if (y >= 168 && x >= 112)
            ui.review = 4;
        else
            return 0;
        Choose(oak);
    } else if (y >= 28 && y < 164) {
        ui.choice[ui.page] = (x >= 128) + 2 * (y >= 98);
        Choose(oak);
    } else {
        return 0;
    }
    return 1;
}

__attribute__((section(".oak_entry")))
int OakChoices(void **oak, int message, int autoAdvance)
{
    if (ui.phase == FAREWELL)
        return OakDialog(oak, message, autoAdvance);
    if (ui.phase == INTRO) {
        if (OakDialog(oak, INTRO_PROMPT, 0))
            Open(oak);
        return 0;
    }

    int keys = gSystem.newKeys;
    if (gSystem.touchNew) {
        // Oak queues a simulated A for taps on the dialogue screen.
        gSystem.simulatedInputs &= ~PAD_BUTTON_A;
        if (!Touch(oak, gSystem.touchX, gSystem.touchY))
            return 0;
    } else if (keys & PAD_BUTTON_B) {
        Back();
    } else if (keys & PAD_BUTTON_A) {
        Choose(oak);
    } else if (keys & PAD_PLUS_KEY_MASK || (ui.page == CITY && (keys & (PAD_BUTTON_L | PAD_BUTTON_R)))) {
        Move(keys);
    } else {
        return 0;
    }
    PlaySE(SEQ_SE_DP_SELECT);
    if (ui.phase == PICKING)
        Draw();
    return 0;
}
