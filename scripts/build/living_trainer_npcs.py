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
}

# Tiles of NPCs that other event patches add. The generator reads the original events, so it needs
# these to keep clear of them. The build stops if one is missing here.
ADDED_NPCS = {
    # Route 31: the guide to Route 45 and Quagsire (tools/patch_zone_event_r31_ferry.py).
    35: {(566, 270), (567, 270)},
}
