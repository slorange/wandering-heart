"""Exercise overlay 53 and interpret Mom's choice handoff in the built ROM."""
import itertools
from pathlib import Path
import struct

from ndspy.narc import NARC
from ndspy.rom import NintendoDSRom
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_HOOK_CODE
from unicorn.arm_const import (
    UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_PC,
    UC_ARM_REG_LR, UC_ARM_REG_SP, UC_ARM_REG_CPSR,
)

ROOT = Path(__file__).resolve().parents[2]
MAPS = [60, 73, 74, 76, 78, 77, 75, 87, 89, 49, 50, 51, 52, 59, 53, 55, 54, 56]
WARPS = [1, 8, 4, 14, 1, 6, 7, 4, 4, 0, 1, 5, 2, 14, 2, 6, 3, 8]
STARTERS = [(1, 152, 252, 387), (4, 155, 255, 390), (7, 158, 258, 393)]
CITY, STARTER = 0x4031, 0x4030


def check_mom(script):
    script += bytes(4)  # allow two-operand lookahead at the final return
    start = script.index(struct.pack('<HHH', 41, 0x4006, 0)) - 19  # call warp, checkflag, branch, hide
    assert start > struct.unpack_from('<I', script)[0]
    for city, grass, fire, water in itertools.product(range(18), range(4), range(4), range(4)):
        values = {CITY: city, STARTER: grass + fire * 4 + water * 16}
        stack, party, flags = [], [], []
        pc, warp, registered = start, None, None
        for _ in range(220):
            op, a, b = struct.unpack_from('<3H', script, pc)
            pc += 2
            if op == 96:  # lockall at _mom_begin
                break
            if op == 17:
                cmp = values[a] - b
                pc += 4
            elif op == 32:
                cmp = int(a in flags) - 1  # condition 1 means the flag is set
                pc += 2
            elif op == 30:
                flags.append(a)
                pc += 2
            elif op in (22, 26, 28):
                take = True
                if op == 28:
                    take = (cmp < 0, cmp == 0, cmp > 0, cmp <= 0, cmp >= 0, cmp != 0)[script[pc]]
                    pc += 1
                delta, = struct.unpack_from('<i', script, pc)
                pc += 4
                if op == 26:
                    stack.append(pc)
                if take:
                    pc += delta
            elif op == 27:
                pc = stack.pop()
            elif op in (39, 40, 41, 42):
                if op == 39:
                    values[a] += b
                elif op == 40:
                    values[a] -= b
                else:
                    values[a] = b if op == 41 else values[b]
                pc += 4
            elif op == 240:
                warp = (values[a], values[b])
                pc += 10
            elif op == 137:
                assert b == 5
                party.append(a)
                values[0x800C] = 1
                pc += 12
            elif op == 354:
                values[b] = party[a]
                pc += 4
            elif op == 131:
                registered = values[a]
                pc += 2
            else:
                assert op in (746, 747), (op, pc)
        else:
            raise AssertionError('Mom script did not reach the grants')
        assert warp == (MAPS[city], WARPS[city]), (city, warp)
        assert party == [STARTERS[0][grass], STARTERS[1][fire], STARTERS[2][water]]
        assert registered == party[0] and flags == [106] and values[STARTER] == grass and not stack


def check_oak(rom):
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    for addr, size in [(0x02000000, 0x400000), (0x04000000, 0x2000),
                       (0x05000000, 0x1000), (0x06200000, 0x20000)]:
        cpu.mem_map(addr, size)
    cpu.mem_write(rom.arm9RamAddress, bytes(rom.arm9))
    overlay = rom.loadArm9Overlays({53})[53]
    cpu.mem_write(overlay.ramAddress, bytes(overlay.data))
    ctx, save, bg, stop = 0x02300000, 0x02310000, 0x02320000, 0x02330000
    system = 0x021D110C
    icons = NARC(rom.getFileByName('a/0/2/0')).files
    addons = NARC(rom.getFileByName('a/0/2/8')).files
    messages = NARC(rom.getFileByName('a/0/2/7')).files
    assert struct.unpack_from('<H', messages[219])[0] == 80
    regs = (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)
    values, labels, dialog = {}, [], []

    def native(uc, address, size, user):
        assert uc.reg_read(UC_ARM_REG_CPSR) & 32, hex(address)
        a, b, c, d = [uc.reg_read(r) for r in regs]
        result = 0
        if address == 0x021E611C:
            assert a == ctx
            dialog.append((b, c))
            result = 1
        elif address == 0x0200BAF8:
            assert b == 27 and c in (219, 545) and d == 80
            result = c
        elif address == 0x02026354:
            result = save + 0x100
        elif address == 0x02007560:
            n, = struct.unpack('<I', uc.mem_read(uc.reg_read(UC_ARM_REG_SP), 4))
            buf = (icons if b == 20 else addons)[c][d:d+n]
            assert len(buf) == n
            uc.mem_write(a, bytes(buf))
        elif address == 0x0200BB6C:
            labels.append((a, b))
        elif address == 0x020030A0:
            result = d // 2
        elif address == 0x020503D0:
            assert a == save
            result = save + 0x800
        uc.reg_write(UC_ARM_REG_R0, result)
        uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))

    # Stub engine services, run the actual per-frame dispatcher, input, graphics
    # transfers, save handoff and exit. Do not boot the game.
    for address in (0x021E611C, 0x0200BAF8, 0x02026354, 0x02007560, 0x0200BB6C,
                    0x020030A0, 0x020200FC, 0x020503D0, 0x0200604C,
                    0x02026380, 0x0200BB44):
        cpu.hook_add(UC_HOOK_CODE, native, begin=address, end=address)

    def frame(keys=0, touch=None):
        labels.clear()
        cpu.mem_write(system + 0x48, struct.pack('<I', keys))
        cpu.mem_write(system + 0x60, struct.pack('<HHH', *(touch or (0, 0)), int(touch is not None)))
        cpu.reg_write(UC_ARM_REG_SP, 0x023FF000)
        cpu.reg_write(UC_ARM_REG_LR, stop + 1)
        cpu.reg_write(UC_ARM_REG_R0, ctx)
        cpu.emu_start(0x021E6F9D, stop, count=3000000)
        assert cpu.reg_read(UC_ARM_REG_PC) == stop, hex(cpu.reg_read(UC_ARM_REG_PC))
        packed, city = struct.unpack('<HH', cpu.mem_read(save + 0x860, 4))
        if packed != 0xFFFF or city != 0xFFFF:
            values.update({STARTER: packed, CITY: city})
        return struct.unpack('<I', cpu.mem_read(ctx + 12, 4))[0]

    def check_icon(species, x, y, selected, review=False):
        # Decode the actual 4bpp screen tiles and compare against the ROM icon.
        pixels = cpu.mem_read(0x06210000, 768 * 32)
        tilemap = struct.unpack('<768H', cpu.mem_read(0x0620F800, 1536))
        palette = struct.unpack('<256H', cpu.mem_read(0x05000400, 512))
        source = icons[7 + species][48:560]
        bank = addons[9][species]
        original = struct.unpack_from('<16H', icons[0], 40 + bank * 32)
        fill, edge = (11, 6) if selected else (3, 4)
        for dy in range(32):
            for dx in range(32):
                tile = (dy // 8) * 4 + dx // 8
                offset = dy % 8 * 4 + dx % 8 // 2
                shift = dx % 2 * 4
                color = (source[tile * 32 + offset] >> shift) & 15
                entry = tilemap[(y + dy) // 8 * 32 + (x + dx) // 8]
                actual = (pixels[(entry & 1023) * 32 + offset] >> shift) & 15
                if review and dy == 0:
                    assert not color and not actual and palette[0] == palette[12 * 16 + 5]
                    continue
                bg_color = edge if review and (dy < 3 or dy >= 30) else fill
                expected = original[color] if color else palette[12 * 16 + bg_color]
                assert actual and palette[(entry >> 12) * 16 + actual] == expected, (species, dx, dy)

    def check_gaps():
        tiles = cpu.mem_read(0x06210000, 768 * 32)
        tilemap = struct.unpack('<768H', cpu.mem_read(0x0620F800, 1536))
        palette = struct.unpack('<256H', cpu.mem_read(0x05000400, 512))
        sky = palette[12 * 16 + 5]
        for gap in (56, 88, 120):
            for y in (gap - 1, gap, gap + 1):
                for x in range(6, 250):
                    entry = tilemap[y // 8 * 32 + x // 8]
                    byte = tiles[(entry & 1023) * 32 + y % 8 * 4 + x % 8 // 2]
                    index = (byte >> (4 * (x % 2))) & 15
                    color = palette[(entry >> 12) * 16 + index if index else 0]
                    assert (color == sky) == (y == gap), (x, y)

    for use_touch in (False, True):
        cpu.mem_write(overlay.ramAddress + len(overlay.data), bytes(overlay.bssSize))
        cpu.mem_write(ctx, struct.pack('<7I', 80, save, 0, 103, 0, 0, bg))
        cpu.mem_write(bg + 4 * 44 + 0x1f, bytes([32]))  # native 4bpp sub BG0
        cpu.mem_write(0x04001000, struct.pack('<I', 0x11900))
        cpu.mem_write(0x06200000, b'\x5a' * 0x20000)
        cpu.mem_write(0x05000400, b'\x77' * 512)
        dialog.clear()
        cpu.mem_write(save + 0x860, b'\xff' * 4)
        values.clear()
        assert frame() == 103 and dialog == [(63, 0)] and (219, 64) in labels
        assert frame() == 103 and not labels
        if use_touch:
            cpu.mem_write(system + 0x5C, struct.pack('<I', 1))
            frame(touch=(185, 153))
            assert not labels and cpu.mem_read(system + 0x5C, 4) == bytes(4)
            frame(touch=(180, 32))
            assert (545, 20) in labels
            frame(touch=(45, 155))  # Fuchsia
            for kind in range(3):
                for pick, species in enumerate(STARTERS[kind]):
                    check_icon(species, 48 + 128 * (pick % 2), 32 + 72 * (pick // 2), pick == 0)
                for key, pick in ((0x10, 1), (0x80, 3), (0x20, 2), (0x40, 0)):
                    frame(key)
                    check_icon(STARTERS[kind][pick], 48 + 128 * (pick % 2), 32 + 72 * (pick // 2), True)
                if kind < 2:
                    frame(1)
            frame(2)
            frame(2)
            frame(touch=(170, 115))  # Turtwig
            frame(touch=(30, 45))  # Charmander
            frame(touch=(40, 125))  # Mudkip
            assert (545, 20) in labels and (545, 31) in labels
            check_gaps()
            frame(touch=(120, 88))
            assert not labels and not values
            check_icon(387, 88, 56, False, True)
            check_icon(4, 88, 88, False, True)
            check_icon(258, 88, 120, False, True)
            frame(0x40)
            check_gaps()
            check_icon(258, 88, 120, True, True)
            frame(touch=(100, 103))  # edit Fire
            frame(touch=(165, 45))  # Cyndaquil
            assert (545, 23) in labels
            frame(touch=(137, 38))  # edit city and cancel
            frame(touch=(50, 34))
            frame(touch=(28, 180))
            assert (545, 20) in labels and not values
            frame(touch=(190, 180))
            assert values == {CITY: 17, STARTER: 0x27}, values
        else:
            for key in (0x80, 0x10, 1, 0x10, 1, 2, 1, 0x80, 1, 0x80, 0x10, 1):
                frame(key)
            assert not values and (219, 70) in labels
            frame(1)
            assert values == {CITY: 3, STARTER: 0x39}, values
        assert cpu.mem_read(0x06200000, 0x20000) == b'\x5a' * 0x20000
        assert cpu.mem_read(0x05000400, 512) == b'\x77' * 512
        assert cpu.mem_read(0x04001000, 4) == struct.pack('<I', 0x11900)
        assert frame() == 110 and dialog == [(63, 0), (43, 1)]


if __name__ == '__main__':
    game = NintendoDSRom.fromFile(str(ROOT / 'test.nds'))
    check_mom(NARC(game.getFileByName('a/0/1/2')).files[845])
    print('OK: all 1,152 home warps and starter trios in the Mom script')
    check_oak(game)
    print('OK: Oak dispatcher, all 12 icon backgrounds, one-pixel review gaps, buttons, touch, review edits, cancellation, handoff and screen restoration')
