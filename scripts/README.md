# Scripts

Python helpers for hg-engine. See `.cursor/rules/agents.mdc` § **Scripts layout** for the rules agents should follow.

| Folder | Purpose |
|--------|---------|
| `build/` | Build pipeline — referenced from `Makefile`, `narcs.mk`, `overlays.mk`, or `data/codetables.mk` |
| `dev/` | Reusable inspect/verify tools for map scripts, zone events, trainers, etc. |
| `local/` | One-off recon and session experiments — **gitignored** (except this README chain) |
| `fixed/` | monData numbering metadata — unrelated to the layout above |

## `build/` inventory

| Script | Wired from |
|--------|------------|
| `make.py` | `Makefile` — overlay injection |
| `generate_ld.py` | `Makefile`, `overlays.mk` — linker scripts |
| `msg_cat.py` | `narcs.mk` — rawtext generation |
| `patch_field_hm_badges.py` | `narcs.mk` — shared A-button HM script badge bypass; `--verify` checks generated member 146 |
| `gen_level_up_evo_tables.py` | `narcs.mk` → `src/field/level_up_evo_tables.c` |
| `rebuild_json.py` | `narcs.mk` — zone_event JSON rebuild |
| `build_learnsets.py` | `data/codetables.mk` |
| `build_tests.py` | `data/codetables.mk` |
| `update_machine_moves.py` | `Makefile` |
| `check_rod_guru_text.py` | `narcs.mk` |
| `verify_rod_guru_layouts.py` | `narcs.mk` checks all ten Fishing Guru maps after story patches |
| `patch_power_plant.py` | `narcs.mk` installs Route 10 and Power Plant scripts, keeps Surge in his Gym and places the Stone Plate in Rock Tunnel |
| `patch_lavender.py` | `narcs.mk` installs Mr. Fuji’s gift and the free EXPN Card and keeps one Radio Director |
| `patch_underground_path.py` | `narcs.mk` removes the Route 5 and Route 6 entrance blockers |
| `patch_saffron.py` | `narcs.mk` installs Copycat’s Mind Plate quest, the Route 7 and Silph hints and Sabrina’s permanent Gym presence |
| `verify_r44_rod_guru_patch.py` | `narcs.mk` |
| `rod_guru_patch_checks.py` | imported by rod guru patcher + verify script |
| `gen_wild_level_caps.py` | `narcs.mk` → `src/field/wild_level_caps_data.c` |
| `gen_ecology_compatibility.py` | `data/codetables.mk` → `build/ecology/ecology_compat.bin` (NARC **9_19**) + host tables under `tools/source/ecologygen/` |
| `gen_living_trainer_spots.py` | `narcs.mk`, only when an input changes → `build/living_trainer_places.bin` (NARC **9_20**); `patch_living_trainer_events.py` checks it against the final events |
| `gen_wild_species_held_items.py` | `narcs.mk` → `src/field/wild_species_held_items.c` |
| `patch_level_up_evo_addrs.py` | `Makefile`, `make.py` — patch field **data** pointers into overlay 129 `build/output.bin` (evo tables, wild caps, wild held-item tables) |
| `gen_synthetic_evo_edges.py` | `narcs.mk` → `src/field/synthetic_evo_edges_data.c` |

## `dev/` highlights

Common entry points (run from repo root after a build):

```bash
python3 scripts/dev/inspect_zone_event.py build/a032/2_<NNN>
python3 scripts/dev/inspect_scr_seq.py build/a012/2_<NNN>
python3 scripts/dev/dump_scr_seq_slots.py build/a012/2_<NNN>
python3 scripts/dev/verify_scr_seq_patch.py build/a012_vanilla/2_<NNN> build/a012/2_<NNN>
```

Feature-specific verify scripts: `verify_*_patch.py`, `verify_r44_zone_event.py`, `verify_olivine_rod_guru_zone_event.py`, etc.

Placement / text recon: `find_zone_event_member.py`, `find_msg_text.py` (see HACK-NOTES § World placement).

**Route Levels** (`dev/Route Levels/`): world graph + distance matrix for [Wilds-1](../documentation/DESIGN-WILDS.md#wilds-1-starting-city-distance-based-wild-level-caps). Run `calculate_location_distances.py` after editing `connections.txt`; `gen_wild_level_caps.py` (build/) consumes the outputs at make time.

**Synthetic evolution stages:** `data/synthetic_evolution_thresholds.tsv` → `scripts/build/gen_synthetic_evo_edges.py` → `src/field/synthetic_evo_edges_data.c` (see `narcs.mk`). Sanity check: `python3 scripts/dev/verify_encounter_stage.py`.

**Ecology compatibility (Wilds-6):** Edit `data/ecology/ecology_families.tsv` / `ecology_locations.tsv`, then **`make ecology-compat`** or a full **`make test.nds`**. Commit dumps + `tools/source/ecologygen/ecology_compat_data.c`, `ecology_strings_data.c`, `include/constants/generated/ecology_compat.h` when TSV authoring changes.

**Ecology test generation:** Host core in `tools/source/ecologygen/ecology_generate.c`; ROM copy in `src/ecology_generate.c`. Run `python scripts/dev/run_ecology_generate.py --seed 0xDEADBEEF` → `build/ecology/ecology_assignment.tsv`. Rebuild host tool: `make -C tools/source/ecologygen`.

**Oak intro** — `scripts/build/install_oak_choices.py` installs the overlay 53 picker after the intro restore step. Run `python scripts/dev/verify_oak_choices.py` on the built ROM with ndspy and Unicorn.

**Filtered National Pokédex** — Run `python scripts/dev/verify_filtered_pokedex.py` after building `test.nds`. Requires ndspy and Unicorn. Checks the packed roster, search lists, counters, cursor restoration and displayed numbers.

**Overlay 129 verify:** `python3 scripts/dev/verify_overlay129_field_addrs.py` after code changes that touch wild caps or berry hold.

**Wild encounter overlay 2 verify (Wilds-6 / KB-12):** `python3 scripts/dev/verify_encount_overlay2.py` after **`make test.nds`** — **`SetEncountData_Ecology`** (bl stub @ **`7B64`**) and **`modify_species`** @ **`7B42`**. Optional disasm helpers: `_dump_setencount_data.py`, `_dump_add_pokemon_param.py` (overlay 2 recon).

**National Park / Bug-Catching Contest:** after building `test.nds` and
`make -C tools/source/ecologygen`, run `python3 scripts/dev/verify_bug_contest_ecology.py`
inside Docker. Checks the 17-family roster across seeds and periods, packaged
contest hooks, and matching park caps for every start city.

Test runner: `scripts/dev/run_tests.sh` (also used by CI).

## `local/`

Throwaway scripts live here. Prefix with `_` when possible. When something graduates to `dev/` or `build/`, move the file and update Makefile/docs references.
