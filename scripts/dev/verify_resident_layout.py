#!/usr/bin/env python3
"""Verify the expanded resident region, loader entry, prefix and packed ranges."""
from pathlib import Path
import struct

import ndspy.rom
import ndspy.codeCompression
from verify_abra_travel_arm import Machine, ROOT, REGS
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R4, UC_ARM_REG_PC, UC_ARM_REG_SP

BASE, LIMIT, PREFIX = 0x023D3000, 0x023E0000, 0x60
EXTENSION_START, FORM_START, DREAM_BALL = 0x023C2400, 0x023C1900, 0x023DFF00


def main():
    rom = ndspy.rom.NintendoDSRom.fromFile(str(ROOT / 'test.nds'))
    entries = [struct.unpack_from('<8I', rom.arm9OverlayTable, p)
               for p in range(0, len(rom.arm9OverlayTable), 32)]
    root = entries[129]
    assert root[1:4] == (BASE, LIMIT-BASE, 0)
    data = bytes(rom.files[root[6]])
    blob = (ROOT / 'build/output.bin').read_bytes()
    reserved_offset = DREAM_BALL - BASE
    assert data[PREFIX:PREFIX+len(blob)] == blob and len(data) == root[2]
    assert not any(data[PREFIX+len(blob):reserved_offset])
    assert struct.unpack_from('<4I', data, reserved_offset+0x40) == (369,370,371,372)
    assert data.startswith(b'hg-engine rocks!')
    for table in (rom.arm9OverlayTable, rom.arm7OverlayTable):
        for p in range(0, len(table), 32):
            ident, start, size, bss, *_ = struct.unpack_from('<8I', table, p)
            if table is rom.arm9OverlayTable and ident == 129:
                continue
            assert not (start < LIMIT and start+size+bss > BASE), ('resident overlap', ident)
    for ident in (130, 131):
        entry = entries[ident]
        assert entry[1] == EXTENSION_START and sum(entry[1:4]) <= BASE
    assert sum(entries[136][1:4]) <= entries[139][1] == FORM_START
    assert sum(entries[139][1:4]) <= EXTENSION_START

    # Native trainer-AI BLs must now land inside the relocated 96-byte prefix.
    ai_entry = entries[10]
    ai = bytes(rom.files[ai_entry[6]])
    if ai_entry[7] & 0x1000000:
        ai = ndspy.codeCompression.decompress(ai)
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB
    dis = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
    for off in (0x3E8,0xDFC,0xF04,0xF30,0x1278,0x180C):
        ins = next(dis.disasm(ai[off:off+4], ai_entry[1]+off))
        assert ins.mnemonic == 'bl'
        target = int(ins.op_str.lstrip('#'), 16)
        assert BASE <= target < BASE+PREFIX, ('AI prefix target', hex(target))

    class BootMachine(Machine):
        def __init__(self):
            super().__init__()
            self.loaded = False
            self.uc.mem_write(rom.arm9RamAddress, bytes(rom.arm9))

        def hook(self, uc, addr, size, unused):
            if addr == 0x02007000:
                assert uc.reg_read(UC_ARM_REG_R0) == 129
                assert uc.reg_read(UC_ARM_REG_R4) == 2
                assert uc.reg_read(UC_ARM_REG_R1) == 0xFFFFFFFF
                uc.mem_write(BASE, data)
                self.loaded = True
                uc.reg_write(UC_ARM_REG_R0, 1)
                # The native loader's skipped prologue pushed r3-r7/lr.
                sp = uc.reg_read(UC_ARM_REG_SP)
                saved = struct.unpack('<6I', uc.mem_read(sp,24))
                uc.reg_write(UC_ARM_REG_SP,sp+24)
                uc.reg_write(UC_ARM_REG_PC,saved[-1])
                return
            return super().hook(uc, addr, size, unused)

    m = BootMachine()
    # The field code at 021FF900 is also occupied by other overlay owners.
    # All cross-transition bindings must be disjoint and in the resident tail.
    tail = DREAM_BALL + 0x60
    for name, length in [('sPersistFieldSysPtr',4), ('sWildLevelCapDebug',32),
                         ('sWildCapCache',8), ('gEcologyActiveMethod',1), ('gAbraTravelMapArgs',4)]:
        addr = m.symbols[name]
        assert tail <= addr and addr + length <= LIMIT, (name, hex(addr))
        assert not any(data[addr-BASE:addr-BASE+length]), name
        tail = addr + length
    picker = rom.loadArm9Overlays([101])[101]
    offset = 0x021FB300 - picker.ramAddress
    assert struct.pack('<I', m.symbols['gAbraTravelMapArgs']) in picker.data[offset:offset+32]
    m.call(0x02110334)
    assert m.loaded and bytes(m.uc.mem_read(BASE,len(data))) == data
    assert m.call('CenterHub_GetOrigin',0x030F0000) == 5
    print(f'OK: relocated boot loader, resident execution, AI prefix branches, packed bytes and overlay ranges; 129 has {reserved_offset-PREFIX-len(blob)} B free before Dream Ball')


if __name__ == '__main__':
    main()
