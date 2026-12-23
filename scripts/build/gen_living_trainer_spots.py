#!/usr/bin/env python3
"""Find where living trainers can start: patches of grass, clear rows for two duelists and
headbutt trees with room beside them.

Reads the original ROM, data/Headbutt.c and scripts/build/patch_apricorn_trees.py. The event patch
checks the result against the final event list with check_events().
"""
from pathlib import Path
import re
import struct
import sys

import ndspy.narc
from ndspy.rom import NintendoDSRom

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "scripts/build"), str(ROOT / "tools")]
from patch_zone_event_r32pc_rod_guru import parse_zone_event
from patch_apricorn_trees import PLACEMENTS, TREE_SCRIPT

OUT = ROOT / "include/constants/generated/living_trainer_spots.h"
RUNNER = ROOT / "src/field/route29_runner.c"
HEADBUTT = ROOT / "data/Headbutt.c"
MAP_R29, EVENTS_R29, TREES_R29 = 33, 30, "route29"

GRASS, SOUTH_LEDGE = 0x0002, 0x803B
GROUND = {0x0000, 0x0400}
# A trainer and their Pokemon on each side.
ROW = 4
# Skip smaller duel areas. They would only add a few more choices.
SMALLEST_DUEL_AREA = 12
# Keep duelists this far from the neighbouring maps.
BORDER = 4
STEPS = ((0, -1), (0, 1), (-1, 0), (1, 0))


def load_tiles(rom, header):
    """Return the attributes of every tile on an outdoor map."""
    def files(path):
        return ndspy.narc.NARC(rom.getFileByName(path)).files
    matrix, land = files("a/0/4/1")[0], files("a/0/6/5")
    width, height = matrix[:2]
    count = width * height
    headers = struct.unpack_from(f"<{count}H", matrix, 8)
    members = struct.unpack_from(f"<{count}H", matrix, 8 + 3 * count)
    tiles = {}
    for cell in range(count):
        if headers[cell] != header:
            continue
        # Hand-edited terrain replaces whole members late in the build.
        if any((ROOT / "rawdata/changed_maps").rglob(f"{members[cell]} *.bin")):
            raise ValueError(f"land member {members[cell]} has a patch in rawdata/changed_maps")
        attributes = struct.unpack_from("<1024H", land[members[cell]], 20)
        for i, value in enumerate(attributes):
            tiles[cell % width * 32 + i % 32, cell // width * 32 + i // 32] = value
    return tiles


def event_tiles(data):
    """Return the tiles of signs, objects and warps."""
    signs, objects, warps, _ = parse_zone_event(data)
    found = {struct.unpack_from("<2I", signs, i + 4) for i in range(0, len(signs), 20)}
    found |= {struct.unpack_from("<2H", obj, 24) for obj in objects}
    return found | {struct.unpack_from("<2H", warps, i) for i in range(0, len(warps), 12)}


def added_trees(data, member):
    """Return the tiles where patch_apricorn_trees.py puts more trees."""
    trees = [struct.unpack("<14HI", obj) for obj in parse_zone_event(data)[1]]
    slots = {tree[7]: tree[12:14] for tree in trees if tree[5] == TREE_SCRIPT}
    found = set()
    for placed, slot, offsets in PLACEMENTS:
        if placed == member:
            # Offsets go right and up from the original tree.
            found |= {(slots[slot][0] + dx, slots[slot][1] - up) if slot is not None else (dx, up)
                      for dx, up in offsets}
    return found


def beside(tiles):
    return {(x + dx, z + dz) for x, z in tiles for dx, dz in STEPS} | set(tiles)


def runner_path():
    """Return every tile the runners in route29_runner.c follow."""
    source = re.search(r"} sPath\[\] = \{(.*?)};", RUNNER.read_text(encoding="utf-8"), re.S)[1]
    turns = [(int(x), int(z)) for x, z in re.findall(r"\{(\d+),(\d+),\d+}", source)]
    path = set()
    for (x, z), (x1, z1) in zip(turns, turns[1:]):
        path |= {(i, j) for i in range(min(x, x1), max(x, x1) + 1)
                 for j in range(min(z, z1), max(z, z1) + 1)}
    return path


def headbutt_trees(name):
    """Return every tile of a map's headbutt trees."""
    source = re.search(rf"^    \.{name} = \{{(.*?)^    }},", HEADBUTT.read_text(encoding="utf-8"), re.S | re.M)[1]
    found = {(int(x), int(z)) for x, z in re.findall(r"\{ (-?\d+), (-?\d+) }", source)}
    return found - {(-1, -1)}


def reachable(start, tiles):
    found, queue = {start}, [start]
    while queue:
        x, z = queue.pop()
        for dx, dz in STEPS:
            tile = x + dx, z + dz
            if tile in tiles and tile not in found:
                found.add(tile)
                queue.append(tile)
    return found


def in_the_way(row, walkable):
    """Whether standing on this row makes anyone take more than a short detour."""
    (x0, z0), (x1, z1) = row[0], row[-1]
    near = {(x, z) for x in range(x0 - 3, x1 + 4) for z in range(z0 - 3, z1 + 4)} & walkable
    left = near - set(row)
    around = [tile for tile in beside(row) if tile in left]
    return not around or not reachable(row[0], near) - set(row) <= reachable(around[0], left)


def rectangles(fits, smallest=1):
    """Cover the tiles with separate rectangles, largest first.

    fits(x, z, w, h) returns the free tiles of a rectangle, or None."""
    chosen, used = [], set()
    while True:
        best = max(((w * h, min(w, h), -x, -z, w, h) for x, z, w, h in fits(used)), default=None)
        if not best or best[0] < smallest:
            return chosen
        x, z, w, h = -best[2], -best[3], best[4], best[5]
        chosen.append((x, z, w, h))
        used |= area_tiles((x, z, w, h))


def area_tiles(area):
    x, z, w, h = area
    return {(i, j) for i in range(x, x + w) for j in range(z, z + h)}


def grass_areas(grass):
    """Rectangles with room for a trainer, their Pokemon and two lines."""
    def fits(used):
        free = grass - used
        for x, z in free:
            limit = 99
            for h in range(1, 33):
                w = 0
                while w < limit and (x + w, z + h - 1) in free:
                    w += 1
                limit = w
                if not w:
                    break
                if min(w, h) >= 2 and max(w, h) >= ROW:
                    yield x, z, w, h
    return rectangles(fits)


def duel_areas(rows, vertical):
    """Rectangles in which every row along the given axis is a good one.

    ROWS holds the first tile of each row."""
    def fits(used):
        starts = {(x, z) for x, z in rows
                  if not area_tiles((x, z, 1, ROW) if vertical else (x, z, ROW, 1)) & used}
        for x, z in starts:
            limit = 99
            for h in range(1, 33):
                w = 0
                while w < limit and (x + w, z + h - 1) in starts:
                    w += 1
                limit = w
                if not w:
                    break
                yield (x, z, w, h + ROW - 1) if vertical else (x, z, w + ROW - 1, h)
    return rectangles(fits, SMALLEST_DUEL_AREA)


def find_spots():
    rom = NintendoDSRom.fromFile(ROOT / "rom.nds")
    tiles = load_tiles(rom, MAP_R29)
    data = ndspy.narc.NARC(rom.getFileByName("a/0/3/2")).files[EVENTS_R29]
    events = event_tiles(data) | added_trees(data, EVENTS_R29)
    path = runner_path()
    open_tiles = {t for t, value in tiles.items() if value in GROUND | {GRASS}}
    # The original NPCs are still in the event list here, but they go away.
    walkable = reachable(next(t for t in sorted(path) if t in open_tiles), open_tiles) - events
    grass = {t for t in walkable if tiles[t] == GRASS}

    xs = [x for x, _ in tiles]
    landing = {(x, z + 1) for (x, z), value in tiles.items() if value == SOUTH_LEDGE}
    avoid = path | beside(events) | landing
    ground = {(x, z) for x, z in walkable - grass - avoid
              if min(xs) + BORDER <= x <= max(xs) - BORDER}
    rows = [[], []]
    for x, z in ground:
        for vertical in range(2):
            row = [(x, z + i) if vertical else (x + i, z) for i in range(ROW)]
            if ground.issuperset(row) and not in_the_way(row, walkable):
                rows[vertical].append((x, z))

    # The Pokemon stands next to the tree, with its trainer on one side and room
    # for a wild one on the other. Which side is which does not matter.
    trees, beside_trees = headbutt_trees(TREES_R29), []
    for x, z in sorted(ground):
        for facing, (dx, dz) in enumerate(STEPS):
            row = [(x - dz, z - dx), (x, z), (x + dz, z + dx)]
            if (x + dx, z + dz) in trees and ground.issuperset(row) and not in_the_way(sorted(row), walkable):
                beside_trees.append((x, z, facing))
    return grass_areas(grass), duel_areas(rows[0], False), duel_areas(rows[1], True), beside_trees


def check_events(data):
    """Stop the build if anything stands where a living trainer could start."""
    grass, across, down, trees = find_spots()
    beside_trees = [(x - 1, z, 3, 1) if facing < 2 else (x, z - 1, 1, 3) for x, z, facing in trees]
    for area in grass + across + down + beside_trees:
        blocked = area_tiles(area) & event_tiles(data)
        if blocked:
            raise ValueError(f"Living trainers could start on {sorted(blocked)}. See {Path(__file__).name}")


def main():
    grass, across, down, trees = find_spots()

    def table(name, areas):
        return f"static const LivingTrainerArea {name}[] = {{\n" + "".join(
            f"    {{{x}, {z}, {w}, {h}}},\n" for x, z, w, h in areas) + "};\n"
    OUT.parent.mkdir(parents=True, exist_ok=True)
    text = ("// Generated by scripts/build/gen_living_trainer_spots.py. Do not edit.\n"
            "// Rectangles as x, z, width and height.\n\n"
            + table("sGrassAreas", grass)
            + "\n// Every row of four tiles is clear, first those going east, then south.\n"
            + f"#define DUEL_AREAS_EAST {len(across)}\n" + table("sDuelAreas", across + down)
            + "\n// Where a Pokemon can headbutt a tree, as x, z and the direction of the tree.\n"
            "static const LivingTrainerTree sHeadbuttTrees[] = {\n"
            + "".join(f"    {{{x}, {z}, {facing}}},\n" for x, z, facing in trees) + "};\n")
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"living trainer spots: {len(grass)} grass areas, {len(across)} + {len(down)} duel areas, {len(trees)} places beside trees")


if __name__ == "__main__":
    main()
