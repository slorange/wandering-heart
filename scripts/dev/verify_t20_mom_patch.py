#!/usr/bin/env python3
"""Verify Mom openworld patches in scr_seq init header 618 and member 845."""
from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))

from patch_scr_seq_t20_mom import extract_scripts, config_flag  # noqa: E402

GIVE_ITEM = bytes.fromhex("f107")
EARLY_SETVAR = bytes.fromhex("290006410100")
COMPARE_SCENE = bytes.fromhex("110006410000")
VANILLA_ONFRAME_LOOP = bytes.fromhex("064100000100")
UPGRADE_POKEGEAR = bytes.fromhex("910001")  # UpgradePokegear 1
TOWN_MAP_SCREEN = bytes.fromhex("9d00")  # WorldMapScreen — must NOT appear in script 0
REGISTER_GEAR_MOM = bytes.fromhex("920000")
REGISTER_GEAR_ELM = bytes.fromhex("920001")
REGISTER_GEAR_OAK = bytes.fromhex("920002")
HM_ITEM_IDS = tuple((420 + i).to_bytes(2, "little") for i in range(8))  # ITEM_HM01..08
GIVEITEM_CMD = bytes.fromhex("7d00")  # scrcmd giveitem (silent)
GIVE_MON = bytes.fromhex("8900")  # give_mon (cmd 137)
SETFLAG_HIDE_R36_SUDOWOODO = bytes.fromhex("1e00c201")  # setflag 450
CITY_COMPARE = bytes.fromhex("110031400100")
STARTER_DECODE = bytes.fromhex("110030401000")
CITY_MENU = bytes.fromhex("46000300fe000000")
SET_DYNAMIC_WARP = bytes.fromhex("f000")
MIN_GIVE_MON = 12


def has_town_map_call(body: bytes) -> bool:
    """Detect WorldMapScreen (cmd 157 / 0x009d), not the same bytes in goto offsets."""
    i = 0
    while True:
        i = body.find(TOWN_MAP_SCREEN, i)
        if i < 0:
            return False
        # goto_if_eq embeds a 32-bit offset after 0x001c 0x0001
        if i >= 3 and body[i - 3 : i] == b"\x1c\x00\x01":
            i += 2
            continue
        return True


def main() -> None:
    vanilla_hdr_path = ROOT / "build/a012_vanilla/2_618"
    hdr_path = ROOT / "build/a012/2_618"
    if not vanilla_hdr_path.is_file():
        raise SystemExit("missing build/a012_vanilla/2_618; run extract_scr_seq_vanilla first")

    vanilla_hdr = vanilla_hdr_path.read_bytes()
    hdr = hdr_path.read_bytes()
    if hdr != vanilla_hdr:
        raise SystemExit(f"init header 618 changed ({hdr.hex()}); keep vanilla OnFrame layout")
    if VANILLA_ONFRAME_LOOP not in hdr:
        raise SystemExit("init header 618 missing expected OnFrame var==0 row")

    body = extract_scripts((ROOT / "build/a012/2_845").read_bytes())[0]

    if not body.startswith(bytes.fromhex("61026000")):
        raise SystemExit("script 0 missing scrcmd_609 + lockall")
    if COMPARE_SCENE not in body[:20]:
        raise SystemExit("script 0 missing early scene compare")
    if EARLY_SETVAR not in body[:32]:
        raise SystemExit("script 0 missing early setvar (OnFrame loop guard)")
    min_give_items = 4 if config_flag("OPENWORLD_TESTING_GRANTS") else 3
    if body.count(GIVE_ITEM) < min_give_items:
        raise SystemExit(
            f"script 0 missing giveitem_no_check grants (expect at least {min_give_items})"
        )
    if UPGRADE_POKEGEAR not in body:
        raise SystemExit("script 0 missing UpgradePokegear(1)")
    if has_town_map_call(body):
        raise SystemExit("script 0 must not call town_map/WorldMapScreen (cutscene softlock)")
    if REGISTER_GEAR_MOM not in body:
        raise SystemExit("script 0 missing register_gear_number Mom")
    if REGISTER_GEAR_ELM not in body:
        raise SystemExit("script 0 missing register_gear_number Elm")
    if REGISTER_GEAR_OAK not in body:
        raise SystemExit("script 0 missing register_gear_number Oak")
    if body.count(GIVE_MON) < MIN_GIVE_MON:
        raise SystemExit(
            f"script 0 missing give_mon (open-world starter pick; expect {MIN_GIVE_MON})"
        )
    if CITY_COMPARE not in body or SET_DYNAMIC_WARP not in body:
        raise SystemExit("script 0 missing Oak hometown routing")
    if STARTER_DECODE not in body or CITY_MENU in body:
        raise SystemExit("Mom must use Oak's choices without asking again")
    if SETFLAG_HIDE_R36_SUDOWOODO not in body:
        raise SystemExit("script 0 missing setflag FLAG_HIDE_ROUTE_36_SUDOWOODO (450)")
    if config_flag("OPENWORLD_TESTING_GRANTS"):
        for i, hm_id in enumerate(HM_ITEM_IDS, start=1):
            if hm_id not in body:
                raise SystemExit(
                    f"script 0 missing ITEM_HM0{i} ({419 + i}) silent grant (OPENWORLD_TESTING_GRANTS)"
                )
        if body.count(GIVEITEM_CMD) < 8:
            raise SystemExit("script 0 missing silent giveitem HM grants (OPENWORLD_TESTING_GRANTS)")
    elif any(hm_id in body for hm_id in HM_ITEM_IDS):
        raise SystemExit("script 0 must not grant HMs when OPENWORLD_TESTING_GRANTS is off")

    print("ok: vanilla init header + script 0 open-world grants (pokegear, phones, key items)")


if __name__ == "__main__":
    main()
