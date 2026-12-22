"""Replace Route 29's original NPCs with living trainers, keeping the IDs of its trees and item."""
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from append_scr_seq_script import append_preserving_layout
from patch_zone_event_r32pc_rod_guru import parse_zone_event
from patch_r32_outdoor_rod_guru import write_events

# Original NPCs to remove, as object ID to expected sprite. Lyra or Ethan (6)
# and Marill (7) only appear in the catching tutorial.
VANILLA_NPCS = {0: 317, 1: 332, 2: 322, 3: 326, 6: 102, 7: 1032, 10: 326}
# Leftover tutorial trigger. The open-world intro skips the errand that arms it,
# but its script needs objects 6 and 7, so remove it along with them.
TUTORIAL_SCRIPT = 2

# IDs run in this order from FIRST_ID, then each trainer's Pokemon follows in
# the same order, then the wild opponents, which are created during play. Keep the counts in step with src/field/route29_runner.c.
# The sprite is a placeholder until Route29Runner_Init rolls one.
FIRST_ID = 13
TALK_SCRIPT = 10
BATTLE_SCRIPT = 11
# IDs reserved for runners. The game creates them as the player explores, so
# they are not in the event list.
RUNNERS = 3

# Start inside a grass patch, with grass behind for the Pokemon. The facing
# sets the axis they run along. The game stops them now and then to battle a wild
# Pokemon, which it creates, so leave at least three grass tiles in a row.
SEARCHERS = [
    (656, 404, 3, 323),
    (645, 400, 1, 347),
    (597, 398, 2, 338),
    (633, 396, 3, 321),
]

# Pairs of trainers facing each other, with two grass tiles between them for
# their Pokemon.
DUELISTS = [
    (607, 394, 3, 341),
    (610, 394, 2, 348),
]

# Valid map-event placeholder until Route29Runner_Init rolls a species.
MARILL = 1032
DELTAS = ((0, -1), (0, 1), (-1, 0), (1, 0))


def main(mode, directory):
    if mode == "scripts":
        subprocess.run(["tools/armips", "armips/scr_seq/scr_seq_route29_runner.s"],
                       cwd=ROOT, check=True)
        path = directory / "2_225"
        data = path.read_bytes()
        for script, name in ((TALK_SCRIPT, "runner"), (BATTLE_SCRIPT, "battle")):
            body = (ROOT / f"build/route29_{name}.bin").read_bytes()
            data = append_preserving_layout(data, body, script - 1)
        path.write_bytes(data)
    elif mode == "events":
        path = directory / "2_030"
        bgs, objects, warps, coords = parse_zone_event(path.read_bytes())
        found = {}
        for obj in objects:
            object_id, sprite = struct.unpack_from("<2H", obj)
            if object_id in VANILLA_NPCS:
                found[object_id] = sprite
        if found != VANILLA_NPCS:
            raise ValueError(f"Route 29 NPCs do not match: {found}")
        objects = [obj for obj in objects if struct.unpack_from("<H", obj)[0] not in VANILLA_NPCS]
        if len(coords) != 16 or struct.unpack_from("<H", coords)[0] != TUTORIAL_SCRIPT:
            raise ValueError("Route 29 tutorial trigger does not match")
        coords = b""

        ids = {struct.unpack_from("<H", obj)[0] for obj in objects}
        occupied = {struct.unpack_from("<HH", obj, 24) for obj in objects}

        def add(object_id, sprite, script, facing, x, z):
            if object_id in ids or (x, z) in occupied:
                raise ValueError(f"Route 29 object {object_id} conflicts with another event")
            ids.add(object_id)
            occupied.add((x, z))
            # Unbounded ranges allow the full route.
            objects.append(struct.pack("<14Hi", object_id, sprite, 1, 0, 0, script, facing,
                                       0, 0, 0, 0xffff, 0xffff, x, z, 0))

        trainers = [None] * RUNNERS + SEARCHERS + DUELISTS
        for index, (x, z, facing, sprite) in enumerate(trainers[RUNNERS:], RUNNERS):
            duelist = index >= RUNNERS + len(SEARCHERS)
            add(FIRST_ID + index, sprite, BATTLE_SCRIPT if duelist else TALK_SCRIPT, facing, x, z)
        for index, (x, z, facing, _) in enumerate(trainers[RUNNERS:], RUNNERS):
            dx, dz = DELTAS[facing]
            if index >= RUNNERS + len(SEARCHERS):
                dx, dz = -dx, -dz
            add(FIRST_ID + len(trainers) + index, MARILL, 0, facing, x - dx, z - dz)
        write_events(path, bgs, objects, warps, coords)
    else:
        raise ValueError(mode)


if __name__ == "__main__":
    main(sys.argv[1], Path(sys.argv[2]))
