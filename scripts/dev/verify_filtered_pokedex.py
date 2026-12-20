"""Check National search data and run the list and counter routines in test.nds."""
from pathlib import Path
import struct

import ndspy.narc
import ndspy.rom
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_SP

ROOT = Path(__file__).resolve().parents[2]
# Independent fixture in National numbers. Engine IDs skip 50 form slots after Arceus.
EXTRAS = (636, 637, 700, 862, 863, 864, 865, 866, 899, 900, 901, 903, 904, 979, 980, 981, 982)
ROSTER = list(range(1, 494)) + [number + 50 for number in EXTRAS]


def check_archive(rom):
    files = ndspy.narc.NARC(rom.getFileByName('a/2/1/4')).files
    lists = {i: [x for x, in struct.iter_unpack('<H', files[i])] for i in range(11, 102)}
    assert lists[11] == ROSTER
    assert len(lists[12]) == 256
    for member, rows in lists.items():
        assert len(rows) == len(set(rows)) and set(rows) <= set(ROSTER), member
    for member in range(13, 18):
        assert sorted(lists[member]) == ROSTER
    for group in (range(18, 44), range(79, 93), range(93, 102)):
        assert sorted(x for i in group for x in lists[i]) == ROSTER
    for group in (range(18, 44), range(93, 102)):
        assert [x for i in group for x in lists[i]] == lists[13]
    for member, metric in ((14, 1), (16, 0)):
        values = [struct.unpack_from('<I', files[metric], x * 4)[0] for x in lists[member]]
        assert min(values) > 0 and values == sorted(values, reverse=True)
        assert lists[member + 1] == lists[member][::-1]
    for species in ROSTER:
        assert species in lists[79 + files[2][species]]
    personal = ndspy.narc.NARC(rom.getFileByName('a/0/0/2')).files
    for member, type_id in enumerate([*range(9), *range(10, 18)], 62):
        assert lists[member] == [x for x in ROSTER if type_id in personal[x][6:8]], member


def check_code(rom):
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    cpu.mem_map(0x02000000, 0x400000)
    cpu.mem_write(rom.arm9RamAddress, bytes(rom.arm9))
    overlay = rom.loadArm9Overlays({18})[18]
    cpu.mem_write(overlay.ramAddress, bytes(overlay.data))

    def call(address, first, second=0, stop=0x023F0000):
        cpu.reg_write(UC_ARM_REG_R0, first)
        cpu.reg_write(UC_ARM_REG_R1, second)
        cpu.reg_write(UC_ARM_REG_SP, 0x023FF000)
        cpu.reg_write(UC_ARM_REG_LR, 0x023F0001)
        cpu.emu_start(address | 1, stop, count=200000)
        assert cpu.reg_read(UC_ARM_REG_PC) == stop, hex(address)
        return cpu.reg_read(UC_ARM_REG_R0)

    dex, work, seen, output = 0x02300000, 0x02302000, 0x02304000, 0x02308000
    for flags in (set(), {1, 494, 544, 686, 750, 1032, 1075}, set(range(1, 1076))):
        bits = sum(1 << (x - 1) for x in flags).to_bytes(140, 'little')
        cpu.mem_write(dex + 0x400, bits)
        cpu.mem_write(dex + 4, bytes(len(bits)))
        count = len(flags.intersection(ROSTER))
        assert call(0x02029E48, dex) == count
        assert call(0x02029E0C, dex) == 0
        cpu.mem_write(dex + 4, bits)
        assert call(0x02029E0C, dex) == count

    for row, species in enumerate(ROSTER, 1):
        # Cursor restore and both number palettes, stopping just before rendering.
        assert call(0x021EDDD4, 1, species, 0x021EDDD8) == row
        for address in (0x021E6B74, 0x021E6B8E):
            call(address, work, row, 0x021E6A98)
            assert cpu.reg_read(UC_ARM_REG_R1) == (species if row <= 493 else species - 50)

    for offset, value in ((0x878, seen), (0x1030, output), (0x1858, 1)):
        cpu.mem_write(work + offset, struct.pack('<I', value))
    for subset in ([], [1, 493, 686, 750, 1031], ROSTER):
        cpu.mem_write(work + 0x102C, struct.pack('<H', len(subset)))
        cpu.mem_write(seen, b''.join(struct.pack('<HH', x, 2) for x in subset))
        call(0x021F8884, work, 1)
        assert call(0x021F891C, work, 1) == (ROSTER.index(subset[-1]) + 1 if subset else 0)
        assert call(0x021F891C, work, 0) == len(subset)
        for row, species in enumerate(ROSTER):
            entry = struct.unpack('<HH', cpu.mem_read(output + 4 * row, 4))
            assert entry == ((species, 2) if species in subset else (0, 0)), row


if __name__ == '__main__':
    rom = ndspy.rom.NintendoDSRom.fromFile(str(ROOT / 'test.nds'))
    check_archive(rom)
    check_code(rom)
    print('OK: 510 National entries, search lists, counters, cursor, numbers and sparse rows')
