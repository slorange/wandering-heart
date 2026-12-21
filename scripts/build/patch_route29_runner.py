"""Append the Route 29 runner without renumbering the original events."""
from pathlib import Path
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from append_scr_seq_script import append_preserving_layout
from patch_zone_event_r32pc_rod_guru import parse_zone_event
from patch_r32_outdoor_rod_guru import write_events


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
        if any(struct.unpack_from("<H", obj)[0] == 13 for obj in objects):
            raise ValueError("Route 29 object 13 already in use")
        # Movement 1 has custom callbacks. Unbounded ranges allow the full route.
        objects.append(struct.pack("<14Hi", 13, 318, 1, 0, 0, 10, 2,
                                   0, 0, 0, 0xffff, 0xffff, 665, 398, 0))
        write_events(path, bgs, objects, warps, coords)
    else:
        raise ValueError(mode)


if __name__ == "__main__":
    main(sys.argv[1], Path(sys.argv[2]))
