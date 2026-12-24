"""NPCs on maps with living trainers, by map header.

VANILLA_NPCS are the original ones that the living trainers replace. Each is an object ID with its expected sprite. Anyone who gives something, sells something or is part
of a quest stays, and so do items and trees.
"""

VANILLA_NPCS = {
    # Route 29. Lyra or Ethan (6) and Marill (7) only appear in the catching tutorial.
    33: {0: 317, 1: 332, 2: 322, 3: 326, 6: 102, 7: 1032, 10: 326},
    # Route 30: people with advice (0, 1, 14), Bug Catcher Don (3), Youngsters Joey (4) and Mikey (5), and
    # Joey's battle (6-8), which only happens on the way back from the skipped errand.
    34: {0: 322, 1: 320, 3: 318, 4: 317, 5: 317, 6: 996, 7: 995, 8: 317, 14: 318},
    # Route 31: people who talk about Dark Cave (0, 4) and Bug Catcher Wade (5). The sleeping man (2),
    # who wants the Mail, and the Dark Cave guide stay.
    35: {0: 322, 4: 146, 5: 318},
    # Route 32: its eight trainers. The man who gives the Miracle Seed (0), the SlowpokeTail
    # seller (14) and the fishing guru stay.
    36: {3: 317, 4: 346, 5: 347, 6: 347, 7: 347, 8: 345, 9: 317, 11: 323},
    # Route 33: Hiker Anthony and someone who talks about Union Cave.
    37: {0: 333, 3: 319},
    # Route 46: its three trainers and someone who talks about the ledges (6).
    48: {0: 333, 1: 345, 2: 346, 6: 322},
}

# Original NPCs who never appear, because the intro sets the flag that hides them. They stay in the
# event list, but do not count as in the way.
HIDDEN_NPCS = {
    # Azalea Town: the Rocket in front of the Gym (flag 425).
    74: {1},
}

# Tiles of NPCs that other event patches add. The generator reads the original events, so it needs
# these to keep clear of them. The build stops if one is missing here.
ADDED_NPCS = {
    # Route 31: the guide to Route 45 and Quagsire (tools/patch_zone_event_r31_ferry.py).
    35: {(566, 270), (567, 270)},
    # Route 32: the fishing guru (scripts/build/patch_r32_outdoor_rod_guru.py).
    36: {(466, 419)},
    # Route 46: the guide to Route 45 and Machoke (tools/patch_zone_event_r46_ferry.py).
    48: {(627, 366), (626, 366)},
}
