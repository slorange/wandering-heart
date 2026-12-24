#!/usr/bin/env python3
"""Run packed overlay 152 with native adapters and check its synchronous lifetime."""
import re
import struct
import sys

import ndspy.rom
import ndspy.narc
from verify_abra_travel_arm import Machine, ROOT, REGS, FS, CTX, PROFILE
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_PC, UC_ARM_REG_LR, UC_ARM_REG_CPSR, UC_ARM_REG_SP

sys.path.insert(0, str(ROOT / 'scripts/build'))
from gen_overlay_imports import symbols

SERVICE, ECO, BLOB, MON, SETUP, PARTY = 0x023C0400, 0x03040000, 0x03050000, 0x030A0000, 0x030C0000, 0x030D0000


def mon_fields():
    text = (ROOT / 'include/pokemon.h').read_text()
    text = text[text.index('MON_DATA_PERSONALITY = 0'):]
    result, value = {}, 0
    for name, number in re.findall(r'^\s*(MON_DATA_\w+)(?:\s*=\s*(\d+))?,',text,re.M):
        if number:
            value = int(number)
        result[name] = value
        value += 1
    return result


F = mon_fields()


class EncounterMachine(Machine):
    def __init__(self, rom):
        super().__init__()
        self.rom, self.loaded, self.fail_load = rom, False, False
        self.events, self.mons, self.added, self.random = [], {}, [], 12345
        self.fail_mon = False
        self.checked = set()
        self.repel_checks, self.iv_args, self.species_writes = [], [], []
        self.favored_species = self.favored_type = 0
        self.forced_random = []
        self.hint_choice = None
        self.bank = 23  # National Park, shared normal/contest roster.
        self.map_id = 66
        self.uc.mem_write(rom.arm9RamAddress, bytes(rom.arm9))
        for ident in (129,131):
            entry = struct.unpack_from('<8I',rom.arm9OverlayTable,ident*32)
            self.uc.mem_write(entry[1], bytes(rom.files[entry[6]]))
        field = rom.loadArm9Overlays({2})[2]
        helper = self.symbols['BugContest_DoesRepelSuppress'] & ~1
        offset = helper - field.ramAddress
        self.uc.mem_write(helper, bytes(field.data[offset:offset+0x14]))
        self.entry = struct.unpack_from('<8I',rom.arm9OverlayTable,152*32)
        self.payload = bytes(rom.files[self.entry[6]])
        self.worker = symbols(ROOT / 'build/encounter_linked.o')
        self.native = {name: value & ~1 for name,value in self.symbols.items()}
        blob = bytes(ndspy.narc.NARC(rom.getFileByName('a/0/2/8')).files[19])
        off_family, off_groups, off_banks = struct.unpack_from('<3I',blob,20)
        off_slots = struct.unpack_from('<I',blob,52)[0]
        groups = struct.unpack_from('<H',blob,10)[0]
        self.banks = []
        for method in range(7):
            group = next(g for g in range(groups) if blob[off_slots+g*7+method])
            bank_offset = struct.unpack_from('<H',blob,off_groups+group*6)[0]
            self.banks.append(blob[off_banks+bank_offset])
        self.base_species = struct.unpack_from('<H',blob,off_family)[0]
        self.second_species = struct.unpack_from('<H',blob,off_family+8)[0]
        group = next(g for g in range(groups) if blob[off_slots+g*7] >= 2)
        bank_offset = struct.unpack_from('<H',blob,off_groups+group*6)[0]
        self.type_test_bank = blob[off_banks+bank_offset]
        self.type_test_slot = sum(blob[off_slots:off_slots+group*7]) + 1
        group = next(g for g in range(groups) if blob[off_slots+g*7+2:off_slots+g*7+5] == bytes([2,1,1]))
        self.rod_bank = blob[off_banks+struct.unpack_from('<H',blob,off_groups+group*6)[0]]
        self.rod_slot = sum(blob[off_slots:off_slots+group*7+2])
        self.rod_species = [struct.unpack_from('<H',blob,off_family+8*i)[0] for i in range(4)]
        self.uc.mem_write(BLOB,blob)
        assert self.call('EcologyCompatBindBlob',BLOB) == 1
        compat_header = (ROOT/'include/constants/generated/ecology_compat.h').read_text()
        slots = int(re.search(r'#define ECOLOGY_GEN_TOTAL_SLOTS (\d+)', compat_header).group(1))
        version = int(re.search(r'#define ECOLOGY_COMPAT_VERSION (0x[0-9A-Fa-f]+)', compat_header).group(1), 16)
        self.uc.mem_write(ECO, struct.pack('<IIIHH',0x314F4345,version,99,slots,0)+bytes(slots+196))
        self.w32(PROFILE+16,0x12345678)
        self.w32(SETUP+4+3*4,PARTY)  # BATTLE_PARAM.poke_party[3].

    def load(self):
        self.uc.mem_write(SERVICE,self.payload)
        self.loaded = True

    def hook(self, uc, addr, size, unused):
        args = [uc.reg_read(r) for r in REGS]
        r0,r1,r2,r3 = args
        name = next((n for n in ('GetMonData','SetMonData','__aeabi_uidiv','__aeabi_uidivmod',
                    'EcologyGenBuildSlotLayout','EcologySaveIsValid','UpdatePassiveForms')
                     if addr == self.native.get(n)),None) if hasattr(self,'native') else None
        if name:
            assert uc.reg_read(UC_ARM_REG_CPSR)&32, f'{name} entered in ARM state'
            self.checked.add(name)
        if not hasattr(self,'native'):
            return super().hook(uc,addr,size,unused)
        def at(name):
            return addr == self.native.get(name)
        result = 0
        if at('IsOverlayLoaded'):
            assert r0 == 152
            result = self.loaded
        elif at('HandleLoadOverlay'):
            assert (r0,r1)==(152,2) and not self.loaded
            if not self.fail_load:
                self.events.append('load'); self.load(); result=1
        elif at('UnloadOverlayByID'):
            assert r0==152 and self.loaded
            self.events.append('unload');self.loaded=False
            uc.mem_write(SERVICE,bytes([0xDE])*len(self.payload))
        elif self.hint_choice is not None and at('VarGet'):
            assert (r0, r1) == (FS, 0x8004)
            result = self.hint_choice
        elif self.hint_choice is not None and at('EcologyRefreshForEncounter'):
            assert self.loaded
            self.events.append('refresh')
        elif self.hint_choice is not None and addr == (self.worker['EcologyFindHint'][0] & ~1):
            assert self.loaded and r0 == 25  # Pikachu in Surge's list.
            uc.mem_write(r1, struct.pack('<HBB', 66, 2, 8))
            result = 1
        elif self.hint_choice is not None and at('GetLevelCap'):
            result = 10
        elif at('gf_rand'):
            self.random = (self.random*1103515245+12345)&0xFFFFFFFF
            result = self.forced_random.pop(0) if self.forced_random else self.random >> 16
        elif at('SaveBlock2_get'):
            result = 0x03030000
        elif at('EcologySaveGetMutable'):
            result = ECO
        elif at('EcologyCompatSessionEnsure'):
            result = 1
        elif at('EncounterResolveMapId'):
            uc.mem_write(r0,struct.pack('<H',self.map_id));result=1
        elif at('MapHeader_GetWildEncounterBank'):
            result = self.bank
        elif at('GetScriptVar'):
            assert r0==0x4031;result=0
        elif at('GF_RTC_GetTimeOfDayWildParam'):
            result = 1
        elif at('SaveData_GetPlayerPartyPtr'):
            result = 0  # No Compound Eyes lead in these fixtures.
        elif at('Sav2_PlayerData_GetProfileAddr'):
            result = PROFILE
        elif at('AllocMonZeroed'):
            if not self.fail_mon:
                result=MON;self.mons[MON]={};uc.mem_write(MON,bytes(1024))
        elif at('PokeParaSet'):
            self.iv_args.append(r3)
            personality = self.r32(uc.reg_read(UC_ARM_REG_SP) + 4)
            self.mons[r0]={F['MON_DATA_SPECIES']:r1,F['MON_DATA_LEVEL']:r2,
                           F['MON_DATA_FORM']:0,F['MON_DATA_PERSONALITY']:personality,F['MON_DATA_STATUS']:0}
        elif at('GetMonData'):
            result=self.mons.setdefault(r0,{}).get(r1,0)
        elif at('SetMonData'):
            widths={F['MON_DATA_SPECIES']:2,F['MON_DATA_HELD_ITEM']:2,F['MON_DATA_FORM']:1,
                    F['MON_DATA_LEVEL']:1,F['MON_DATA_GENDER']:1}
            value=int.from_bytes(bytes(uc.mem_read(r2,widths.get(r1,4))),'little') if r2 else 0
            self.mons.setdefault(r0,{})[r1]=value
            if r1 == F['MON_DATA_SPECIES']:
                self.species_writes.append(value)
        elif at('GrabSexFromSpeciesAndForm'):
            result=0
        elif at('PokeLevelExpGet'):
            result=r1**3
        elif at('RecalcPartyPokemonStats') or at('ResetPartyPokemonAbility'):
            pass
        elif at('InitBoxMonMoveset'):
            self.events.append('moves')
        elif at('BugContest_DoesRepelSuppress'):
            self.repel_checks.append((r0, r1))
            return  # Execute the packed overlay 2 helper.
        elif at('GetMonNature'):
            result = 7
        elif at('GetNatureFromPersonality'):
            result = r0 % 25
        elif at('PokePersonalParaGet'):
            result = 127 if self.favored_type == 0 else (
                self.favored_type if r0 == self.favored_species else 0)
        elif at('PokeSexGetMonsNo'):
            result = int((r1 & 255) < 127)
        elif at('PokeParty_Add'):
            self.added.append((r0,r1));result=1
        elif at('sys_FreeMemoryEz') and r0==MON:
            self.events.append('free mon')
        else:
            return super().hook(uc,addr,size,unused)
        uc.reg_write(UC_ARM_REG_R0,result)
        uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))


def verify_gym_hints(m):
    script = CTX + 0x100

    def request(command, choice):
        m.variables.clear()
        m.events.clear()
        m.hint_choice = choice
        m.w32(CTX + 8, script)
        m.uc.mem_write(script, struct.pack('<BH', command, 0x8004))
        assert m.call('Script_RunNewCmd', CTX) == 0
        assert m.r32(CTX + 8) == script + 3
        return m.variables

    assert request(11, 0) == {0x8000: 66, 0x8001: 0, 0x8005: 25, 0x800C: 3}
    assert m.events == ['load', 'refresh', 'unload'] and not m.loaded
    assert request(13, 6) == {0x8000: 101, 0x8005: 138, 0x800C: 9}  # Omanyte
    assert request(16, 13) == {0x8005: 235, 0x800C: 10}  # Smeargle
    assert request(20, 3) == {0x8005: 236, 0x800C: 10}  # Tyrogue
    assert request(24, 16) == {0x8000: 8, 0x8005: 360, 0x800C: 8}  # Wynaut
    assert request(16, 7) == {0x8005: 137, 0x800C: 11}  # Porygon
    assert request(12, 8) == {0x8000: 8, 0x8005: 131, 0x800C: 8}  # Lapras
    assert m.events == ['load', 'unload']
    assert request(25, 0xFFFF) == {0x800C: 0}
    m.load()
    assert request(13, 6)[0x800C] == 9
    assert m.loaded and not m.events
    m.loaded = False
    m.fail_load = True
    assert request(11, 0) == {0x800C: 0}
    assert not m.loaded and not m.events
    m.fail_load = False
    m.hint_choice = None


def main():
    rom=ndspy.rom.NintendoDSRom.fromFile(str(ROOT/'test.nds'))
    m=EncounterMachine(rom)
    # Exercise the encounter worker with actual field instructions in the
    # former scratch range. Cap caching used to overwrite this code.
    field = rom.loadArm9Overlays([1])[1]
    old = 0x021FF900
    offset = old - field.ramAddress
    instructions = bytes(field.data[offset:offset + 0x50])
    assert len(instructions) == 0x50 and any(instructions)
    m.uc.mem_write(old, instructions)
    assert m.entry[1]==SERVICE and m.entry[2]<=0x3C00
    assert m.payload==(ROOT/'build/output_encounter.bin').read_bytes()
    magic,*pointers=struct.unpack_from('<20I',m.payload)
    assert magic==0x454E4302
    assert all(p&1 and SERVICE<=(p&~1)<SERVICE+len(m.payload) for p in pointers)
    assert pointers[-1] == m.worker['Encounter_RunGymHint'][0]
    verify_gym_hints(m)
    # Imported data must be the exact resident object address, not address|1.
    for name in ('gEcologyCompatView','WildLevelCapsFieldAddr','LevelUpEvoTablesFieldAddr'):
        assert m.worker[name][0]==m.symbols[name]
    for cap in (2,5,9,10,30,70):
        baby=0x030F0000
        level=m.call('RollWildLevel',cap,baby)
        assert 2<=level<=cap and not m.loaded
        assert m.events[-2:]==['load','unload']
    m.load();m.events.clear()
    assert 2<=m.call('RollWildLevel',20,0x030F0000)<=20 and m.loaded
    assert not m.events, 'borrowed service must remain loaded'
    m.loaded=False;m.fail_load=True
    sentinel=bytes([0xA7])*len(m.payload)
    m.uc.mem_write(SERVICE,sentinel)
    assert m.call('CreateEcologyWildMon',0,0,31)==0 and not m.loaded
    assert bytes(m.uc.mem_read(SERVICE,len(sentinel)))==sentinel, 'load failure must not overwrite another overlay'
    m.fail_load=False
    # Route 10's scripted Zapdos must survive a stale land-method byte.
    m.bank = m.banks[0]
    m.mons[MON] = {F['MON_DATA_SPECIES']: 145, F['MON_DATA_LEVEL']: 50}
    m.uc.mem_write(m.symbols['gEcologyActiveMethod'], b'\x01')
    assert m.call('WildEncounterFinalize', MON, 145) == 145
    assert m.mons[MON][F['MON_DATA_SPECIES']] == 145
    assert m.mons[MON][F['MON_DATA_LEVEL']] == 50
    m.uc.mem_write(m.symbols['gEcologyActiveMethod'], b'\x00')
    # Every supported method runs real ecology selection, stage/level, held
    # items and finalization against the packed field tables and compat blob.
    for method,rod in ((0,0),(1,0),(2,0),(2,1),(2,2),(3,0),(4,0)):
        ecology_method = (0,1,2+rod,5,6)[method]
        m.bank=m.banks[ecology_method]
        assert m.call('EcologyRollSpeciesForEncounterBank',m.bank,ecology_method)==m.base_species
        cap=m.call('GetWildLevelCapForEncounterBank',m.bank)
        m.w32(m.symbols['sWildCapCache'],0)
        m.events.clear()
        assert m.call('CreateEcologyWildMon',method,rod,31)==MON
        mon=m.mons[MON]
        wooloo=int(re.search(r'#define SPECIES_WOOLOO\s+(\d+)',(ROOT/'include/constants/species.h').read_text()).group(1))
        assert mon[F['MON_DATA_SPECIES']] != wooloo, 'Wooloo placeholder survived'
        assert 2<=mon[F['MON_DATA_LEVEL']]<=max(2,cap)
        assert mon[F['MON_DATA_OTID']]==0x12345678
        assert m.events[0]=='load' and m.events[-1]=='unload'
        assert m.events.count('load')==m.events.count('unload')==1
        assert 'moves' in m.events and not m.loaded
    # Distinct families reveal missing lower tiers and leakage into later tiers.
    m.uc.mem_write(ECO + 16 + m.rod_slot, bytes(range(4)))
    for method, count in ((2,2),(3,3),(4,4)):
        for roll in range(count + 1):
            m.forced_random = [roll]
            species = m.call('EcologyRollSpeciesForEncounterBank',m.rod_bank,method)
            assert species == m.rod_species[roll % count], (method, roll, species)
    m.uc.mem_write(ECO + 16 + m.rod_slot, bytes(4))
    # Exercise every packed tree map, including those with no wild bank.
    trees = ndspy.narc.NARC(rom.getFileByName('a/2/5/2')).files
    for map_id, tree in enumerate(trees):
        if not any(tree[:4]):
            continue
        m.map_id = map_id
        m.bank = rom.arm9[0x020F6BE0 - rom.arm9RamAddress + 24 * map_id]
        # Living trainers ask first whether the map has any.
        assert m.call('EcologyRollSpeciesForEncounterBank',m.bank,6,map_id)==m.base_species, map_id
        m.species_writes.clear()
        assert m.call('CreateEcologyWildMon',4,0,31)==MON
        assert m.species_writes and m.species_writes[0]==m.base_species, map_id
        assert m.mons[MON][F['MON_DATA_SPECIES']] != wooloo, map_id
    m.map_id = 66
    # Both seven-argument entry points must preserve battler/setup stack args.
    lead=0x030E0000
    enc_state = lead + 256
    m.uc.mem_write(lead,bytes([0xA5])*256)
    for fn in ('SetEncountData_Ecology','BugContest_GenerateEcologyEncounter'):
        m.events.clear();m.added.clear();m.bank=m.banks[0]
        if fn=='SetEncountData_Ecology':
            args=(lead,0,0,0,0,3,SETUP)
        else:
            args=(FS,lead,0,enc_state,0,3,SETUP)
        assert m.call(fn,*args)==1 and m.added==[(PARTY,MON)]
        assert m.events.count('load')==m.events.count('unload')==1 and not m.loaded
        assert bytes(m.uc.mem_read(lead,256))==bytes([0xA5])*256
    args = (lead, 0, enc_state, 0, 0, 3, SETUP)
    m.bank = m.banks[0]
    m.added.clear()
    m.w32(enc_state + 4, 1)
    m.w32(enc_state + 12, 100)
    m.forced_random = [0] * 50
    assert m.call('SetEncountData_Ecology', *args) == 0
    assert m.repel_checks[-1] == (m.mons[MON][F['MON_DATA_LEVEL']], enc_state)
    assert m.iv_args[-1] == 32 and not m.added and not m.loaded
    assert m.events[-2:] == ['free mon', 'unload']

    m.w32(enc_state + 12, m.mons[MON][F['MON_DATA_LEVEL']])
    m.forced_random = [0] * 50
    assert m.call('SetEncountData_Ecology', *args) == 1 and m.added == [(PARTY, MON)]
    m.added.clear()
    m.w32(enc_state + 4, 0)
    m.mons[lead] = {F['MON_DATA_ABILITY']: 22, F['MON_DATA_LEVEL']: 100}  # Intimidate
    m.forced_random = [0] * 50
    assert m.call('SetEncountData_Ecology', *args) == 0 and not m.added
    m.w32(enc_state + 8, 1)  # Sweet Scent skips ability suppression.
    assert m.call('SetEncountData_Ecology', *args) == 1 and m.added == [(PARTY, MON)]
    m.w32(enc_state + 8, 0)

    m.mons[lead][F['MON_DATA_ABILITY']] = 46  # Pressure
    m.forced_random = [0] * 50
    assert m.call('SetEncountData_Ecology', *args) == 1
    level = m.mons[MON][F['MON_DATA_LEVEL']]
    m.mons[lead][F['MON_DATA_ABILITY']] = 0
    m.forced_random = [0] * 50
    assert m.call('SetEncountData_Ecology', *args) == 1
    assert level > m.mons[MON][F['MON_DATA_LEVEL']]
    m.forced_random.clear()

    for ability in (28, 56):  # Synchronize and Cute Charm
        m.mons[lead][F['MON_DATA_ABILITY']] = ability
        for _ in range(30):
            previous = len(m.iv_args)
            assert m.call('SetEncountData_Ecology', *args) == 1
            if len(m.iv_args) == previous + 2:
                personality = m.mons[MON][F['MON_DATA_PERSONALITY']]
                assert (personality % 25 == 7 if ability == 28 else (personality & 255) < 127)
                break
        else:
            raise AssertionError(f'lead personality effect did not trigger for ability {ability}')

    m.bank = m.type_test_bank
    m.uc.mem_write(ECO + 16 + m.type_test_slot, b'\x01')
    m.favored_species = m.second_species
    for ability, favored_type in ((9, 13), (42, 8)):  # Static and Magnet Pull
        m.mons[lead][F['MON_DATA_ABILITY']] = ability
        m.favored_type = favored_type
        m.forced_random = [0] * 50
        m.species_writes.clear()
        assert m.call('SetEncountData_Ecology', *args) == 1
        assert m.species_writes[0] == m.second_species

        m.favored_species = 0
        m.forced_random = [0] * 50
        m.species_writes.clear()
        assert m.call('SetEncountData_Ecology', *args) == 1
        assert m.species_writes[0] == m.base_species
        m.favored_species = m.second_species

    m.w32(enc_state + 4, 1)
    m.w32(enc_state + 12, 100)
    m.added.clear()
    assert m.call('BugContest_GenerateEcologyEncounter',FS,lead,0,enc_state,0,3,SETUP)==0
    assert not m.added and not m.loaded
    m.fail_mon=True
    assert m.call('SetEncountData_Ecology',lead,0,0,0,0,3,SETUP)==0 and not m.loaded
    assert {'GetMonData','SetMonData','EcologyGenBuildSlotLayout','EcologySaveIsValid','UpdatePassiveForms'}<=m.checked
    assert m.uc.mem_read(old, len(instructions)) == instructions, 'encounters overwrote field code'
    print(f'OK: packed overlay 152 ({len(m.payload)} bytes); typed imports; Gym hint routing; real level rolls and finalization for land/surf/three rods/rock smash/headbutt; seven-argument generation ABI, lead preservation, regular and contest Repel, random IV creation, lead suppression, personality effects, level bias and type bias, allocation failure, ownership and unload-before-return')


if __name__=='__main__':
    main()
