#!/usr/bin/env python3
"""Find the lines that runners follow and where other living trainers can start: patches of
grass, clear rows for two duelists and headbutt trees with room beside them.

Reads the original ROM, data/Headbutt.c and scripts/build/patch_apricorn_trees.py. The result only
depends on those, so make runs this again only when one of them changes. The event patch
checks the header against the final event list with check_events().
"""
from heapq import heappop, heappush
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
from route29_vanilla_npcs import VANILLA_NPCS

OUT = ROOT / "include/constants/generated/living_trainer_spots.h"
HEADBUTT = ROOT / "data/Headbutt.c"
MAP_R29, EVENTS_R29, TREES_R29 = 33, 30, "route29"

GRASS = 0x0002
# Ledges, by the direction in STEPS that they can be jumped in.
LEDGES = {0x803A: 0, 0x803B: 1, 0x8039: 2, 0x8038: 3}
WATER = 0x0015
GROUND = {0x0000, 0x0400}
# A trainer and their Pokemon on each side.
ROW = 4
# Skip smaller duel areas. They would only add a few more choices.
SMALLEST_DUEL_AREA = 12
# Keep duelists this far from the neighbouring maps.
BORDER = 4
STEPS = ((0, -1), (0, 1), (-1, 0), (1, 0))

# Both ends of the runners' lines are at least 14 tiles past the route's borders,
# so runners are removed before they get there.
EAST_END, WEST_END = (686, 400), (560, 402)
LINES = 3
# Extra steps that a line may take to avoid one tile of grass, and to avoid a turn.
GRASS_COST, TURN_COST = 3, 0.6
# The same for a tile on or next to an earlier line, to make the lines differ.
USED_COST = 2.5


def load_tiles(rom, header):
    """Return the attributes of every tile on an outdoor map and in the cells next to it."""
    def files(path):
        return ndspy.narc.NARC(rom.getFileByName(path)).files
    matrix, land = files("a/0/4/1")[0], files("a/0/6/5")
    width, height = matrix[:2]
    count = width * height
    headers = struct.unpack_from(f"<{count}H", matrix, 8)
    members = struct.unpack_from(f"<{count}H", matrix, 8 + 3 * count)
    tiles, around = {}, {}
    for cell in range(count):
        if header not in headers[max(cell - 1, 0):cell + 2]:
            continue
        # Hand-edited terrain replaces whole members late in the build.
        if any((ROOT / "rawdata/changed_maps").rglob(f"{members[cell]} *.bin")):
            raise ValueError(f"land member {members[cell]} has a patch in rawdata/changed_maps")
        attributes = struct.unpack_from("<1024H", land[members[cell]], 20)
        for i, value in enumerate(attributes):
            tile = cell % width * 32 + i % 32, cell // width * 32 + i // 32
            around[tile] = value
            if headers[cell] == header:
                tiles[tile] = value
    return tiles, around


def event_tiles(data, ignore=()):
    """Return the tiles of signs, objects and warps, except objects with the given IDs."""
    signs, objects, warps, _ = parse_zone_event(data)
    found = {struct.unpack_from("<2I", signs, i + 4) for i in range(0, len(signs), 20)}
    found |= {struct.unpack_from("<2H", obj, 24) for obj in objects
              if struct.unpack_from("<H", obj)[0] not in ignore}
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


def find_line(tiles, blocked, start, end, extra):
    """Return every tile of the cheapest line, including the ledges it jumps over."""
    queue, came_from = [(0, start, -1, None)], {}
    while queue:
        cost, tile, facing, previous = heappop(queue)
        if (tile, facing) in came_from:
            continue
        came_from[tile, facing] = previous
        if tile == end:
            break
        for step, (dx, dz) in enumerate(STEPS):
            after, total = (tile[0] + dx, tile[1] + dz), cost + 1
            if LEDGES.get(tiles.get(after)) == step:
                after, total = (after[0] + dx, after[1] + dz), total + 1
            value = tiles.get(after)
            # Off screen, the eastern end crosses a pond.
            swim = value == WATER and after[0] > EAST_END[0] - 6
            if after in blocked or not (swim or value in GROUND or value == GRASS):
                continue
            total += GRASS_COST * (value == GRASS) + TURN_COST * (facing not in (-1, step))
            heappush(queue, (total + extra.get(after, 0), after, step, (tile, facing)))
    else:
        raise ValueError(f"No line from {start} to {end}")
    node, line = (tile, facing), []
    while node:
        if line and abs(line[-1][0] - node[0][0]) + abs(line[-1][1] - node[0][1]) == 2:
            line.append(((line[-1][0] + node[0][0]) // 2, (line[-1][1] + node[0][1]) // 2))
        line.append(node[0])
        node = came_from[node]
    return line[::-1]


def runner_lines(tiles, around, blocked):
    """Return LINES different lines going west, then as many going east."""
    lines = []
    for start, end in ((EAST_END, WEST_END), (WEST_END, EAST_END)):
        extra = {}
        for _ in range(LINES):
            line = find_line(around, blocked, start, end, extra)
            lines.append(line)
            # They all share the way in and out of the route.
            xs = [x for x, _ in tiles]
            extra |= {tile: USED_COST for tile in beside(line) if min(xs) + 2 <= tile[0] <= max(xs) - 2}
    return lines


def pack_line(line):
    """Return a byte for each straight part, with the direction in the top two bits."""
    packed = []
    for (x, z), (x1, z1) in zip(line, line[1:]):
        step = STEPS.index((x1 - x, z1 - z)) << 6
        if packed and packed[-1] & 0xC0 == step and packed[-1] & 0x3F < 0x3F:
            packed[-1] += 1
        else:
            packed.append(step | 1)
    return packed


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
    tiles, around = load_tiles(rom, MAP_R29)
    data = ndspy.narc.NARC(rom.getFileByName("a/0/3/2")).files[EVENTS_R29]
    events = event_tiles(data, VANILLA_NPCS) | added_trees(data, EVENTS_R29)
    lines = runner_lines(tiles, around, events)
    path = {tile for line in lines for tile in line}
    open_tiles = {t for t, value in tiles.items() if value in GROUND | {GRASS}}
    walkable = reachable(next(t for t in sorted(path) if t in open_tiles), open_tiles) - events
    grass = {t for t in walkable if tiles[t] == GRASS}

    xs = [x for x, _ in tiles]
    landing = {(x + STEPS[LEDGES[value]][0], z + STEPS[LEDGES[value]][1])
               for (x, z), value in tiles.items() if value in LEDGES}
    ground = {(x, z) for x, z in walkable - grass - beside(events) - landing
              if min(xs) + BORDER <= x <= max(xs) - BORDER}
    rows = [[], []]
    for x, z in ground:
        for vertical in range(2):
            row = [(x, z + i) if vertical else (x + i, z) for i in range(ROW)]
            if (ground - path).issuperset(row) and not in_the_way(row, walkable):
                rows[vertical].append((x, z))

    # Runners can go around a headbutter, but not where they jump over a ledge.
    ground -= {before for line in lines for before, tile in zip(line, line[1:]) if around[tile] in LEDGES}
    # The Pokemon stands next to the tree, with its trainer on one side and room
    # for a wild one on the other. Which side is which does not matter.
    trees, beside_trees = headbutt_trees(TREES_R29), []
    for x, z in sorted(ground):
        for facing, (dx, dz) in enumerate(STEPS):
            row = [(x - dz, z - dx), (x, z), (x + dz, z + dx)]
            if (x + dx, z + dz) in trees and ground.issuperset(row) and not in_the_way(sorted(row), walkable):
                beside_trees.append((x, z, facing))
    return grass_areas(grass), duel_areas(rows[0], False), duel_areas(rows[1], True), beside_trees, lines


def check_events(data):
    """Stop the build if anything stands where the header puts living trainers."""
    header = OUT.read_text(encoding="utf-8")

    def rows(name):
        body = re.search(rf"{name}\[\] = \{{(.*?)^}};", header, re.S | re.M)[1]
        return [tuple(map(int, row.split(", "))) for row in re.findall(r"\{(.*?)}", body)]
    areas = [area_tiles(area) for area in rows("sGrassAreas") + rows("sDuelAreas")]
    areas += [area_tiles((x - 1, z, 3, 1) if facing < 2 else (x, z - 1, 1, 3))
              for x, z, facing in rows("sHeadbuttTrees")]
    for i, body in enumerate(re.findall(r"sRunnerLine\d\[\] = \{(.*?), 0}", header)):
        x, z = EAST_END if i < LINES else WEST_END
        for part in map(int, body.split(", ")):
            dx, dz = STEPS[part >> 6]
            areas.append({(x + n * dx, z + n * dz) for n in range((part & 0x3F) + 1)})
            x, z = x + (part & 0x3F) * dx, z + (part & 0x3F) * dz
    for area in areas:
        blocked = area & event_tiles(data)
        if blocked:
            raise ValueError(f"Living trainers could stand on {sorted(blocked)}. See {Path(__file__).name}")


def main():
    grass, across, down, trees, lines = find_spots()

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
            + "".join(f"    {{{x}, {z}, {facing}}},\n" for x, z, facing in trees) + "};\n"
            + "\n// The runners' lines, first those going west, then east. Each byte is a straight part,\n"
            "// with the direction in the top two bits and the length below. Ledges count as a tile.\n"
            f"#define LINES_WEST {LINES}\n#define LONGEST_LINE {max(map(len, lines)) - 1}\n"
            f"static const u16 sLineStarts[2][2] = {{{{{EAST_END[0]}, {EAST_END[1]}}}, {{{WEST_END[0]}, {WEST_END[1]}}}}};\n"
            + "".join(f"static const u8 sRunnerLine{i}[] = {{{', '.join(map(str, pack_line(line)))}, 0}};\n"
                      for i, line in enumerate(lines))
            + "static const u8 *const sRunnerLines[] = {"
            + ", ".join(f"sRunnerLine{i}" for i in range(len(lines))) + "};\n")
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"living trainer spots: {len(grass)} grass areas, {len(across)} + {len(down)} duel areas, {len(trees)} places beside trees, "
          f"runner lines of {[len(line) - 1 for line in lines]} steps")


if __name__ == "__main__":
    main()
