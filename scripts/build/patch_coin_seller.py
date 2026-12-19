"""Add a Coin seller on each Voltorb Flip floor."""
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from append_scr_seq_script import append_preserving_layout, find_scrdef_end
from patch_zone_event_r32pc_rod_guru import parse_zone_event
from patch_r32_outdoor_rod_guru import write_events

# Script member, event member, original script count
FLOORS = [(910, 488, 5), (806, 489, 4)]


def main(mode, directory):
    if mode == "scripts":
        subprocess.run(["tools/armips", "armips/scr_seq/scr_seq_coin_seller.s"], check=True, cwd=ROOT)
    for bank, zone, count in FLOORS:
        if mode == "scripts":
            path = directory / f"2_{bank}"
            data = path.read_bytes()
            assert find_scrdef_end(data)[1] == count
            body = (ROOT / f"build/coin_seller_{bank}.bin").read_bytes()
            path.write_bytes(append_preserving_layout(data, body, count))
        elif mode == "events":
            path = directory / f"2_{zone}"
            bgs, objects, warps, coords = parse_zone_event(path.read_bytes())
            # Goldenrod prize clerk sprite, facing south beside the entrance.
            assert all(struct.unpack_from("<H", obj)[0] != 3 for obj in objects)
            assert all(struct.unpack_from("<HH", obj, 24) != (9, 10) for obj in objects)
            objects.append(struct.pack("<14HI", 3, 341, 0, 0, 0, count + 1, 1, 0, 0, 0, 0, 0, 9, 10, 0))
            write_events(path, bgs, objects, warps, coords)
        else:
            raise ValueError(mode)


if __name__ == "__main__":
    main(sys.argv[1], Path(sys.argv[2]))
