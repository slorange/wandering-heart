#!/usr/bin/env python3
"""Find the lines that runners follow and where other living trainers can start: patches of
grass, clear rows for two duelists and headbutt trees with room beside them.

Writes one file for all maps, which the game reads one map at a time. To add a map, add it to
MAPS. The file starts with the offset of every map header's part, or 0 if it has none.

Reads the original ROM, data/Headbutt.c and scripts/build/patch_apricorn_trees.py. The result only
depends on those, so make runs this again only when one of them changes. The event patch
checks the result against the final event list with check_events().
"""
from collections import namedtuple
from heapq import heappop, heappush
from itertools import permutations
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

OUT = ROOT / "build/living_trainer_places.bin"
HEADBUTT = ROOT / "data/Headbutt.c"
MAP_HEADERS = 540
LINE_BYTES = int(re.search(r"LIVING_TRAINER_LINE_BYTES = (\d+)",
                           (ROOT / "include/living_trainers.h").read_text(encoding="utf-8"))[1])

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

# events: the zone event member.
# trees: the map's name in data/Headbutt.c.
# removed: object IDs of original NPCs that the event patch removes.
# exits: where the lines of runners end and start, for each way out of the map. Runners who turn
#   back use a line to another exit, by its place in this list.
#   At a border, put them at least 14 tiles past it, so that runners are removed before they get
#   there. At a door they are the warp's own tile, and runners come and go in full view. If it is
#   two tiles wide, use one for each direction.
# swim: a tile test for water that lines may cross because nobody sees it.
Exit = namedtuple("Exit", "end start door")
Map = namedtuple("Map", "events trees removed exits swim")


def border(x, z):
    return Exit((x, z), (x, z), False)


def door(end, start=None):
    return Exit(end, start or end, True)


MAPS = {
    # Route 29: east, west and the gate to Route 46. The eastern end crosses a pond.
    33: Map(30, "route29", VANILLA_NPCS, (border(686, 400), border(560, 402), door((627, 389), (626, 389))),
            lambda x, z: x > 680),
}
# Lines from each border to each other one, and between a door and any other exit.
LINES, DOOR_LINES = 3, 2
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


def find_line(tiles, blocked, start, end, extra, swim):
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
            if after != end and (after in blocked or not (value == WATER and swim(*after) or value in GROUND or value == GRASS)):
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


def runner_lines(tiles, around, blocked, config):
    """Return different lines between every two exits, each with the exit it leads to.

    The lines between borders come first."""
    lines = []
    for start, end in sorted(permutations(config.exits, 2), key=lambda pair: pair[0].door or pair[1].door):
        extra = {}
        for _ in range(DOOR_LINES if start.door or end.door else LINES):
            line = find_line(around, blocked, start.start, end.end, extra, config.swim)
            lines.append((config.exits.index(end), line))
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


def door_tiles(config):
    return {tile for way in config.exits if way.door for tile in (way.end, way.start)}


def find_spots(rom, header, config):
    tiles, around = load_tiles(rom, header)
    data = ndspy.narc.NARC(rom.getFileByName("a/0/3/2")).files[config.events]
    events = event_tiles(data, config.removed) | added_trees(data, config.events)
    warps = parse_zone_event(data)[2]
    warps = {struct.unpack_from("<2H", warps, i) for i in range(0, len(warps), 12)}
    if not door_tiles(config) <= warps:
        raise ValueError(f"Map {header} has no warp at {sorted(door_tiles(config) - warps)}")
    lines = runner_lines(tiles, around, events, config)
    path = {tile for _, line in lines for tile in line}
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
    ground -= {before for _, line in lines for before, tile in zip(line, line[1:]) if around[tile] in LEDGES}
    # The Pokemon stands next to the tree, with its trainer on one side and room
    # for a wild one on the other. Which side is which does not matter.
    trees, beside_trees = headbutt_trees(config.trees), []
    for x, z in sorted(ground):
        for facing, (dx, dz) in enumerate(STEPS):
            row = [(x - dz, z - dx), (x, z), (x + dz, z + dx)]
            if (x + dx, z + dz) in trees and ground.issuperset(row) and not in_the_way(sorted(row), walkable):
                beside_trees.append((x, z, facing))
    return grass_areas(grass), duel_areas(rows[0], False), duel_areas(rows[1], True), beside_trees, lines


def pack_map(header, doors, grass, across, down, trees, lines):
    """Pack one map as LivingTrainerMap in include/living_trainers.h, then its places."""
    starts, parts = b"", b""
    for exit_id, line in lines:
        packed = bytes(pack_line(line) + [0])
        (x, z), to_door = line[0], line[-1] in doors
        starts += struct.pack("<3H", x | (line[0] in doors) << 15, z | to_door << 15, exit_id << 12 | 6 * len(lines) + len(parts))
        parts += packed
        if len(line) > 256:
            raise ValueError(f"A line on map {header} has more than 255 steps")
    body = starts + parts + bytes(len(parts) % 2)
    if len(body) > LINE_BYTES:
        raise ValueError(f"The lines of map {header} take {len(body)} bytes. LIVING_TRAINER_LINE_BYTES is {LINE_BYTES}")
    head = struct.pack("<2H6B", header, 10 + len(body), len(lines), len(grass), len(across), len(down), len(trees), 0)
    places = b"".join(struct.pack("<2H2B", *area) for area in grass + across + down)
    return head + body + places + b"".join(struct.pack("<2H", x, z | facing << 14) for x, z, facing in trees)


def unpack_map(data, header):
    """Return what pack_map() was given, with every line as a list of tiles, or None."""
    start = struct.unpack_from("<I", data, 4 * header)[0]
    if not start:
        return None
    _, places, count, *areas, trees, _ = struct.unpack_from("<2H6B", data, start)
    lines = []
    for i in range(count):
        x, z, part = struct.unpack_from("<3H", data, start + 10 + 6 * i)
        line, at = [(x & 0x7FFF, z & 0x7FFF)], start + 10 + (part & 0xFFF)
        while data[at]:
            dx, dz = STEPS[data[at] >> 6]
            for _ in range(data[at] & 0x3F):
                line.append((line[-1][0] + dx, line[-1][1] + dz))
            at += 1
        lines.append((part >> 12, line))
    at, found = start + places, []
    for number in areas:
        found.append([struct.unpack_from("<2H2B", data, at + 6 * i) for i in range(number)])
        at += 6 * number
    beside_trees = [(x, z & 0x3FFF, z >> 14) for x, z in struct.iter_unpack("<2H", data[at:at + 4 * trees])]
    return *found, beside_trees, lines


def check_events(header, events):
    """Stop the build if anything stands where living trainers can."""
    grass, across, down, trees, lines = unpack_map(OUT.read_bytes(), header)
    areas = [area_tiles(area) for area in grass + across + down]
    areas += [area_tiles((x - 1, z, 3, 1) if facing < 2 else (x, z - 1, 1, 3)) for x, z, facing in trees]
    # Lines may end at a door, which is a warp.
    for area in areas + [set(line[1:-1]) for _, line in lines]:
        blocked = area & event_tiles(events)
        if blocked:
            raise ValueError(f"Living trainers could stand on {sorted(blocked)}. See {Path(__file__).name}")


def main():
    rom = NintendoDSRom.fromFile(ROOT / "rom.nds")
    index, maps = [0] * MAP_HEADERS, b""
    for header, config in MAPS.items():
        spots = find_spots(rom, header, config)
        maps += bytes(len(maps) % 4)
        index[header] = 4 * MAP_HEADERS + len(maps)
        maps += pack_map(header, door_tiles(config), *spots)
        grass, across, down, trees, lines = spots
        print(f"living trainer places, map {header}: {len(grass)} grass areas, {len(across)} + {len(down)} duel areas, "
              f"{len(trees)} places beside trees, runner lines of {[len(line) - 1 for _, line in lines]} steps")
    OUT.parent.mkdir(parents=True, exist_ok=True)
    # The game always reads a whole LivingTrainerMap, so leave room after the last one.
    OUT.write_bytes(struct.pack(f"<{MAP_HEADERS}I", *index) + maps + bytes(10 + LINE_BYTES))


if __name__ == "__main__":
    main()
