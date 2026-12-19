#!/usr/bin/env python3
"""Retarget Game Corner TM and held-item prize menus (Goldenrod + Celadon).

Goldenrod scr_seq member 910 (T25SP0101):
  TMs: TM43, TM64, TM44, TM46, TM90, TM83
  Items: Bright Powder, Quick Claw, Wide Lens, Metronome

Celadon scr_seq member 804 (T07R0501 prize building):
  TMs: TM58, TM41, TM49, TM67, TM82
  Items: Focus Band, Zoom Lens, Scope Lens, Amulet Coin

Each changed prize is patched at fixed offsets from vanilla HeartGold scr_seq extract.
Use the same price for each balance check and its corresponding deduction.

PokÃ©mon prizes (species variable passed to give_mon, all level 10):
  Goldenrod: Rotom, Tyrogue, Smeargle
  Celadon: Porygon, Eevee, Castform

See documentation/HACK-NOTES.md Â§ Game Corner TM prizes.
"""

from __future__ import annotations

import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

TM_COIN_COST = 100
PRIZE_LEVEL = 10

# offset, expected_item_id, new_item_id
ItemPatch = tuple[int, int, int]

# offset, expected_vanilla_cost, new_cost
CostPatch = tuple[int, int, int]

# offset, expected_species_id, new_species_id (species variable assignment/compare)
SpeciesPatch = tuple[int, int, int]


def tm_item(tm: int) -> int:
    return 328 + tm - 1


GOLDENROD_MEMBER = 910
GOLDENROD_PATCHES: list[ItemPatch] = [
    # TMs (two offsets each: purchase + not-enough-coins nav)
    (838, tm_item(90), tm_item(43)),
    (2894, tm_item(90), tm_item(43)),
    (977, tm_item(75), tm_item(64)),
    (2919, tm_item(75), tm_item(64)),
    (1255, tm_item(35), tm_item(46)),
    (2969, tm_item(35), tm_item(46)),
    (1394, tm_item(13), tm_item(90)),
    (2994, tm_item(13), tm_item(90)),
    (1533, tm_item(24), tm_item(83)),
    (3019, tm_item(24), tm_item(83)),
    # Held items (one offset each in vanilla)
    (1672, 251, 213),  # Silk Scarf -> Bright Powder
    (1811, 265, 217),  # Wide Lens -> Quick Claw
    (1950, 276, 265),  # Zoom Lens -> Wide Lens
]

CELADON_MEMBER = 804
CELADON_TM10_MENU_OFFSET = 408
CELADON_TM10_MENU_ENTRY = struct.pack("<4H", 751, 25, 255, 2)
# Jump over the eight-byte menu_item_add, preserving the other prize IDs and branch offsets.
CELADON_TM10_MENU_SKIP = struct.pack("<HiH", 22, 2, 0)

CELADON_PATCHES: list[ItemPatch] = [
    (797, tm_item(32), tm_item(41)),
    (2482, tm_item(32), tm_item(41)),
    (1075, tm_item(29), tm_item(49)),
    (2532, tm_item(29), tm_item(49)),
    (1214, tm_item(74), tm_item(67)),
    (2557, tm_item(74), tm_item(67)),
    (1353, tm_item(68), tm_item(82)),
    (2582, tm_item(68), tm_item(82)),
    (1492, 251, 230),  # Silk Scarf -> Focus Band
    (1631, 265, 276),  # Wide Lens -> Zoom Lens
    (1770, 276, 232),  # Zoom Lens -> Scope Lens
    (1909, 277, 223),  # Metronome -> Amulet Coin
]

# Compare VAR_SPECIAL_x8006 + TakeCoins pairs per prize block (vanilla costs).
GOLDENROD_COST_PATCHES: list[CostPatch] = [
    (915, 2000, TM_COIN_COST),
    (933, 2000, TM_COIN_COST),
    (1054, 4000, TM_COIN_COST),
    (1072, 4000, TM_COIN_COST),
    (1193, 6000, TM_COIN_COST),
    (1211, 6000, TM_COIN_COST),
    (1332, 10000, TM_COIN_COST),
    (1350, 10000, TM_COIN_COST),
    (1471, 10000, TM_COIN_COST),
    (1489, 10000, TM_COIN_COST),
    (1610, 10000, TM_COIN_COST),
    (1628, 10000, TM_COIN_COST),
    (1749, 1000, 750),
    (1767, 1000, 750),
    (1888, 1000, 300),
    (1906, 1000, 300),
    (2027, 1000, 500),
    (2045, 1000, 500),
    (2166, 1000, 400),
    (2184, 1000, 400),
    (2633, 200, 750),
    (2787, 200, 750),
    (2669, 700, 250),
    (2705, 700, 250),
    (2810, 700, 250),
    (2833, 700, 250),
    (2728, 2100, 500),
    (2843, 2100, 500),
]

# Prize PokÃ©mon â€” fixed offsets in vanilla 2_910 / 2_804 (HeartGold extract).
GOLDENROD_SPECIES_PATCHES: list[SpeciesPatch] = [
    # Both version-exclusive slots map to Tyrogue so Smeargle reaches the Dratini price branch.
    # Abra / Ekans / Dratini / Sandshrew â†’ Rotom / Tyrogue / Smeargle (purchase + nav copies)
    (2473, 63, 479),
    (2485, 23, 236),
    (2497, 147, 235),
    (2509, 27, 236),
    (2616, 63, 479),
    (2652, 23, 236),
    (2688, 27, 236),
    (2776, 63, 479),
    (2799, 23, 236),
    (2822, 27, 236),
]

CELADON_SPECIES_PATCHES: list[SpeciesPatch] = [
    # Mr. Mime / Eevee / Porygon â†’ Porygon / Eevee / Castform (Eevee offsets unchanged)
    (2165, 122, 137),
    (2189, 137, 351),
    (2267, 122, 137),
    (2391, 122, 137),
]

CELADON_COST_PATCHES: list[CostPatch] = [
    (735, 2000, TM_COIN_COST),
    (753, 2000, TM_COIN_COST),
    (874, 4000, TM_COIN_COST),
    (892, 4000, TM_COIN_COST),
    (1013, 6000, TM_COIN_COST),
    (1031, 6000, TM_COIN_COST),
    (1152, 10000, TM_COIN_COST),
    (1170, 10000, TM_COIN_COST),
    (1291, 10000, TM_COIN_COST),
    (1309, 10000, TM_COIN_COST),
    (1430, 15000, TM_COIN_COST),
    (1448, 15000, TM_COIN_COST),
    (1569, 1000, 300),
    (1587, 1000, 300),
    (1708, 1000, 400),
    (1726, 1000, 400),
    (1847, 1000, 500),
    (1865, 1000, 500),
    (1986, 1000, 750),
    (2004, 1000, 750),
    (2284, 3333, 750),
    (2402, 3333, 750),
    (2320, 6666, 500),
    (2425, 6666, 500),
    (2343, 9999, 250),
    (2435, 9999, 250),
]

MEMBERS: dict[int, list[ItemPatch]] = {
    GOLDENROD_MEMBER: GOLDENROD_PATCHES,
    CELADON_MEMBER: CELADON_PATCHES,
}

COST_MEMBERS: dict[int, list[CostPatch]] = {
    GOLDENROD_MEMBER: GOLDENROD_COST_PATCHES,
    CELADON_MEMBER: CELADON_COST_PATCHES,
}

SPECIES_MEMBERS: dict[int, list[SpeciesPatch]] = {
    GOLDENROD_MEMBER: GOLDENROD_SPECIES_PATCHES,
    CELADON_MEMBER: CELADON_SPECIES_PATCHES,
}

# Shared GiveMon command for each clerk. Species comes from VAR 0x4002.
GIVE_MON_OFFSETS = {GOLDENROD_MEMBER: 2744, CELADON_MEMBER: 2359}
PARTY_CHECK_OFFSETS = {GOLDENROD_MEMBER: 2517, CELADON_MEMBER: 2197}


# Move complete menu entries, including their original return values. Equal
# price TMs are ordered by TM number. Leave the hidden TM10 slot untouched.
# Each row is (first command, first label, display order).
MENUS = {
    GOLDENROD_MEMBER: [
        (572, 14, (0, 2, 3, 1, 5, 4)),
        (728, 20, (1, 3, 2, 0)),
        (2291, 24, (1, 2, 0)),
        (2384, 24, (1, 2, 0)),
    ],
    CELADON_MEMBER: [
        (392, 23, (1, 3, None, 0, 4, 5)),
        (548, 29, (0, 1, 2, 3)),
        (2076, 33, (2, 1, 0)),
    ],
}


def prize_menus(member, sorted_rows):
    for start, label, order in MENUS[member]:
        for i, slot in enumerate(order):
            if slot is None:
                continue
            if not sorted_rows:
                slot = i
            # The alternate game-version menu originally used Sandshrew.
            msg = 27 if not sorted_rows and start == 2384 and slot == 1 else label + slot
            yield start + 8 * i, struct.pack("<4H", 751, msg, 255, slot)


def jump(src, dest):
    return struct.pack("<Hi", 22, dest - src - 6)


def delivery_script(member, start):
    # Reuse the original failure exit, success text and deduction branches.
    give = GIVE_MON_OFFSETS[member]
    gate = PARTY_CHECK_OFFSETS[member]
    boxed = 61 if member == GOLDENROD_MEMBER else 36
    script = bytearray(struct.pack("<HBH", 208, 42, PRIZE_LEVEL))  # RunNewCommand

    def if_result(value, dest):
        script.extend(struct.pack("<4HBi", 17, 0x800C, value, 28, 1, dest - (start + len(script) + 13)))

    if_result(0, gate + 17)  # no room, no charge
    if_result(1, give + 14)  # normal receipt
    script.extend(struct.pack("<HBHB", 190, 0, 45, boxed))  # boxed receipt
    script.extend(jump(start + len(script), give + 28))  # charge the confirmed species
    return script


def patch_delivery(data, member):
    gate = PARTY_CHECK_OFFSETS[member]
    give = GIVE_MON_OFFSETS[member]
    expected = struct.pack("<HHHHHHBi", 332, 0x8005, 17, 0x8005, 6, 28, 5, 13)
    if not data.startswith(expected, gate) or not data.startswith(struct.pack("<7H", 137, 0x4002, 15, 0, 0, 0, 0x800C), give):
        raise ValueError(f"2_{member}: unexpected vanilla prize script")
    data[gate:gate + 6] = jump(gate, gate + 30)  # allow confirmation even with six party members
    data[give:give + 14] = jump(give, len(data)) + bytes(8)
    data.extend(delivery_script(member, len(data)))


def validate_pokemon_flow(data: bytes, member: int) -> None:
    gate = PARTY_CHECK_OFFSETS[member]
    give = GIVE_MON_OFFSETS[member]
    start = len(data) - len(delivery_script(member, 0))
    if not data.startswith(jump(gate, gate + 30), gate) or not data.startswith(jump(give, start), give):
        raise ValueError(f"2_{member}: bad storage delivery branch")
    if data[start:] != delivery_script(member, start):
        raise ValueError(f"2_{member}: invalid storage delivery")
    for pos, entry in prize_menus(member, True):
        if not data.startswith(entry, pos):
            raise ValueError(f"2_{member}: bad menu at {pos}")
    if member == GOLDENROD_MEMBER:
        for offset, expected_jump in ((2621, 23), (2657, 23), (2693, 23), (2814, 27)):
            if struct.unpack_from("<i", data, offset)[0] != expected_jump:
                raise ValueError(f"2_{member}: modified prize branch at {offset}")


def validate_tm_menu(data: bytes, member: int) -> None:
    if member == CELADON_MEMBER:
        offset = CELADON_TM10_MENU_OFFSET
        if not data.startswith(CELADON_TM10_MENU_SKIP, offset):
            raise ValueError(f"2_{member}: TM10 menu entry was not skipped")


def read_u16(data: bytes, offset: int) -> int:
    return struct.unpack_from("<H", data, offset)[0]


def write_u16(data: bytearray, offset: int, value: int) -> None:
    struct.pack_into("<H", data, offset, value)


def apply_patches(data: bytearray, patches: list[ItemPatch]) -> None:
    for offset, expected, new in patches:
        actual = read_u16(data, offset)
        if actual != expected:
            raise ValueError(
                f"offset {offset}: expected item {expected}, got {actual} "
                "(wrong ROM or scr_seq revision?)"
            )
        write_u16(data, offset, new)


def apply_cost_patches(data: bytearray, patches: list[CostPatch]) -> None:
    for offset, expected, new in patches:
        actual = read_u16(data, offset)
        if actual != expected:
            raise ValueError(
                f"offset {offset}: expected cost {expected}, got {actual} "
                "(wrong ROM or scr_seq revision?)"
            )
        write_u16(data, offset, new)


def validate_patches(data: bytes, patches: list[ItemPatch], label: str) -> None:
    for offset, _expected, new in patches:
        actual = read_u16(data, offset)
        if actual != new:
            raise ValueError(
                f"{label}: offset {offset} expected item {new}, got {actual}"
            )


def apply_species_patches(data: bytearray, patches: list[SpeciesPatch]) -> None:
    for offset, expected, new in patches:
        actual = read_u16(data, offset)
        if actual != expected:
            raise ValueError(
                f"offset {offset}: expected species {expected}, got {actual} "
                "(wrong ROM or scr_seq revision?)"
            )
        write_u16(data, offset, new)


def validate_species_patches(data: bytes, patches: list[SpeciesPatch], label: str) -> None:
    for offset, _expected, new in patches:
        actual = read_u16(data, offset)
        if actual != new:
            raise ValueError(
                f"{label}: offset {offset} expected species {new}, got {actual}"
            )


def validate_cost_patches(data: bytes, patches: list[CostPatch], label: str) -> None:
    for offset, _expected, new in patches:
        actual = read_u16(data, offset)
        if actual != new:
            raise ValueError(
                f"{label}: offset {offset} expected cost {new}, got {actual}"
            )


def patch_file(path: Path, member: int) -> None:
    if not path.is_file():
        raise FileNotFoundError(path)

    patches = MEMBERS[member]
    cost_patches = COST_MEMBERS[member]
    species_patches = SPECIES_MEMBERS[member]
    vanilla_size = path.stat().st_size
    data = bytearray(path.read_bytes())

    apply_patches(data, patches)
    apply_cost_patches(data, cost_patches)
    apply_species_patches(data, species_patches)
    if member == CELADON_MEMBER:
        offset = CELADON_TM10_MENU_OFFSET
        if not data.startswith(CELADON_TM10_MENU_ENTRY, offset):
            raise ValueError(f"2_{member}: expected vanilla TM10 menu entry")
        data[offset:offset + len(CELADON_TM10_MENU_ENTRY)] = CELADON_TM10_MENU_SKIP
    for pos, entry in prize_menus(member, False):
        if not data.startswith(entry, pos):
            raise ValueError(f"2_{member}: unexpected menu at {pos}")
    for pos, entry in prize_menus(member, True):
        data[pos:pos + len(entry)] = entry
    patch_delivery(data, member)
    validate_patches(bytes(data), patches, f"2_{member}")
    validate_cost_patches(bytes(data), cost_patches, f"2_{member}")
    validate_species_patches(bytes(data), species_patches, f"2_{member}")
    validate_pokemon_flow(bytes(data), member)
    validate_tm_menu(data, member)

    if len(data) != vanilla_size + len(delivery_script(member, vanilla_size)):
        raise ValueError(f"2_{member} size changed {vanilla_size} -> {len(data)}")

    path.write_bytes(data)
    writes = len(patches) + len(cost_patches) + len(species_patches) + 1 + (member == CELADON_MEMBER)
    print(
        f"patched Game Corner prizes in {path} ({len(data)} bytes, "
        f"{writes} offset writes)"
    )


def main(argv: list[str]) -> int:
    if len(argv) < 2:
        print(f"usage: {argv[0]} <build/a012/2_910> [<build/a012/2_804> ...]", file=sys.stderr)
        return 1

    for arg in argv[1:]:
        path = Path(arg)
        try:
            member = int(path.name.split("_", 1)[1])
        except (IndexError, ValueError) as exc:
            raise ValueError(f"unexpected scr_seq path {path}") from exc
        if member not in MEMBERS:
            raise ValueError(f"unsupported scr_seq member {member} in {path}")
        patch_file(path, member)

    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
