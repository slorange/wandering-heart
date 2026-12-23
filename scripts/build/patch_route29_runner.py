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
from gen_living_trainer_spots import check_events

# Original NPCs to remove, as object ID to expected sprite. Lyra or Ethan (6)
# and Marill (7) only appear in the catching tutorial.
VANILLA_NPCS = {0: 317, 1: 332, 2: 322, 3: 326, 6: 102, 7: 1032, 10: 326}
# Leftover tutorial trigger. The open-world intro skips the errand that arms it,
# but its script needs objects 6 and 7, so remove it along with them.
TUTORIAL_SCRIPT = 2

# The game creates the living trainers itself as the player explores, so they
# are not in the event list. See src/field/route29_runner.c.
# Each line of their dialogue is a script.
SCRIPTS = range(10, 36)


def main(mode, directory):
    if mode == "scripts":
        subprocess.run(["tools/armips", "armips/scr_seq/scr_seq_route29_runner.s"],
                       cwd=ROOT, check=True)
        path = directory / "2_225"
        data = path.read_bytes()
        for script in SCRIPTS:
            body = (ROOT / f"build/route29_line_{script}.bin").read_bytes()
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
        write_events(path, bgs, objects, warps, coords)
        check_events(path.read_bytes())
    else:
        raise ValueError(mode)


if __name__ == "__main__":
    main(sys.argv[1], Path(sys.argv[2]))
