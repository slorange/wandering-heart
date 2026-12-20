"""Install Oak's picker after the legacy intro patch/restore step."""
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
SIZE = 0x2FA0
HOOK = 0x2332  # State 103 calls OakDialog for the farewell.
ORIGINAL = bytes.fromhex('FE F7 73 FA')


def install():
    path = ROOT / 'base/overlay/overlay_0053.bin'
    table = ROOT / 'base/overarm9.bin'
    data = bytearray(path.read_bytes())
    entries = bytearray(table.read_bytes())
    index = 53 * 32
    ident, address, size, bss = struct.unpack_from('<4I', entries, index)
    if (ident, address, size) != (53, 0x021E5900, len(data)):
        raise ValueError('Unexpected Oak overlay table entry')
    offset = SIZE - (HOOK + 4)
    branch = struct.pack('<HH', 0xF000 | (offset >> 12), 0xF800 | ((offset >> 1) & 0x7FF))
    if size > SIZE:
        if data[-8:] != b'OAK1\0\0\0\0' or data[HOOK:HOOK+4] != branch:
            raise ValueError('Unknown extension on Oak overlay')
        del data[SIZE:]
        data[HOOK:HOOK+4] = ORIGINAL
    elif bss:
        raise ValueError('Unexpected existing Oak BSS')
    if len(data) != SIZE or data[HOOK:HOOK+4] != ORIGINAL:
        raise ValueError('Oak farewell call moved')
    bss = 0
    config = (ROOT / 'include/config.h').read_text()
    if re.search(r'^#define\s+OPENWORLD_STORY_SKIP_AND_STARTING_ITEMS\b', config, re.M):
        payload = (ROOT / 'build/oak_intro.bin').read_bytes()
        bss, marker, zero = struct.unpack_from('<3I', payload, len(payload) - 12)
        if (marker, zero) != (0x314B414F, 0) or address + SIZE + len(payload) + bss >= 0x021F9380:
            raise ValueError('Invalid Oak payload')
        data[HOOK:HOOK+4] = branch
        data.extend(payload)
    struct.pack_into('<II', entries, index + 8, len(data), bss)
    path.write_bytes(data)
    table.write_bytes(entries)
    print(f'Oak choices: overlay 53 size {len(data)}, BSS {bss}')


if __name__ == '__main__':
    install()
