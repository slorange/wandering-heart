"""Append six Route 29 trainer pairs without renumbering the original events."""
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from append_scr_seq_script import append_preserving_layout
from patch_zone_event_r32pc_rod_guru import parse_zone_event
from patch_r32_outdoor_rod_guru import write_events

# East to west. Alternate directions so three pairs approach one another.
# The two sprite choices per runner share the route's existing graphics where possible.
RUNNERS = [
    (665, 398, 2, 318, 319),
    (652, 409, 0, 320, 317),
    (633, 402, 3, 345, 346),
    (626, 398, 3, 319, 321),
    (604, 391, 1, 317, 318),
    (582, 400, 3, 346, 320),
]

# Valid map-event placeholder until Route29Runner_Init rolls a species.
MARILL = 1032
DELTAS = ((0, -1), (0, 1), (-1, 0), (1, 0))


def main(mode, directory):
    if mode == "scripts":
        subprocess.run(["tools/armips", "armips/scr_seq/scr_seq_route29_runner.s"],
                       cwd=ROOT, check=True)
        path = directory / "2_225"
        body = (ROOT / "build/route29_runner.bin").read_bytes()
        path.write_bytes(append_preserving_layout(path.read_bytes(), body, 9))
    elif mode == "events":
        path = directory / "2_030"
        bgs, objects, warps, coords = parse_zone_event(path.read_bytes())
        ids = {struct.unpack_from("<H", obj)[0] for obj in objects}
        occupied = {struct.unpack_from("<HH", obj, 24) for obj in objects}
        for index, (x, z, facing, sprite, alternate) in enumerate(RUNNERS):
            if 13 + index in ids or (x, z) in occupied:
                raise ValueError(f"Route 29 runner {index} conflicts with another event")
            occupied.add((x, z))
            # Movement 1 uses param0 for the alternate sprite. Unbounded ranges
            # allow the full route. All six use the same local talk script.
            objects.append(struct.pack("<14Hi", 13 + index, sprite, 1, 0, 0, 10, facing,
                                       alternate, 0, 0, 0xffff, 0xffff, x, z, 0))
        # Keep the six existing runner IDs. Partner IDs follow in the same order.
        for index, (x, z, facing, _, _) in enumerate(RUNNERS):
            dx, dz = DELTAS[facing]
            x, z = x - dx, z - dz
            partner_id = 13 + len(RUNNERS) + index
            if partner_id in ids or (x, z) in occupied:
                raise ValueError(f"Route 29 partner {index} conflicts with another event")
            occupied.add((x, z))
            objects.append(struct.pack("<14Hi", partner_id, MARILL, 1, 0, 0, 0,
                                       facing, 0, 0, 0, 0xffff, 0xffff, x, z, 0))
        write_events(path, bgs, objects, warps, coords)
    else:
        raise ValueError(mode)


if __name__ == "__main__":
    main(sys.argv[1], Path(sys.argv[2]))
