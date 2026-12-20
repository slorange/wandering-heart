"""Pack the edited pocket glyphs into the existing Bag OBJ sheet."""
from pathlib import Path
import sys

from ndspy.narc import NARC
from PIL import Image


# All pocket palettes share the same three glyph colors. Index 0 is transparent.
COLORS = {
    (34, 177, 76): 0,  # Apricorn's green key
    (255, 255, 255): 11,
    (0, 115, 255): 12,
    (148, 213, 255): 13,
}


def pack(source, destination):
    archive = NARC.fromFile(source)
    sheet = bytearray(archive.files[51])
    if sheet[:4] != b"RGCN" or len(sheet) != 48 + 330 * 32:
        raise ValueError("Unexpected Bag OBJ sheet")

    for name, first_tile, height in [("Apricorn", 38, 16), ("Valuables", 42, 24)]:
        path = Path("data/graphics/bag/tabs") / f"{name}.png"
        with Image.open(path) as image:
            if image.size != (16, height):
                raise ValueError(f"{path} must be 16 x {height}")
            pixels = image.convert("RGBA")
        for y in range(height):
            for x in range(16):
                r, g, b, alpha = pixels.getpixel((x, y))
                index = 0 if alpha == 0 else COLORS.get((r, g, b))
                if index is None or alpha not in (0, 255):
                    raise ValueError(f"Unsupported pixel in {path} at ({x}, {y})")
                tile = first_tile + (y // 8) * 2 + x // 8
                offset = 48 + tile * 32 + (y % 8) * 4 + (x % 8) // 2
                shift = 4 * (x % 2)
                sheet[offset] = (sheet[offset] & ~(15 << shift)) | (index << shift)
    archive.files[51] = bytes(sheet)
    archive.saveToFile(destination)


if __name__ == "__main__":
    pack(*sys.argv[1:])
