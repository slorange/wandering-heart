"""Append hybrid shiny icons without changing existing a/0/2/0 member IDs.

shiny_icons.json contains the final RGB555 banks and per-icon index maps
fitted offline to Starwolff colors and HGSS battle/follower color pairs.
Each hex digit maps one normal 4bpp index. Both frames use the same map.
"""
import json
from pathlib import Path
import struct
import sys

from ndspy.narc import NARC


def pack(source, destination):
    archive = NARC.fromFile(source)
    spec = json.loads(Path("data/graphics/shiny_icons.json").read_text(encoding="utf-8"))
    # Layout shared with shiny_icons.h. Palette zero in each bank is transparent.
    count = len(archive.files)
    if count != 1483 or len(spec["palettes"]) != 6:
        raise ValueError("Update the shiny icon directory layout")
    directory = bytearray()
    for colors in spec["palettes"]:
        directory.extend(struct.pack("<16H", 0, *colors))
    directory.extend(bytes(4 * count))
    archive.files.append(directory)
    for key, (bank, digits, name) in spec["members"].items():
        member = int(key)
        if not 7 < member < count or member in (501, 502) or not 0 <= bank < 6:
            raise ValueError(f"Invalid shiny entry for {name}")
        icon = archive.files[member]
        if len(icon) != 1072 or icon[:4] != b"RGCN":
            raise ValueError(f"Expected two 32x32 frames for {name}")
        indices = [int(c, 16) for c in digits]
        if len(indices) != 16 or indices[0] or 0 in indices[1:]:
            raise ValueError(f"Invalid transparency for {name}")
        table = bytes(indices[x & 15] | indices[x >> 4] << 4 for x in range(256))
        struct.pack_into("<HBB", directory, 192 + 4 * member, len(archive.files), bank, 0)
        archive.files.append(icon[:48] + icon[48:].translate(table))
    archive.saveToFile(destination)


if __name__ == "__main__":
    pack(*sys.argv[1:])
