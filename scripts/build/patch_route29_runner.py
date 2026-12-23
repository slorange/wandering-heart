"""Remove Route 29's original NPCs, keeping the IDs of its trees and item, and check the events of
every map with living trainers.

The game creates the living trainers itself as the player explores, so they are not in the event
list. See src/field/route29_runner.c.
"""
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from patch_zone_event_r32pc_rod_guru import parse_zone_event
from patch_r32_outdoor_rod_guru import write_events
from gen_living_trainer_spots import check_events
from route29_vanilla_npcs import VANILLA_NPCS

# Leftover tutorial trigger. The open-world intro skips the errand that arms it,
# but its script needs objects 6 and 7, so remove it along with them.
TUTORIAL_SCRIPT = 2


def main(directory):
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
    write_events(path, bgs, objects, warps, coords)
    check_events(directory)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
