"""Remove the original NPCs that living trainers replace, keeping the IDs of trees and items, and check
the events of every map with living trainers.

The game creates the living trainers itself as the player explores, so they are not in the event
list. See src/field/route29_runner.c.
"""
from pathlib import Path
import struct
import sys

from ndspy.rom import NintendoDSRom

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from patch_zone_event_r32pc_rod_guru import parse_zone_event
from patch_r32_outdoor_rod_guru import write_events
from gen_living_trainer_spots import check_events, event_members
from living_trainer_npcs import VANILLA_NPCS

# Leftover tutorial trigger on Route 29. The open-world intro skips the errand that arms it,
# but its script needs objects 6 and 7, so remove it along with them.
ROUTE_29, TUTORIAL_SCRIPT = 33, 2


def main(directory):
    members = event_members(NintendoDSRom.fromFile(ROOT / "rom.nds"))
    for header, npcs in VANILLA_NPCS.items():
        path = directory / f"2_{members[header]:03}"
        bgs, objects, warps, coords = parse_zone_event(path.read_bytes())
        found = dict(struct.unpack_from("<2H", obj) for obj in objects)
        found = {object_id: sprite for object_id, sprite in found.items() if object_id in npcs}
        if found != npcs:
            raise ValueError(f"The NPCs of map {header} do not match: {found}")
        objects = [obj for obj in objects if struct.unpack_from("<H", obj)[0] not in npcs]
        if header == ROUTE_29:
            if len(coords) != 16 or struct.unpack_from("<H", coords)[0] != TUTORIAL_SCRIPT:
                raise ValueError("Route 29 tutorial trigger does not match")
            coords = b""
        write_events(path, bgs, objects, warps, coords)
    check_events(directory)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
