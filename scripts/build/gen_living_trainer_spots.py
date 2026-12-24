#!/usr/bin/env python3
"""Find the lines that runners follow and where other living trainers can start: patches of
grass, clear rows for two duelists, headbutt trees with room beside them and places to fish.

Writes one file for all maps, which the game reads one map at a time. To add a map, add it to
MAPS. The file starts with a bit for every map header that has a part, then the offset of each.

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

import ndspy.codeCompression
import ndspy.narc
from ndspy.rom import NintendoDSRom

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "scripts/build"), str(ROOT / "tools")]
from patch_zone_event_r32pc_rod_guru import parse_zone_event
from patch_apricorn_trees import PLACEMENTS, TREE_SCRIPT
from living_trainer_npcs import ADDED_NPCS, HIDDEN_NPCS, VANILLA_NPCS

OUT = ROOT / "build/living_trainer_places.bin"
HEADBUTT = ROOT / "data/Headbutt.c"
MAP_HEADERS = 540
HEADER_TABLE, HEADER_SIZE, HEADER_EVENTS = 0xF6BE0, 24, 16  # in ARM9
BITS = 68
LINE_BYTES = int(re.search(r"LIVING_TRAINER_LINE_BYTES = (\d+)",
                           (ROOT / "include/living_trainers.h").read_text(encoding="utf-8"))[1])

GRASS = {0x0002, 0x0003}  # and tall grass
# Ledges, by the direction in STEPS that they can be jumped in.
LEDGES = {0x803A: 0, 0x803B: 1, 0x8039: 2, 0x8038: 3}
GROUND = {0x0000, 0x0400, 0x0D00}  # the last is wood, as on bridges
# Stairs, and also paved town squares. Runners use both. Others only stand where a square of
# this many tiles each way is paved, which no stairs or bridges are.
PAVED, SQUARE = 0x0600, 4
WALKABLE = GROUND | GRASS | {PAVED}
# Runners stay off these, but people can stand there to fish: shallow water and sand.
SHORE = {0x17, 0x21}
DEEP_WATER = {0x10, 0x15}
DOOR_TILES = {0x69, 0x6C, 0x6D, 0x6E, 0x6F}  # animated doors, and the ways into gates and caves going each way
# A trainer and their Pokemon on each side.
ROW = 4
# Skip smaller duel areas. They would only add a few more choices.
SMALLEST_DUEL_AREA = 12
# Keep duelists this far from the neighbouring maps.
BORDER = 4
STEPS = ((0, -1), (0, 1), (-1, 0), (1, 0))

# trees: the map's name in data/Headbutt.c.
# exits: where the lines of runners end and start, for each way out of the map. Runners who turn
#   back use a line to another exit, by its place in this list.
#   At a border to another map in this list, lines of both maps meet on one tile for each
#   direction, and runners continue from one to the other. At any other border, put them at least
#   14 tiles past it, so that runners are removed before they get there.
#   In towns, use the doors of Pokemon Centers, Marts and Gyms, but not of houses.
#   At a door they are the warp's own tile, and runners come and go in full view. If it is
#   two tiles wide, use one for each direction. A gate is a door that leads on to another area,
#   such as a gatehouse or a cave. Runners also go from one gate to another.
#   An exit without an end is only a way in, and one without a start only a way out.
#   ONE_WAY lists pairs of exits, by their places, that ledges or water keep apart in that direction.
Exit = namedtuple("Exit", "end start door gate")
Map = namedtuple("Map", "trees exits one_way", defaults=((),))


def border(end, start=None):
    return Exit(end, start or end, False, False)


def door(end, start=None):
    return Exit(end, start or end, True, False)


def gate(end, start=None):
    return Exit(end, start or end, True, True)


def way_in(exit):
    return exit._replace(end=None)


def way_out(exit):
    return exit._replace(start=None)


# Between Route 29 and Cherrygrove City. Everyone keeps to the right.
WEST_R29, EAST_R29 = (574, 399), (574, 400)
# Between Cherrygrove City and Route 30, and between Routes 30 and 31.
NORTH_T21, SOUTH_T21 = (549, 385), (548, 385)
NORTH_R30, SOUTH_R30 = (552, 286), (551, 286)
# Between Violet City and Route 32, and between Route 33 and Azalea Town.
NORTH_R32, SOUTH_R32 = (472, 287), (471, 287)
WEST_R33, EAST_R33 = (448, 469), (448, 470)
MAPS = {
    # Route 29: New Bark Town, Cherrygrove City and the gate from Route 46, which only leads down.
    33: Map("route29", (border((686, 400)), border(WEST_R29, EAST_R29), way_in(gate((626, 389))))),
    # New Bark Town: runners from Route 29 turn around in the town, which has no other way out.
    60: Map("newBarkTown", ()),
    # Cherrygrove City: Routes 29 and 30, the Mart and the Pokemon Center.
    67: Map("cherrygroveCity", (border(EAST_R29, WEST_R29), border(NORTH_T21, SOUTH_T21), door((555, 391)), door((564, 391)))),
    # Route 30: Cherrygrove City and Route 31. Its two houses are private.
    34: Map("route30", (border(SOUTH_T21, NORTH_T21), border(NORTH_R30, SOUTH_R30))),
    # Route 31: Route 30, the gate to Violet City and Dark Cave.
    35: Map("route31", (border(SOUTH_R30, NORTH_R30), gate((518, 269), (518, 270)), gate((565, 269)))),
    # Violet City: the gates to Routes 31 and 36, Route 32, the Pokemon Center, the Mart and the Gym.
    73: Map("violetCity", (gate((511, 270), (511, 269)), gate((454, 246), (454, 247)), border(SOUTH_R32, NORTH_R32),
                           door((497, 271)), door((469, 257)), door((479, 257)))),
    # Route 32: Violet City, the gate to the Ruins of Alph, Union Cave and the Pokemon Center.
    36: Map("route32", (border(NORTH_R32, SOUTH_R32), gate((454, 293), (454, 294)), gate((462, 430)), door((468, 418)))),
    # Route 33: Union Cave and Azalea Town.
    37: Map("route33", (gate((467, 461)), border(WEST_R33, EAST_R33))),
    # Azalea Town: Route 33, the gate to Ilex Forest, the Pokemon Center, the Mart and the Gym.
    74: Map("azaleaTown", (border(EAST_R33, WEST_R33), gate((392, 462), (392, 463)),
                           door((410, 460)), door((419, 457)), door((405, 471)))),
    # Route 46: Route 45 and Dark Cave at the top, and the gate down to Route 29. Ledges keep
    # anyone from going back up.
    48: Map("route46", (border((658, 338), (658, 339)), gate((628, 329)), way_out(gate((626, 380))))),
}
# Lines from each border to each other one, and between a border and a door.
LINES, DOOR_LINES = 3, 2
# Extra steps that a line may take to avoid one tile of grass, and to avoid a turn.
GRASS_COST, TURN_COST = 3, 0.6
# The same for a tile on or next to an earlier line, to make the lines differ.
USED_COST = 2.5
# The same for a tile beside deep water, to leave room for people fishing.
SHORE_COST = 3


def load_tiles(rom, header):
    """Return the attributes of every tile on an outdoor map, and with those of the cells next
    to it, and the headers of the maps there."""
    def files(path):
        return ndspy.narc.NARC(rom.getFileByName(path)).files
    matrix, land = files("a/0/4/1")[0], files("a/0/6/5")
    width, height = matrix[:2]
    count = width * height
    headers = struct.unpack_from(f"<{count}H", matrix, 8)
    members = struct.unpack_from(f"<{count}H", matrix, 8 + 3 * count)
    tiles, around, near = {}, {}, set()
    for cell in range(count):
        x, z = cell % width, cell // width
        beside_cell = ((x, z), (x - 1, z), (x + 1, z), (x, z - 1), (x, z + 1))
        if all(headers[j * width + i] != header for i, j in beside_cell if 0 <= i < width and 0 <= j < height):
            continue
        near.add(headers[cell])
        # Hand-edited terrain replaces whole members late in the build, except failed attempts.
        if any("failed" not in str(path).lower() for path in (ROOT / "rawdata/changed_maps").rglob(f"{members[cell]:03} *.bin")):
            raise ValueError(f"land member {members[cell]} has a patch in rawdata/changed_maps")
        # A block of sound data, which most routes leave empty, comes before the tiles.
        magic, sounds = struct.unpack_from("<2H", land[members[cell]], 16)
        if magic != 0x1234:
            raise ValueError(f"land member {members[cell]} has an unknown format")
        attributes = struct.unpack_from("<1024H", land[members[cell]], 20 + sounds)
        for i, value in enumerate(attributes):
            tile = x * 32 + i % 32, z * 32 + i // 32
            around[tile] = value
            if headers[cell] == header:
                tiles[tile] = value
    # Header 0 is the empty space between maps.
    return tiles, around, near - {0}


def event_members(rom):
    """Return the zone event member of every map header."""
    arm9 = ndspy.codeCompression.decompress(rom.arm9)
    return [struct.unpack_from("<H", arm9, HEADER_TABLE + i * HEADER_SIZE + HEADER_EVENTS)[0]
            for i in range(MAP_HEADERS)]


def event_tiles(data, ignore=()):
    """Return the tiles of signs, objects and warps, except objects with the given IDs.

    Include every tile that an object can wander to."""
    signs, objects, warps, _ = parse_zone_event(data)
    found = {struct.unpack_from("<2I", signs, i + 4) for i in range(0, len(signs), 20)}
    for obj in objects:
        if struct.unpack_from("<H", obj)[0] not in ignore:
            wide, high, x, z = struct.unpack_from("<4H", obj, 20)
            wide, high = (0 if value == 0xFFFF else value for value in (wide, high))
            found |= area_tiles((x - wide, z - high, 2 * wide + 1, 2 * high + 1))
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
            if after != end and (after in blocked or value not in WALKABLE):
                continue
            total += GRASS_COST * (value in GRASS) + TURN_COST * (facing not in (-1, step))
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


def squares(tiles):
    """Return the paved tiles that belong to a town square, not to stairs or a bridge."""
    paved = {tile for tile, value in tiles.items() if value == PAVED}
    areas = (area_tiles((x, z, SQUARE, SQUARE)) for x, z in paved)
    return {tile for area in areas if area <= paved for tile in area}


def runner_lines(tiles, around, blocked, config):
    """Return different lines between the exits, each with the exit it leads to.

    The lines between borders come first. There are none from one door to another, or a town
    would have too many, unless both are gates."""
    lines = []
    # Lines share a town square, which leaves the rest of it to duels and traders.
    square = squares(around)
    shore = beside({tile for tile, value in around.items() if value in DEEP_WATER})
    for start, end in sorted(permutations(config.exits, 2), key=lambda pair: pair[0].door or pair[1].door):
        if not start.start or not end.end or start.door and end.door and not (start.gate and end.gate):
            continue
        if (config.exits.index(start), config.exits.index(end)) in config.one_way:
            continue
        extra = dict.fromkeys(shore, SHORE_COST)
        for _ in range(DOOR_LINES if start.door or end.door else LINES):
            line = find_line(around, blocked, start.start, end.end, extra)
            lines.append((config.exits.index(end), line))
            # They all share the way in and out of the route.
            xs = [x for x, _ in tiles]
            extra |= {tile: USED_COST for tile in beside(line) - square if min(xs) + 2 <= tile[0] <= max(xs) - 2}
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


def reachable(starts, tiles):
    found, queue = set(starts), list(starts)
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
    return not around or not reachable(row[:1], near) - set(row) <= reachable(around[:1], left)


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
    return {tile for way in config.exits if way.door for tile in (way.end, way.start) if tile}


def scan_map(rom, header, config):
    """Return a map's tiles, those with the cells next to it, the tiles of events and the runners' lines."""
    tiles, around, near = load_tiles(rom, header)
    members, files = event_members(rom), ndspy.narc.NARC(rom.getFileByName("a/0/3/2")).files
    data, events = files[members[header]], set()
    for other in near:
        removed = {*VANILLA_NPCS.get(other, ()), *HIDDEN_NPCS.get(other, ())}
        events |= event_tiles(files[members[other]], removed) | added_trees(files[members[other]], members[other])
        events |= ADDED_NPCS.get(other, set())
    warps = parse_zone_event(data)[2]
    warps = {struct.unpack_from("<2H", warps, i) for i in range(0, len(warps), 12)}
    if not door_tiles(config) <= warps:
        raise ValueError(f"Map {header} has no warp at {sorted(door_tiles(config) - warps)}")
    wrong = [tile for tile in door_tiles(config) if around[tile] & 0xFF not in DOOR_TILES]
    if wrong:
        raise ValueError(f"The terrain of map {header} has no door at {sorted(wrong)}")
    return tiles, around, events, runner_lines(tiles, around, events, config)


def find_spots(config, tiles, around, events, lines, path):
    """Return the places of a map. PATH has the tiles of every map's lines, because they can end on the next map."""
    open_tiles = {t for t, value in tiles.items() if value in WALKABLE}
    # Ledges can cut a map into parts, each with lines of its own.
    walkable = reachable(path & open_tiles, open_tiles) - events
    grass = {t for t in walkable if tiles[t] in GRASS}

    xs, zs = [x for x, _ in tiles], [z for _, z in tiles]
    landing = {(x + STEPS[LEDGES[value]][0], z + STEPS[LEDGES[value]][1])
               for (x, z), value in tiles.items() if value in LEDGES}
    stairs = {t for t in walkable if tiles[t] == PAVED} - squares(tiles)
    ground = {(x, z) for x, z in walkable - grass - stairs - beside(events) - landing
              if min(xs) + BORDER <= x <= max(xs) - BORDER and min(zs) + BORDER <= z <= max(zs) - BORDER}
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
    shore = {t for t, value in tiles.items() if value in GROUND or value < 0x8000 and value & 0xFF in SHORE}
    shore = reachable(walkable - grass, shore | walkable) - grass - events
    fishing = fishing_places(shore - path - beside(events), shore, around, tiles)
    return grass_areas(grass), duel_areas(rows[0], False), duel_areas(rows[1], True), beside_trees, fishing, lines


def fishing_places(places, walkable, around, tiles):
    """Return where a trainer can fish with their Pokemon on one side, both facing deep water:
    the trainer's tile, the direction of the water and whether the Pokemon is on the side with
    the higher coordinates. What bites appears in front of the Pokemon."""
    found = []
    for x, z in sorted(places):
        for facing, (dx, dz) in enumerate(STEPS):
            for side in range(2):
                sign = 2 * side - 1
                partner = (x + sign * abs(dz), z + sign * abs(dx))
                water = [(a + i * dx, b + i * dz) for a, b in ((x, z), partner) for i in (1, 2)]
                if (partner in places and all(t in tiles and around[t] in DEEP_WATER for t in water)
                        and not in_the_way(sorted([(x, z), partner]), walkable)):
                    found.append((x, z, facing, side))
    return found


def pack_map(header, doors, grass, across, down, trees, fishing, lines):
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
    head = struct.pack("<2H6B", header, 10 + len(body), len(lines), len(grass), len(across), len(down), len(trees), len(fishing))
    places = b"".join(struct.pack("<2H2B", *area) for area in grass + across + down)
    places += b"".join(struct.pack("<2H", x, z | facing << 14) for x, z, facing in trees)
    return head + body + places + b"".join(struct.pack("<2H", x | side << 15, z | facing << 14) for x, z, facing, side in fishing)


def unpack_map(data, header):
    """Return what pack_map() was given, with every line as a list of tiles, or None."""
    start = struct.unpack_from("<I", data, BITS + 4 * header)[0]
    if not start:
        return None
    _, places, count, *areas, trees, fishing = struct.unpack_from("<2H6B", data, start)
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
    at += 4 * trees
    beside_water = [(x & 0x7FFF, z & 0x3FFF, z >> 14, x >> 15) for x, z in struct.iter_unpack("<2H", data[at:at + 4 * fishing])]
    return *found, beside_trees, beside_water, lines


def check_events(directory):
    """Stop the build if anything in the final events stands where living trainers can."""
    members = event_members(NintendoDSRom.fromFile(ROOT / "rom.nds"))
    for header in MAPS:
        check_map(header, (directory / f"2_{members[header]:03}").read_bytes())


def check_map(header, events):
    grass, across, down, trees, fishing, lines = unpack_map(OUT.read_bytes(), header)
    areas = [area_tiles(area) for area in grass + across + down]
    areas += [area_tiles((x - 1, z, 3, 1) if facing < 2 else (x, z - 1, 1, 3)) for x, z, facing in trees]
    # The trainer and their Pokemon, and the water in front of both.
    areas += [area_tiles((x - (STEPS[facing][0] < 0), z - 1 + side, 2, 2) if facing >= 2
                         else (x - 1 + side, z - (STEPS[facing][1] < 0), 2, 2)) for x, z, facing, side in fishing]
    # Lines may end at a door, which is a warp.
    for area in areas + [set(line[1:-1]) for _, line in lines]:
        blocked = area & event_tiles(events, HIDDEN_NPCS.get(header, ()))
        if blocked:
            raise ValueError(f"Living trainers on map {header} could stand on {sorted(blocked)}. See {Path(__file__).name}")


def main():
    rom = NintendoDSRom.fromFile(ROOT / "rom.nds")
    # Bit 0 is always set, to tell that the bits are loaded.
    bits, index, maps = 1, [0] * MAP_HEADERS, b""
    scans = {header: scan_map(rom, header, config) for header, config in MAPS.items()}
    path = {tile for *_, lines in scans.values() for _, line in lines for tile in line}
    for header, config in MAPS.items():
        spots = find_spots(config, *scans[header], path)
        maps += bytes(len(maps) % 4)
        bits |= 1 << header
        index[header] = BITS + 4 * MAP_HEADERS + len(maps)
        maps += pack_map(header, door_tiles(config), *spots)
        grass, across, down, trees, fishing, lines = spots
        print(f"living trainer places, map {header}: {len(grass)} grass areas, {len(across)} + {len(down)} duel areas, "
              f"{len(trees)} places beside trees, {len(fishing)} to fish, runner lines of {[len(line) - 1 for _, line in lines]} steps")
    OUT.parent.mkdir(parents=True, exist_ok=True)
    # The game always reads a whole LivingTrainerMap, so leave room after the last one.
    OUT.write_bytes(bits.to_bytes(BITS, "little") + struct.pack(f"<{MAP_HEADERS}I", *index) + maps + bytes(10 + LINE_BYTES))


if __name__ == "__main__":
    main()
