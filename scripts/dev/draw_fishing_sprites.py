#!/usr/bin/env python3
"""Draw the fishing sprites of living trainers from their normal ones.

Gives everyone in sPeople (src/field/route29_runner.c) a second sprite sheet in
data/graphics/overworlds/appended, numbered from LIVING_TRAINER_FISHING_GRAPHICS. The build
only uses the PNG and palette files written here, so they can be touched up by hand. Running
this again replaces them all, or only those of the given people:

    python scripts/dev/draw_fishing_sprites.py [sprite number...]
"""
from collections import Counter
from pathlib import Path
import re
import shutil
import sys

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
SHEETS = ROOT / "data/graphics/overworlds"
OUT = SHEETS / "appended"

# Colours here are the game's five bits per channel, times eight. Nearly everyone has the same skin.
SKIN, SKIN_SHADE, EDGE, BLACK = (248, 208, 184), (216, 152, 112), (120, 64, 64), (0, 0, 0)
SKINS = {SKIN, SKIN_SHADE, (216, 160, 120)}
OUTLINES = {BLACK, EDGE, (56, 56, 64), (48, 48, 48)}
ROD, ROD_END, ROD_SHADE = (240, 104, 72), (192, 56, 56), (56, 64, 64)
CLEAR = None

# People with wide arms: the first row of the arms, and the outer columns of the torso.
WIDE_ARMS = {146: (21, 9, 21), 220: (20, 9, 21), 317: (21, 9, 21), 318: (21, 9, 21), 378: (21, 9, 21),
             227: (16, 8, 22), 332: (17, 8, 22), 333: (17, 8, 22), 348: (17, 8, 22)}
# The frames of a sheet, by the direction they show. Fishing looks the same in all of them.
UP, DOWN, LEFT, RIGHT = (0, 7, 8), (9, 10, 11), (1, 2, 3), (4, 5, 6)
STAND_UP, STAND_DOWN, STAND_LEFT = 0, 9, 2


class Frame:
    def __init__(self, pixels=()):
        self.pixels = dict(pixels)

    def copy(self):
        return Frame(self.pixels)

    def __getitem__(self, tile):
        return self.pixels.get(tile, CLEAR)

    def __setitem__(self, tile, colour):
        x, y = tile
        if not (0 <= x < 32 and 0 <= y < 32):
            return
        if colour is CLEAR:
            self.pixels.pop(tile, None)
        else:
            self.pixels[tile] = colour

    def mirrored(self):
        return Frame({(31 - x, y): colour for (x, y), colour in self.pixels.items()})


def is_clothes(colour):
    return colour is not CLEAR and colour not in SKINS | OUTLINES


def brightness(colour):
    return colour[0] * 3 + colour[1] * 6 + colour[2]


def sleeve_colour(frame, hand):
    """The colour just above the hand, or the most common one on the torso."""
    xs, top = [x for x, _ in hand] or [15], min([y for _, y in hand] or [24])
    for y in (top - 1, top - 2, top - 3):
        for x in sorted(range(min(xs) - 1, max(xs) + 2), key=lambda x: abs(x - sum(xs) / len(xs))):
            if is_clothes(frame[x, y]):
                return frame[x, y]
    torso = Counter(frame[x, y] for x in range(11, 20) for y in range(22, 26) if is_clothes(frame[x, y]))
    return torso.most_common(1)[0][0] if torso else BLACK


def shade_of(frame, colour):
    """A darker version that the sprite already has, or else the outline's."""
    def hue_distance(other):
        return max(abs((other[i] - other[j]) - (colour[i] - colour[j])) for i, j in ((0, 1), (1, 2)))
    darker = [other for other in sorted(set(frame.pixels.values()))
              if is_clothes(other) and brightness(other) < brightness(colour) * .85 and hue_distance(other) < 60]
    return max(darker, key=brightness) if darker else EDGE


def draw(frame, rows):
    for y, first, colours in rows:
        for x, colour in enumerate(colours, first):
            frame[x, y] = colour


def fish_left(source):
    frame = source.copy()
    hand = [(x, y) for y in range(23, 28) for x in range(10, 20) if source[x, y] in SKINS]
    sleeve = sleeve_colour(source, hand)
    shade = shade_of(source, sleeve)
    # Cover the hanging hand with the clothes around it.
    for x, y in hand:
        near = [(abs(i - x) + 3 * abs(j - y), source[i, j])
                for i in range(9, 21) for j in range(y, 29) if is_clothes(source[i, j])]
        frame[x, y] = min(near, key=lambda item: item[0])[1] if near else BLACK
    chest = min(x for x in range(8, 18) if source[x, 23] or source[x, 24])
    chest = max(11, min(chest, 13))
    draw(frame, ((22, chest - 3, (EDGE, EDGE, BLACK, BLACK)),
                 (23, chest - 4, (EDGE, SKIN, SKIN, sleeve, sleeve, sleeve)),
                 (24, chest - 4, (EDGE, SKIN_SHADE, SKIN_SHADE, shade, shade, shade, BLACK)),
                 (25, chest - 3, (EDGE, EDGE, BLACK, BLACK, BLACK))))
    length = chest - 3
    for i in range(length):
        x, y = chest - 4 - i, 22 - i * 5 // max(1, length - 1)
        frame[x, y] = ROD_END if i in (0, length - 1) else ROD
        frame[x, y + 1] = ROD_SHADE
    return frame


def tuck_arms(source, person):
    """Remove the arms at the sides and close the outline of the torso."""
    if person in WIDE_ARMS:
        return tuck_wide_arms(source, *WIDE_ARMS[person])
    frame = source.copy()
    for y in range(22, 27):
        for columns, step in ((range(16), 1), (range(31, 15, -1), -1)):
            x = next((x for x in columns if source[x, y]), None)
            if x is None or source[x, y] not in SKINS | {EDGE}:
                continue
            while abs(x - 15) > 5 and (source[x, y] in SKINS | {EDGE} or abs(x - 15) > 6):
                frame[x, y] = CLEAR
                x += step
            frame[x - step if abs(x - 15) < 6 else x, y] = BLACK
    return frame


def tuck_wide_arms(source, top, left, right):
    frame = source.copy()
    torso = Counter(source[x, y] for y in range(23, 25) for x in range(left + 2, right - 1) if is_clothes(source[x, y]))
    fill = torso.most_common(1)[0][0] if torso else BLACK
    for y in range(top, 28):
        for x in (*range(left), *range(right + 1, 32)):
            frame[x, y] = CLEAR
        for edge, inwards in ((left, 1), (right, -1)):
            if y < 22:
                if y >= 20 or source[edge, y]:
                    frame[edge, y] = BLACK if y == 21 else CLEAR
            elif y < 26:
                frame[edge, y] = BLACK
                for x in (edge + inwards, edge + 2 * inwards):
                    if not is_clothes(frame[x, y]):
                        frame[x, y] = fill
            elif left == 9:
                frame[edge, y] = CLEAR
    return frame


def fish_down(source, person):
    frame = tuck_arms(source, person)
    sleeve = sleeve_colour(source, [(x, y) for y in range(22, 27) for x in range(5, 11) if source[x, y] in SKINS])
    shade = shade_of(source, sleeve)
    draw(frame, ((22, 10, (BLACK,)), (22, 20, (BLACK,)),
                 (23, 10, (sleeve, sleeve, BLACK)), (23, 18, (BLACK, sleeve, sleeve)),
                 (24, 10, (BLACK, shade, sleeve, EDGE, EDGE, EDGE, EDGE, EDGE, sleeve, shade, BLACK)),
                 (25, 11, (BLACK, shade, SKIN, SKIN, SKIN, SKIN, SKIN, shade, BLACK)),
                 (26, 12, (BLACK, EDGE, SKIN_SHADE, SKIN_SHADE, SKIN_SHADE, EDGE, BLACK))))
    for y in range(27, 32):
        frame[14, y] = ROD_END if y in (27, 31) else ROD
        frame[15, y] = ROD_SHADE
    return frame


def fish_up(source, person):
    """The rod sticks up from behind their head."""
    frame = Frame()
    top = min(y for y in range(32) if source[14, y])
    tip = max(0, top - 6)
    for y in range(tip, top + 1):
        frame[14, y] = ROD_END if y == tip else ROD
        frame[15, y] = ROD_SHADE
    frame.pixels.update(tuck_arms(source, person).pixels)
    return frame


def limit_colours(frames):
    """Merge similar colours until 15 are left, because colour 0 is transparent."""
    uses = Counter(colour for frame in frames for colour in frame.pixels.values())
    merged = {}
    while len(uses) > 15:
        cost, gone, kept = min(
            (sum((a - b) ** 2 for a, b in zip(gone, kept)) * uses[gone], gone, kept)
            for gone in uses for kept in uses if gone != kept and gone not in (ROD, SKIN, BLACK))
        uses[kept] += uses.pop(gone)
        merged = {old: kept if new == gone else new for old, new in merged.items()} | {gone: kept}
    for frame in frames:
        frame.pixels = {tile: merged.get(colour, colour) for tile, colour in frame.pixels.items()}
    return sorted(uses)


def read_sheet(path):
    image = Image.open(path)
    assert image.size == (32, 384) and image.mode == "P", path
    palette = image.getpalette()
    colours = [tuple(round(v * 31 / 255) * 8 for v in palette[3 * i:3 * i + 3]) for i in range(16)]
    return [Frame({(x, y): colours[image.getpixel((x, 32 * number + y))]
                   for y in range(32) for x in range(32) if image.getpixel((x, 32 * number + y))})
            for number in range(12)]


def draw_person(person, graphics, number):
    source = read_sheet(SHEETS / f"{graphics:04}.png")
    left = fish_left(source[STAND_LEFT])
    poses = {UP: fish_up(source[STAND_UP], person), DOWN: fish_down(source[STAND_DOWN], person),
             LEFT: left, RIGHT: left.mirrored()}
    colours = limit_colours(list(poses.values()))
    # An unused bright green shows through where the sheet is transparent.
    palette = [(128, 192, 120)] + colours + [BLACK] * (15 - len(colours))
    palette = [tuple(round(v / 8 * 255 / 31) for v in colour) for colour in palette]
    sheet = Image.new("P", (32, 384))
    sheet.putpalette([v for colour in palette for v in colour])
    for frames, pose in poses.items():
        for frame in frames:
            for (x, y), colour in pose.pixels.items():
                sheet.putpixel((x, 32 * frame + y), 1 + colours.index(colour))

    OUT.mkdir(exist_ok=True)
    sheet.save(OUT / f"{number}.png", bits=4, transparency=0)
    shutil.copyfile(SHEETS / f"{graphics:04}.json", OUT / f"{number}.json")
    old, = SHEETS.glob(f"{graphics:04}-*.pal")
    lines = ["JASC-PAL", "0100", "16"] + [" ".join(map(str, colour)) for colour in palette]
    (OUT / old.name.replace(f"{graphics:04}-", f"{number}-", 1)).write_bytes(("\r\n".join(lines) + "\r\n").encode())


def main():
    code = (ROOT / "src/field/route29_runner.c").read_text(encoding="utf-8")
    people = [int(sprite) for sprite in re.findall(r"^    \{(\d+), \d+\}, //", code, re.M)]
    header = (ROOT / "include/living_trainers.h").read_text(encoding="utf-8")
    first = int(re.search(r"LIVING_TRAINER_FISHING_GRAPHICS = (\d+)", header)[1])
    table = (ROOT / "src/field/overworld_table.c").read_text(encoding="utf-8")
    chosen = set(map(int, sys.argv[1:])) or set(people)
    if not chosen <= set(people):
        raise SystemExit(f"Not in sPeople: {sorted(chosen - set(people))}")
    for index, person in enumerate(people):
        if person in chosen:
            graphics = int(re.search(rf"\.tag = {person}, \.gfx = (\d+)", table)[1])
            draw_person(person, graphics, first + index)


if __name__ == "__main__":
    main()
