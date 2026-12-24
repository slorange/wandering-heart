# Hack notes: what HG-Engine exposes (and what it doesn’t)

Working notes for this fork so we don’t re-discover the text/data layout every session.

**New agent session?** Cursor loads `.cursor/rules/agents.mdc` automatically (build, git, workflow).

## Building `test.nds` (agents)

The user playtests **`test.nds`** at the repo root in DeSmuME — not `build/output.bin`.

| Step | Detail |
|------|--------|
| **Playable ROM** | **`make test.nds -j24`** inside Docker (see [agents.mdc § Agents: always build](../.cursor/rules/agents.mdc#agents-always-build-user-does-not)) |
| **Not enough** | Plain **`make -j24`** runs target **`all`** only (compile + NARCs into `base/`) — **no** `ndstool` repack; **`test.nds` timestamp will not move** |
| **Verify** | Check **`test.nds`** modified time after the build; reload the file in the emulator (close ROM first) |
| **Fast vs slow** | **`make -j24`** ≈ **`all`** (compile/link; often seconds after a small C change). **`make test.nds`** adds **`make.py`**, armips, NARC install, **`ndstool`** — the pack step usually dominates wall-clock time |

```bat
docker run --rm -v "e:/Code/hg-engine:/hg-engine" -w /hg-engine hg-engine make test.nds -j24
```

**Clean-build encounter packer collision:** `narcs.mk` and `overlays.mk` both define `ENCOUNTER_OBJS`. If `o2narc` receives several overlay objects and prints its usage, run `make '--eval=build/narc/encounters.narc: ENCOUNTER_OBJS := build/Encounters.o' test.nds -j24` inside Docker. The failed recipe can overwrite generated `build/encounter/api.o` with the object for `data/Encounters.c`; if so, remove that one generated object before retrying. An encounter overlay linker overflow immediately after this failure is a clue to check that object.

## Contents

Implementation recipes only — link **to** [DESIGN.md](DESIGN.md) / CHANGELOG / [TODO.md](TODO.md) for context; **design docs do not link** to HACK-NOTES, CHANGELOG, or TODO ([agents.mdc § Design docs](../.cursor/rules/agents.mdc#design-docs-and-agent-boundaries)). **Known bugs:** [TODO.md § Known bugs](TODO.md#known-bugs) symptoms + [§ below](#known-bugs-todomd). **Agents:** `.cursor/rules/agents.mdc`.

| Topic | Section |
| ----- | ------- |
| **Agents: pack `test.nds`** | [Building `test.nds` (agents)](#building-testnds-agents) |
| Ground and hidden items | [Randomized field pickups](#randomized-field-pickups) |
| Mom dialogue discovery | [Why the Mom line was hard to find](#why-the-mom-line-was-hard-to-find) |
| Text / msgenc | [How text editing works](#how-text-editing-works) |
| Important msg banks | [Known `data/text` banks](#known-datatext-banks-tracked--important) |
| What to patch first | [Easy wins vs awkward targets](#easy-wins-vs-awkward-targets) |
| Upstream scope | [Scope reminder (upstream)](#scope-reminder-upstream) |
| Living trainers | [New Bark Town to Azalea Town, and path generation](#living-trainers) |
| Badge coord gates | [Badge gate blocks](#badge-gate-blocks-field-scripting) → [Recipe](#recipe-for-a-new-gate), [League gate reference](#pokémon-league-reception-gate-r22r0101) |
| Route 36 Sudowoodo | [Remove Sudowoodo block (Route 36)](#remove-sudowoodo-block-route-36--verified) |
| Route 32 gate | [Remove Route 32 badge gate](#remove-route-32-badge-gate-south-of-violet--verified-pattern) |
| Gym Cut trees | [Remove Surge / Erika Cut trees](#remove-surge--erika-cut-trees--gym-access) |
| Cut trees (gyms + Ilex + R35) | [Remove Surge / Erika Cut trees](#remove-surge--erika-cut-trees--gym-access) |
| Post-battle heal | [Heal after every battle](#heal-after-every-battle) |
| Gym HM grants | [Gym Leader HM rewards (Johto pilot)](#gym-leader-hm-rewards-johto-pilot) → [Field HM badge bypass](#field-hm-use-without-per-gym-badge-flags), [Fly map (Kanto)](#fly-map--kanto-destinations) |
| Blackthorn Clair | [Blackthorn Gym — Clair (Rising Badge)](#blackthorn-gym--clair-rising-badge) |
| Gym TM choice (Brock) | [Pewter Gym — Brock + Gym TM choice pool](#pewter-gym--brock--gym-tm-choice-pool-prototype) |
| Interim EXP | [Full party EXP share (interim)](#full-party-exp-share-interim) |
| Trainer scaling | [Trainer level scaling](#trainer-level-scaling) |
| Generated trainer parties | [Generated trainer parties](#generated-trainer-parties-battle-5) |
| Player level cap | [Player badge level cap & Rare Candies](#player-badge-level-cap--rare-candies) |
| Paid ferries | [Paid ferry / local bypass NPCs](#paid-ferry--local-bypass-npcs-reusable-recipe) → [Route 42](#route-42-reference-verified), [Route 40 / Cianwood](#route-40--cianwood-reference-verified), [Route 31 / Route 45](#route-31--route-45-dark-cave-reference) |
| Mahogany Rocket | [Skip Mahogany Rocket arc](#skip-mahogany-rocket-arc--post-clear-town-on-load) |
| Story NPC removal | [Removing / skipping story NPCs](#removing--skipping-story-npcs-reusable-recipe) |
| Accelerated game clock ([World-4](DESIGN-WORLD.md#world-4-accelerated-daynight-cycle)) | [30-minute days (48× RTC)](#accelerated-game-clock) |
| Apricorn trees / new OW gfx | [Apricorn & custom overworld graphics (Items-6)](#apricorn--custom-overworld-graphics-items-6) |
| Mom intro / start city | [Open-world starting inventory](#open-world-starting-inventory-new-saves) → [Starter menu](#starter-selection--not-choose_starter), [Home warps](#home--bidirectional-door--interior-swap) |
| Story flag sweep (dev) | [Story flag range sweep (dev)](#story-flag-range-sweep-dev) |
| HGSS story flags (pret) | [HGSS-STORY-FLAGS.md](HGSS-STORY-FLAGS.md) — index **100–399**; add Wandering Heart notes as we map skips |
| Magnet Train | [Magnet Train (Goldenrod ↔ Saffron)](#magnet-train-goldenrod--saffron) |
| Route 4 hiker boost | [Route 4 ledge boost](#route-4-ledge-boost-cerulean--mt-moon) |
| Jasmine medicine | [Olivine Secret Medicine (Jasmine)](#olivine-secret-medicine-jasmine) |
| Mart inventories | [Mart expansion (`src/field/mart.c`)](#mart-expansion-srcfieldmartc) → [KB-18](#kb-18--saffron-mart-second-clerk-vanished) |
| Trade-item evolution | [Trade-item evolution (use on Pokémon)](#trade-item-evolution-use-on-pokémon) |
| Game Corner TMs | [Game Corner TM prizes](#game-corner-tm-prizes) |
| Overlay 129 | [Overlay 129 — engine code budget](#overlay-129--engine-code-budget) |
| Wild distance caps | [Wild level caps (distance-based)](#wild-level-caps-distance-based--verified-poc) → [Formula](#formula-and-table), [Runtime](#runtime-pipeline), [Synthetic edges](#editing-synthetic-stage-edges) |
| Wild ecology shuffle ([Wilds-6](DESIGN-WILDS.md#wilds-6-per-save-wild-ecology-shuffle)) | [Per-save ecology](#per-save-wild-ecology-shuffle-wilds-6) → [ROM PoC](#ecology-rom-integration-in-rom-poc), [Files](#ecology-file-shorthand), [Mom gen / overlay 131](#mom-gen-overlay-131-vs-host-ecologygen), [Encounter hooks (KB-12)](#kb-12--wild-ecology-encounter-hooks-setencountdata), [129↔131 (KB-11)](#kb-11--undefined-instruction-from-overlay-129--field-code-calls), [Mom freeze (KB-14)](#kb-14--mom-ecology-gen-freeze-overlay-131-compat-pointer) |
| DSPRE / map IDs | [World placement (DSPRE)](#world-placement-dspre) |
| Fishing gurus | [Fishing Rod guru NPCs](#fishing-rod-guru-npcs) |
| Map header vs NARC indices | [Field map IDs](#field-map-ids-dont-mix-them-up) |
| Known bugs | [Known bugs (TODO.md)](#known-bugs-todomd) |

## Known bugs (TODO.md)

Symptom list: [TODO.md § Known bugs](TODO.md#known-bugs). Implementation detail lives below (and in related recipe sections).

### KB-2 — Post-battle return to field crash

**Status:** The step-heal workaround avoided the old teardown crash. Its replacement runs during ARM9 result writeback and still needs desktop and phone playtesting. See [Heal after every battle](#heal-after-every-battle).

**Was:** heal during `Battle_End` party sync → crash / party corruption; overlay-12 hook experiments made it worse ([Heal § failed attempts](#heal-after-every-battle)). **Bisect:** `HEAL_AFTER_BATTLE` off in `include/config.h`.

### KB-3 — Cherrygrove guide cutscene

**Symptom:** Town Map / running-shoes tutorial cutscene still runs; guide NPC invisible (hidden on new saves via Mom intro flag sweep).

**Design:** [TODO.md — Cherrygrove guide](TODO.md#superseded-by-mom-cutscene--starting-grants).

**Fix direction:** skip or nop guide **coord / trigger scripts**, not only `FLAG_HIDE_CHERRYGROVE_GUIDE_GENT`.

### KB-4 — Slowpoke Well Rocket grunt

**Symptom:** at least one Team Rocket grunt still blocks Slowpoke Well entrance on some new saves despite Azalea rocket skips.

**Design:** [Story-3 — Team Rocket](DESIGN-STORY.md#team-rocket--remove).

**Partial work:** `openworld_story_skip_flags.inc`, `tools/patch_scr_seq_t23_azalea.py` (scr_seq member **866**), `tools/patch_zone_event_t23_azalea.py` (zone_event **071** — remove well entrance obj **0** @ **434,461**).

**Azalea rival and well actors:** The restored west-exit battle uses the original coordinate strip in zone_event **071**, now keyed to **0x415D** so saves that already skipped the vanilla trigger can still fight Silver. The original battle script skips the write to **0x4099** that would arm Farfetch’d in Ilex Forest. Slowpoke Well B1F removes objects **5–6** from zone_event **170**.

### KB-6 — Seated Mom dialogue after intro

**Symptom:** after open-world intro, talking to seated Mom shows garbled dialogue or wrong menus (vanilla Elm-fetch flow).

**Design:** [Story-1](DESIGN-STORY.md#story-1-starting-city-and-home), [Story-2](DESIGN-STORY.md#story-2-starter-pokémon-and-intro-flow).

**Cause and patch:** scr_seq **845** has out-of-order entries. Slot **6** branches backward into the original intro body, and rebuilding the table as consecutive slot bodies lost a furniture entry. In `tools/patch_scr_seq_t20_mom.py`, append the new intro and repoint slot **0**, preserving original offsets. Zone **060** Mom object **0** uses script ID **2** (slot **1**), which now jumps directly to the savings conversation. Text bank **545** shifts the stock savings messages and four local menu labels by **30**. Furniture slots **2–5** use indices **65–68**. Verify the savings menu in game after the intro. [Open-world starting inventory](#open-world-starting-inventory-new-saves)

### KB-10 — Surf wild encounters (wrong species)

**Symptom ([TODO.md](TODO.md#known-bugs)):** Surf showed wrong species (e.g. **Cetoddle**) or crash-on-catch **`"---"`** mon.

**Status (Oct 2026):** **Re-test on Wilds-6** — grass/surf/fish/headbutt share **`SetEncountData_Ecology`** ([KB-12](#kb-12--wild-ecology-encounter-hooks-setencountdata)). Surf NARC tables were always vanilla; old bug was hook/scratch path, not `Encounters.c`.

**If wrong species return:** separate from KB-12; check ecology assignment + `verify_encount_overlay2.py`. **Cap debug level 5 everywhere** = `encBank == NA` on bad `mapId` — see [debug toggles](#debug-toggles-turn-off-for-normal-play) and `sWildLevelCapDebug` @ **`0x023DFF70`** ([runtime pipeline](#runtime-pipeline)).

### KB-11 — Undefined instruction from overlay 129 → field **code** calls

**Symptom:** `ARM9: Undefined instruction` with PC in overlay **129** (`0x023D8xxx`) or garbage; often **first wild** after new game, or during **Mom intro** if 129 calls field overlay **131** functions.

**Cause:** Overlays **129** and **131** share overlapping ARM9 load windows ([memory map](#memory-map-arm9)). **`patch_level_up_evo_addrs.py`** is for **read-only field rodata** only. Patching a pointer to a **function** in 131 and calling it from 129 while 131 is unloaded executes non-code.

**Fix (verified Oct 2026):** **`src/wild_berry_hold.c`** lives in overlay **129** (`WildMonSetRandomHeldItem_hook`, `WildMonApplyHeldItemForEncounter`). Species held **tables** stay in **`src/field/wild_species_held_items.c`**; 129 uses patched **`WildSpeciesHeldCommonFieldAddr`** / **`WildSpeciesHeldRareFieldAddr`**. **`TryApplyWildEncounterHeldItem`** in `src/wild_level_caps.c` calls the 129 helper directly — do **not** use **`WildMonApplyHeldItemFieldAddr`**. Field **`AddWildPartyPokemon`** uses ARM9 **`WildMonSetRandomHeldItem`** → hook in 129.

**Verify after link:** `python3 scripts/dev/verify_overlay129_field_addrs.py` (Docker). **`build/output.bin`** is patched after **`build/field_linked.o`** and **`build/linked.o`** exist (`Makefile` `$(OUTPUT)` rule; also `make.py` `writeall()`).

**Rule:** Hot-path **logic** on the wild hook belongs in **`src/`** (129); do not assume 131 is loaded merely because a patched pointer exists. Field-service exception: the synchronous Apricorn dispatcher checks `IsOverlayLoaded(131)` before calling its patched entry, never loads/unloads overlays or yields inside the call, and returns unavailable with zero outputs when the entry or overlay is absent.

### KB-12 — Wild ecology encounter hooks (`SetEncountData`)

**Symptom:** Grass/surf/fish crashes on first wild; wrong species; **100% crash** after removing a `SetEncountData` hook from `hooks` while `base/overlay/overlay_0002.bin` still contains a trampoline.

**Historical baseline (Oct 2026):** commit **`fae496a1f`** — grass-only via **`EcologyScratchSetActiveMethod`** + **`modify_species` @ `7B42`** (no **`7B64`** hook). **Current Wilds-6:** **`SetEncountData_Ecology` @ `7B64`** for all hooked methods; **`modify_species` @ `7B42`** remains for any **`EncountParamSet`** path that still runs vanilla slot setup.

**Overlay 2 sites (US HeartGold, field overlay load ~`0x02245B80`):**

| VMA | Role | Baseline |
|-----|------|----------|
| **`0x02247B64`** | **`SetEncountData`** entry | **Unhooked:** must match **`rom.nds`** overlay 2 extract (pret US ref `04 2c f7 db 38 1c 01 21` if input ROM is retail **IPKE**) |
| **`0x02247B42`** | Tail of **`EncountParamSet`** | **Hook** (register **r3**) → overlay **129** `modify_species_encounter_data` — **not** a wrapper; bytes **`7B42–7B4B`** are replaced, then **`bx`** resume @ **`0x02247B4C`** |

**`hooks` vs `base/overlay`:** `scripts/build/make.py` only **writes** addresses listed in **`hooks`**. It does **not** restore bytes when a line is removed. A leftover **`ldr r3; bx r3`** @ **`7B64`** (same target as **`7B42`**) makes every **`SetEncountData`** jump into **`modify_species`** with the wrong stack/regs → **guaranteed crash**. After any hook experiment: **`make clean`** (re-extract from **`rom.nds`**) or restore **`7B64`** manually, then **`make test.nds`**.

**Strategies tried (do not repeat without fixing root cause):**

| Approach | Result |
|----------|--------|
| **`EcologyScratchSetActiveMethod` only in `WildEncSingle`** | **Grass OK** on baseline; **surf/fish/headbutt/smash** never set method — **`WildWaterEncSingle` clears scratch** (`EcologyActiveMethodRef = 0`) |
| Pending scratch + consume @ **`modify_species`** (`r7`, `[sp,#0x14]`) | Unreliable enc type; intermittent wrong mon |
| **`SetEncountData` C “wrapper”** calling **`0x02247B6C`** | Skips prologue/slot loop — crashes + wrong **`PartyPokemon`** |
| Asm tramp into **`0x02247B58` / `7B6C`** | **100% crash** — not a function entry |
| Stale **`7B64`** stub after removing hook from **`hooks`** | **100% grass crash** until overlay bytes restored |
| **`ldr r0; bx r0` @ `7B64`** (hook register **0**) | **`r0` = `pp` at entry** — clobbered with jump target → undefined instruction @ **`SetEncountData_Ecology`** / garbage **`PartyPokemon`** |

**Chosen architecture (Wilds-6):** **`WildEncounterFinalize`** / **`WildEncounterFinalizeForEncount`** (`src/wild_encounter_finalize.c`); **`SetEncountData_Ecology`** @ **`0x02247B64`** (`src/setencount_ecology.c`, **`hooks`**) — placeholder **`PokeParaSet`** (**Wooloo**, level **5** — obvious dev stub; **`WildEncounterFinalizeForEncount`** replaces species from ecology), then **`PokeParty_Add`**. A vanilla-looking first mon before finalize meant ecology was broken; Wooloo makes “still placeholder” obvious. **`modify_species` @ `7B42`** remains for any **`EncountParamSet`** path not via this stub. **Do not** tail-call **`0x02247B6C`**. **`7B64` hook:** use **`hooks`** bl stub (no register field — **255**), **not** `ldr r0; bx` — **`r0`–`r3` are live `SetEncountData` args at entry** (`pp`, rod, encInfo, encArea).

**Verify after `make test.nds`:**

```bash
python3 scripts/dev/verify_encount_overlay2.py
```

With **`IMPLEMENT_ECOLOGY_GENERATION`**, expect **`7B64` → `SetEncountData_Ecology+1`**; otherwise **`7B64` = `rom.nds` extract**. **`7B42`** → **`modify_species_encounter_data+1`**. Mismatch **`base/overlay` ≠ rom.nds** (unhooked) → **`make clean && make test.nds`**.

**Related:** [Runtime pipeline](#runtime-pipeline), [ROM integration (Wilds-6)](#rom-integration-wilds-6), [KB-10](#kb-10--surf-wild-encounters-wrong-species) (surf species / scratch clear), [KB-19](#kb-19--wild-shiny-sparkle-vs-caught-mon) (fixed).

### KB-14 — Mom ecology gen freeze (overlay 131 compat pointer)

**Status (Nov 2026):** **Fixed** — **`src/field/ecology_generate.c`** sets **`sEcoGenCompatView = view`** in overlay **131** and routes gen **`ECO_*`** macros through that pointer (not **`gEcologyCompatView`**). Required-route loop capped at **`ECOLOGY_NUM_REQUIRED_ROUTES`**.

**Symptom:** New game → Mom intro → message about generating Pokémon ecology → **hard freeze** (no wilds yet — **`DEBUG_ECOLOGY_GEN_LEVELS`** on wild level is useless until gen finishes).

**Not the cause (verified Oct 2026):** Overlay **131** size — **`wc -c build/output_field.bin`** was **~39 KiB** vs linker **`0x18000` (96 KiB)** after the Required-on-Route / Pairing gen rewrite. **No new `src/` ROM files** in that merge (only **`documentation/ecology.md`** added).

**Host vs ROM:** **`tools/ecologygen`** links the same **`src/field/ecology_generate.c`** with **`-DECOLOGY_STANDALONE`** and static **eco-host-csr** — assignment completes in **~30 ms** on PC. A ROM-only bug will **not** show up as slow host **ecologygen**.

**Regression (commit `12900633` vs parent `80aa029b3`):** Gen in overlay **131** was switched from **`sEcoGenCompatView = view`** (local pointer set from the **`view`** argument) to **`ecology_compat_access.h`** macros that read **`gEcologyCompatView`** globally, while **`(void)view`** discards the parameter.

| Path | Compat tables |
|------|----------------|
| **129** `ecology_script.c` | Binds NARC blob → **`gEcologyCompatView`**, calls **`fn(gEcologyCompatView, seed, …)`** via **`EcologyGenerateWorldFieldAddr`** |
| **131** `EcologyGenerateWorld` (broken) | Ignores **`view`**; all **`ECO_*`** macros dereference **`gEcologyCompatView`** (extern living in **129** image) |
| **131** (working pattern) | **`if (view == NULL) return FALSE;`** then **`sEcoGenCompatView = view;`** — macros use **`sEcoGenCompatView`**, not the global |

If **131** reads a **NULL / stale / garbage** global while **`view`** is valid, behavior ranges from instant **`FALSE`** to **de facto infinite work** (garbage **`landOffsets`** / **`numRequiredRoutes`**). Latest adds **`EcologyAssignRequiredRoutes`**, which loops **`ECO_REQUIRED_ROUTE_COUNT`** (= **`gEcologyCompatView->numRequiredRoutes`**) with **no iteration cap** — parent had no required-route phase.

**Fix (shipped):** **`static const EcologyCompatView *sEcoGenCompatView`**, **`sEcoGenCompatView = view`** at gen entry, local **`ECO_*`** macro overrides in **`ecology_generate.c`**. Do **not** revert to **`gEcologyCompatView`** inside overlay **131**.

**Related:** [Mom gen — overlay 131 vs host](#mom-gen-overlay-131-vs-host-ecologygen), [KB-11](#kb-11--undefined-instruction-from-overlay-129--field-code-calls) (wild hook must not call **131** code; Mom **function pointer** to **`EcologyGenerateWorld`** is a separate, patched path).

### KB-16 — Encounter moves not rebuilt after species/level change

**Status:** **Fixed** — **`ClearMonMoves`** immediately before **`InitBoxMonMoveset`** on wild finalize and scaled trainer parties (user-tested Nov 2026).

**Was:** Pokémon kept **stale move slots** after species or effective level changed — moves **stacked** instead of matching the final species at battle level.

| Source | Example |
| ------ | ------- |
| **Wild (ecology)** | Low-level wilds knew **Growl** and **Tackle** **plus** the rolled species’ moves — **Wooloo** stub (**`WILD_PLACEHOLDER_LEVEL` 5** in `src/setencount_ecology.c`) left placeholder moves in occupied slots. |
| **Trainers (scaling + devolve)** | Sabrina slot authored **Alakazam** L55; after **`TRAINER_SPECIES_STAGE_ADJUST`** the slot could be **Abra** but still know **Psybeam** from the pre-adjust **`PokeParaSet`** learnset. |

**Cause:** Vanilla **`InitBoxMonMoveset`** (ARM9 `0x020712D8`; learnset table patches in `armips/asm/levelup.s` only) walks the level-up table and **adds** each legal move into the **first empty** slot (`MOVE_NONE`). It does **not** clear existing slots — so leftover moves from an earlier species or stub **`PokeParaSet`** persist.

| Path | Pipeline |
| ---- | -------- |
| **Wild** | [KB-12](#kb-12--wild-ecology-encounter-hooks-setencountdata) — **`PokeParaSet`(`SPECIES_WOOLOO`, L5)** → **`WildEncounterFinalizeForEncount`** → **`ClearMonMoves`** → **`InitBoxMonMoveset`** (`src/wild_encounter_finalize.c`) |
| **Trainer** | **`PokeParaSet`(authored species, scaled level)** → … → **`ApplyEncounterStageAdjustToMon`** → **`ClearMonMoves`** → **`InitBoxMonMoveset`** (`src/field/enemy_party.c` when **`TRAINER_LEVEL_APPROPRIATE_MOVES`**) |

**Fix:** Call **`ClearMonMoves`** (`src/pokemon.c` — zeros four move IDs; same pattern as egg scripts in `src/field/script_commands.c`) before **`InitBoxMonMoveset`**. PP is set when moves are added; no need to extend **`ClearMonMoves`**.

**Verify:** Ecology grass — no **Growl**/**Tackle** unless the species learns them. Low-badge Sabrina — devolved psychics only know **`learnsets.json`** moves at slot level.

**Related:** [Trainer level scaling](#trainer-level-scaling), [Runtime pipeline](#runtime-pipeline), [KB-13](#kb-13--kb-17--wild-encounter-overwrote-the-party-lead-fixed) (lead overwritten by wild — fixed). Optional follow-up: drop Wooloo stub and **`PokeParaSet`** final species directly ([Per-save ecology](#per-save-wild-ecology-shuffle-wilds-6)).

### KB-13 / KB-17 — Wild encounter overwrote the party lead (fixed)

**Status (Nov 2026):** **Fixed**, pending playtest ([TODO § Needs testing](TODO.md#needs-testing)).

**Symptoms:**

- **KB-13:** after a wild (fishing) battle the **lead party slot** became the wild species (e.g. Bulbasaur → Tentacool).
- **KB-17:** held items "duplicated" after wild battles (first misfiled as Game Corner prize quantity). Later builds: the wild's held item ended up on the lead and the player's own item went to the bag, even when fleeing turn 1.

**Root cause:** vanilla **`SetEncountData`** (overlay 2 **`0x02247B64`**) receives the player's **save-party lead** as its first argument — **read-only**, for ability checks (Static, Magnet Pull, Cute Charm). Vanilla builds the wild in its own buffer (**`EncountParamSet`**: **`AllocMonZeroed(11)`** → **`AddWildPartyPokemon`** → **`sys_FreeMemoryEz`**). **`SetEncountData_Ecology`** treated that pointer as the wild buffer, so **`PokeParaSet`** + finalize (species, level, held item) overwrote the save lead. Usually invisible: the battle setup party is copied from the save **before** this call and copied back **after** battle. Anything reading the save party mid-battle saw the wild instead — including the **`RESTORE_ITEMS_AT_BATTLE_END`** start snapshot in **`ServerInit`**, so the reconcile treated the wild's item as the player's.

**Fix:**

| File | Change |
| ---- | ------ |
| `src/setencount_ecology.c` | Build the wild in **`AllocMonZeroed(HEAPID_WORLD)`**, **`PokeParty_Add`**, free; never write the lead pointer |
| `src/battle/battle_pokemon.c` | **`BattleEndReconcilePlayerHeldItems`**: start = save party at **`ServerInit`**; end + writes = battle party (**`BattleWorkPokemonParamGet(bw, 0, i)`**) — the copy vanilla syncs back after the hook. Per slot: same → no change; different → bag loot (wild-only when **`BATTLE_END_BAG_STOLEN_HELD_ITEMS_WILD_ONLY`**), clear, re-equip start item |

**Pitfalls:**

- The **`Battle_End`** hook runs **before** vanilla copies battle parties → setup (`0x022384D6` loop). Writes to the **save** party there are overwritten later; write the **battle** party.
- Don't snapshot via **`BattleWorkPokemonParamGet`** in **`ServerInit`** — battle work isn't ready (battle-start undefined-instruction crash).

**Related:** [KB-12](#kb-12--wild-ecology-encounter-hooks-setencountdata), [Per-save ecology](#per-save-wild-ecology-shuffle-wilds-6).

### KB-18 — Saffron Mart second clerk vanished

**Status (Nov 2026):** **Fixed**, playtested — removed from [TODO.md](TODO.md#known-bugs). Cause was `tools/patch_zone_event_violet_gym.py` deleting obj **3** / script **2** on member **365**, which is this mart, not Violet Gym (member **131**). That patch is gone. `scripts/dev/verify_saffron_mart_clerks.py` fails the zone-event build if either clerk object is missing.

**Was:** Inside **Saffron City’s Poké Mart**, the **second teller** (specialty clerk — Up-Grade, Dubious Disc, Twisted Spoon, Payapa Berry) was **gone**. The main clerk still opens the badge-tier **`ScrCmd_MartBuy`** list.

**Design:** [Items-4 § Shops](DESIGN-ITEMS.md#items-4-shops) — Saffron specialty line matches **`sSaffronMart[]`** in **`src/field/mart.c`**.

**IDs (retail HGSS naming):**

| What | Value |
| ---- | ----- |
| Map header | **`MAP_T11FS0101`** (**409**) |
| Zone event member | **365** (`build/a032/2_365`) — not the map header |
| scr_seq NARC member | **409** (`build/a012/2_409`), slot **1** — `setvar VAR_SPECIAL_x8004, 15` then `std_special_mart` |
| Specialty inventory | **`sSaffronMart`** — repoint index **15** (`repoints` @ `0210FA78`) |

**Verify:** Saffron Mart → **two** clerks at the counter → second opens Up-Grade, Dubious Disc, Twisted Spoon, Payapa Berry. Violet Gym elevator and hidden guide unchanged (scripts still on scr_seq **859**; zone **131** untouched).

**Related:** [Mart expansion](#mart-expansion-srcfieldmartc), [Violet Gym](#violet-gym-falkner--859--zone_event-131).

### KB-19 — Wild shiny sparkle vs caught mon

**Status (Nov 2026):** **Fixed** — removed from [TODO.md](TODO.md#known-bugs). **`WildEncounterApplyPlayerOtId`** in **`src/wild_encounter_finalize.c`** sets **`MON_DATA_OTID`** to **`Sav2_PlayerData_GetProfileAddr` → `profile->id`** after level/gender finalize so battle and post-catch **`MonIsShiny`** use the same OTID + PID (vanilla catch no longer re-stamps OT onto OTID **0** rolls).

**Was:** Wild **`PokeParaSet`** used OTID **0**; sparkle in battle could disagree with party after catch.

### Crash on Continue with an alternate-form follower

**Observed:** Losing to Morty crashed after the whiteout message and before the Pokémon Center appeared. A clean emulator restart also crashed immediately after Continue with level 26 Unown E leading the party. Continue reproduced on both rollback builds, before the ecology regeneration and Gym Leader hint changes. The Unown fix was confirmed in-game on the rollback build for Continue.

**Diagnosis:** The reported undefined instruction `0x93012301` landed 12 bytes into `WildEncSingle` in ARM mode. The address moved with the build, from `0x023DA710` to `0x023DA6A0`. Morty’s Gym has no wild encounter bank. The link register and stack instead pointed to follower setup and `ObjectEvent_GetGraphicsInfo`. Treat the reported PC as where execution landed.

**Debugger check:** Break at ARM9 `0x021F92DC` during Continue and read the graphics tag in R0. Unown E uses `0x0F94`. In the rollback build, its six-byte entry at `0x023D2DDC` was zero at lookup entry even though the ROM contained `94 0F F9 06 27 4E`. The crash also preceded the return from the field overlay load at `0x0203DF14`. If addresses move, read the packed table pointer from overlay 1 at `0x021F92FC` and locate the tag in the overlay 131 graphics table. That lookup scans for the tag or the end marker and requires the table to be loaded.

**Fix and remaining scope:** `get_mon_ow_tag` in `src/pokemon.c` skips the graphics existence lookup for the 28 valid Unown forms because they all have follower entries. Other alternate-form Pokémon still use the lookup. It is now resident (`FindOverworldGraphics`) and cannot run past its tables. In the ARM test with overlay 131’s memory zeroed it reports no sprite, so these Pokémon should fall back to their base form’s sprite instead of crashing. This has not been tried in game. Retest both Continue and blackout return if the symptom comes back.

### KB-20 — Wild encounter crash (single-tester report)

**Resolved (Nov 2026) — emulator setting, not a ROM bug:** the tester fixed it by changing DeSmuME **Config → 3D Settings → 3D Rendering Engine** from **SoftRasterizer** to **OpenGL 3.2**. Removed from [TODO.md](TODO.md#known-bugs). If a wild-encounter crash is reported again, ask for the renderer setting first. Original notes below.

**Symptom:** Hard **crash** when entering a **wild** encounter (grass step, surf, rod, headbutt, rock smash — exact method **unconfirmed**). Tester sees immediate freeze or emulator exception; developer **cannot reproduce** on the same shipped **`test.nds`** after retest.

**Status:** **Open / unconfirmed** — one external report only. Treat as **possible** environment, stale ROM, or save-specific corruption until a second repro or exception PC is captured. Do **not** assume ecology is broken globally ([KB-12](#kb-12--wild-ecology-encounter-hooks-setencountdata) regressions were historically **100%** on first wild).

**Repro (when available):** New save vs continued save → note map, time of day, encounter method → trigger wild → note whether crash is **before** battle fade, **during** send-out, or **after**. Compare DeSmuME vs other emulators only if tester used non-default build.

**Collect from reporter (minimum):**

| Item | Why |
| ---- | --- |
| **`test.nds` file date** (or commit hash if known) | Stale ROM vs current tree |
| **Emulator + settings** (especially **Advanced → Exceptions → Break on** in DeSmuME) | Undefined-instruction vs data abort |
| **New save vs old save** + **party** (species, eggs, full?) | [KB-13](#kb-13--kb-17--wild-encounter-overwrote-the-party-lead-fixed) party slot corruption can surface oddly |
| **Map / route**, **badges**, **lead Pokémon** | Wild level cap + ecology assignment vary by progress |
| **Ecology gen finished?** (Mom intro line completed without freeze — [KB-14](#kb-14--mom-ecology-gen-freeze-overlay-131-compat-pointer) was fixed Nov 2026) | Incomplete / corrupt ecology flash |
| **Exception PC** (ARM9 address) if DeSmuME breaks | **`0x023D8xxx`** → overlay **129** ([KB-11](#kb-11--undefined-instruction-from-overlay-129--field-code-calls)); **`0x02247xxx`** → overlay **2** encount hooks ([KB-12](#kb-12--wild-ecology-encounter-hooks-setencountdata)) |

**Likely buckets (bisect only after repro):**

| Bucket | Clues |
| ------ | ----- |
| **Overlay / hook** | Undefined instruction @ **129** or **2**; verify `python3 scripts/dev/verify_encount_overlay2.py` and `verify_overlay129_field_addrs.py` on the **built** tree |
| **Invalid mon data** | Wrong species id, broken form, or dex sprite path — compare [KB-10](#kb-10--surf-wild-encounters-wrong-species) **`"---"`** / corrupt name cases |
| **Save-only state** | Same ROM + new save OK, old save crashes → export save for local replay |
| **One-off emulator** | Single tester, zero dev repro — hardware/renderer edge case; still log emulator version |

**Fix direction (open):**

1. **Reproduce** with reporter save + ROM hash; if impossible, downgrade severity or close when no second report across N builds.
2. On break: map PC to symbol (`hooks`, overlay 129/2, **`SetEncountData_Ecology`**, **`modify_species_encounter_data`**).
3. Rule out stale **`base/overlay/overlay_0002.bin`** / wrong **`7B64`** stub ([KB-12](#kb-12--wild-ecology-encounter-hooks-setencountdata)) on **tester’s** build artifact.

**Verify after fix:** Same save + map that crashed → wild battle completes; smoke grass + surf + one rod tier on new save.

**Related:** [KB-9](TODO.md#known-bugs) (Mahogany exit — intermittent crash pattern), [KB-11](#kb-11--undefined-instruction-from-overlay-129--field-code-calls), [KB-12](#kb-12--wild-ecology-encounter-hooks-setencountdata), [KB-13](#kb-13--kb-17--wild-encounter-overwrote-the-party-lead-fixed), [Runtime pipeline](#runtime-pipeline).

---

### KB-21 — Route 5 Pokémon picker still says STORE

**Status:** Open, deferred. The label still appeared as **STORE** in playtesting after the attempted fix.

**Repro:** In the Route 5 Training Camp house, start EV Training enrollment with the girl or an EV Clean Slate reset with the older woman. Open the action menu for an eligible party Pokémon. The first action reads **STORE**. It should read **SELECT**.

**Attempted fix:** `PartyMenu_PrintContextMenuItemText` in `src/party_menu.c` substitutes the new SELECT string from bank 300, entry 264, for the native STORE string in party-menu context 18. The compiled check exercised that substitution with constructed menu data, but the in-game label persisted. The runtime cause remains unconfirmed.

---

### KB-27 — Intermittent split field sprites and black field

**Black field confirmed on 2026-12-20.** In both DeSmuME 0.9.13 captures (`black.dst` and `black2.dst`), the ARM9 vector dot product at `0x020CCE14` had one overwritten instruction at `0x020CCE24`. The matching ROM contains `0xE0CE4293` (`smull r4, lr, r3, r2`). Both states contained `0xE3A0C301` (`mov ip, #0x04000000`). Field overlays 1 and 2 matched the ROM byte for byte.

The camera calls this routine at `0x020CC008`, `0x020CC01C` and `0x020CC030` to compute its view translation. Replaying those calls with the captured ARM9 code reproduced all three bad coordinates exactly in both states. All 3,944 vertices in the first capture and all 3,754 in the second fell outside the view. Restoring just the four bytes at `0x020CCE24` in each state's decompressed WRAM (`01 C3 A0 E3` → `93 42 CE E0`, little-endian) brought geometry back into view. The player confirmed both repaired copies restored the field in DeSmuME.

**Next step.** Start from a healthy session with the matching ROM and set a write watchpoint on ARM9 `0x020CCE24–0x020CCE27` after boot. Capture the first unexpected write, including the PC, LR, registers and last field action. The bad word also occurs at the ARM9 entry point `0x02000800`, but the source of the write is unknown. If sprites split before blackout, capture a separate state then and check the same word. The link between the two symptoms remains unconfirmed.

**Earlier scratch collision.** The old scratch range at `0x021FF900–0x021FF94B` contains executable instructions when field overlay 1 or Bag overlay 15 is active. A write trace of the compiled encounter tests on the previous build hit 18 addresses in this interval. Loading another overlay could also replace cached state with instructions. A zero-filled range in the ARM9 file does not guarantee a free runtime address.

Moved the five live bindings to [resident scratch](#resident-scratch). The encounter test seeds the old range with packed overlay 1 instructions and checks that they survive. Both black-field captures were taken after this relocation.

## Why the Mom line was hard to find

It wasn’t “lots of lines in the repo.” **That dialogue was not in the repo at all.**

- HGSS stores dialogue/UI strings in msgdata NARC `a/0/2/7` (~**854** text banks).
- HG-Engine only **overrides** banks that exist as `data/text/<bank>.txt` (or are generated into `build/rawtext/` at compile time).
- At the time of the first search we tracked ~**45** banks (~**5%**). Mom’s early-game line lived in **bank 545**, still vanilla until we dumped it.

So: grepping the repo will miss most field dialogue until that bank is dumped into `data/text/`.

## How text editing works

1. Build extracts vanilla `base/root/a/0/2/7`.
2. For every `data/text/*.txt` (and generated `build/rawtext/*.txt`), `msgenc` encodes and **replaces** that bank by number (`7_<bank>`).
3. Untouched banks stay vanilla.

**To edit a missing line:**

1. Confirm `base/root/a/0/2/7` exists (after a successful build/extract).
2. Decode banks with `tools/msgenc -d -c charmap.txt` until you find the string (or script a scan).
3. Write the full bank to `data/text/<N>.txt`, edit the line, rebuild.
4. Keep the **entire bank** — replacing a bank replaces all of its strings.

Control codes you’ll see: `\n` newline, `\r` paragraph/advance, `\f` scroll, `{STRVAR_...}`, `{YESNO 0}`, etc. Validate with the build’s text checker.

## Known `data/text` banks (tracked / important)

| Bank | Role (approximate) |
|------|--------------------|
| 040 | Pokémon Center, save prompts, some Mom-at-rest text |
| **545** | **New Bark Mom house dialogue** (dumped for our test; includes “Professor Elm has been waiting…”) |
| **374** | **Route 29/46 gatehouse dialogue** (includes badge gate line) |
| 197 | Battle system messages |
| 203 | Blackout / hurry-to-Center text |
| 222 | Item names |
| 300 / 302 | Party / bag-ish UI strings |
| 435 | Shop / mart dialogue |
| 720–722 | Ability names / related |
| 728 / 729 | Trainer battle text / names (**generated** from trainer data) |
| 730 / 731 | Trainer class names |
| 003 / 749–751 | Move names/descriptions (**generated** from move data) |
| 237 / 238 / 803 / 812–817 / 823 | Species names / dex-ish strings (**generated** from species data) |
| 829–853 | Expanded item/dex/UI-style banks for newer content |
| 010 / 024 / 221 / 223 / 224 / 735 / 811 | Smaller / placeholder / misc UI banks — inspect before editing |

Generated banks: prefer editing the **source data** (`data/Moves.c`, `data/Species.c`, `data/Trainers.c`, etc.), not hand-editing `build/rawtext/`.

## Easy wins vs awkward targets

**Usually easy (in-repo source):**

- Pokémon / moves / items / abilities / learnsets / evolutions / encounters / trainers → `data/*.c`, `data/learnsets/`, `data/itemdata/`, wiki docs under `documentation/wiki/`
- Battle scripts → `data/battle_scripts/`
- Battle engine / field C → `src/battle/`, `src/field/`, `src/individual/`
- Compile toggles → `CONFIG.md`, `include/config.h`, `armips/include/config.s`
- Text **already** under `data/text/` → edit + rebuild

**Awkward / not simply in-repo yet:**

- **Map location banners** (e.g. “New Bark Town” / “Winds of a New Beginning”) — not found in tracked text; treat as vanilla until we identify the bank/system
- **Most overworld NPC dialogue** — still in undumped msg banks
- **Map scripts / events** — `armips/scr_seq/` and `data/zone_event/` (see **Badge gate blocks** below)

## Scope reminder (upstream)

HG-Engine’s main focus is the **battle engine** and related expansions (dex, moves, abilities, items, trainers). Field/story editing is possible but less paved; expect more ROM archaeology for map banners and random NPC lines.

---

## Field map IDs (don’t mix them up)

Every map uses **separate indices** from pret [`map_headers.h`](https://github.com/pret/pokeheartgold/blob/master/src/data/map_headers.h):

| Index | NARC / path | Fork override |
|-------|-------------|---------------|
| **Map header** | `include/constants/maps.h` (`MAP_*`) | — |
| **`eventsBank`** | `a/0/3/2` member `NNN` | `data/zone_event/NNN_<MAP>.json` |
| **`scriptsBank`** | `a/0/1/2` member | `armips/scr_seq/scr_seq_<NNNN>_<MAP>.s` |
| **`msgBank`** | msgdata `a/0/2/7` | `data/text/<bank>.txt` |

**Gotchas:** header id ≠ any member (Route 32 header **36** → zone_event **033**, scr_seq **232**). **`eventsBank` 077** = Ecruteak Gym, not Olivine header **77**. Walkable Route 44 = zone_event **043**, not pret `046_R44`. Wrong scr_seq member sticks in `base/root/` until re-extract from `rom.nds`. Find indices: pret filenames, [World placement (DSPRE)](#world-placement-dspre), `scripts/dev/find_zone_event_member.py`, `scripts/local/_scan_zone_events.py`.

## Living trainers

**Baseline at `3a45b36fb` on `LivingTrainers`.** [World-9](DESIGN-WORLD.md#world-9-living-trainers) has the design and [Future-10](DESIGN-FUTURE.md#future-10-living-trainers--interactions) the later ideas. There are up to three runners passing through at a time and two to four grass trainers, each with a Pokémon, who alternate between running short stretches and battling a wild Pokémon. One or two more pairs battle each other, and one or two headbutters shake wild Pokémon out of trees. One or two traders stand still and offer a trade. In Cherrygrove one or two people fish from the beach. The mix and their places are random. Everyone but the runners has a record that last for the visit, and only their characters load and unload. Runners are temporary. One controller handles them all. Everyone offers individual flavour dialogue, and those with the player’s Badge count can be battled. They are on Routes 29–33 and 46, where they replace the original trainers and most other NPCs, and in New Bark Town, Cherrygrove City, Violet City and Azalea Town, which keep their own. There are no item sales, location rewards or saved trainer identities yet.

### Where the runners come from

- **Route 29** uses map header **33** (`MAP_R29`), zone event **030**, script bank **225**, script header **470** and message bank **373**. **Cherrygrove City** uses map header **67**, zone event **064**, script bank **850** and message bank **550**. **Route 30** uses header **34**, zone event **031**, script bank **227** and message bank **375**. **Route 31** uses header **35**, zone event **032**, script bank **230** and message bank **378**. New Bark Town is header **60** and zone event **057**, Violet City **73** and **070**, Azalea Town **74** and **071**, Route 32 **36** and **033**, Route 33 **37** and **034**, and Route 46 **48** and **045**. Keep those namespaces separate. Coordinates are outdoor matrix X/Z. In `LocalMapObject`, `yCurr` is tile Z and `hCurr` is height.
- **Placement.** `narcs.mk` runs `scripts/build/patch_living_trainer_events.py` on the zone events. Run it **after** the Apricorn tree patch or it changes the trees’ IDs. It removes the original NPCs in `VANILLA_NPCS` in `scripts/build/living_trainer_npcs.py` and checks their sprites first. Everything else keeps its ID, and so do items and trees. Route 30 keeps the hidden Apricorn man (13). Route 31 keeps the sleeping man who wants the Mail (2) and the Dark Cave guide with Quagsire (9 and 10). Joey and Wade gave out their phone numbers, which are no longer available. Route 32 keeps the man who gives the Miracle Seed (0), the SlowpokeTail seller (14) and the fishing guru (19). Route 46 keeps the guide to Route 45 and Machoke (7 and 8). `HIDDEN_NPCS` lists those who stay in the event list but never appear, because the intro sets their flag, such as the Rocket in front of Azalea’s Gym. The scanner and the event check ignore them. The living trainers are not in the event list. The game creates them with movement 1: runners 64–69, then the regulars, who are grass searchers, duelists or headbutters, 70–77 for the first map in the roster and 78–85 for the second, then each trainer’s Pokémon at the trainer’s ID + 22 (86–107) with script 0, then the regulars’ wild opponents at the trainer’s ID + 38 (108–123). Original objects on outdoor maps go up to 24 and the special ones start at 250. Two duelists have neighbouring IDs, and the first is even. The ID says nothing else about a regular. Their script does.
- **Dialogue.** Every map shares one script file, member **965**, and one text file, **856**. The build writes text file 855 itself (`patch_abra_map_text.py`). `armips/scr_seq/scr_seq_living_trainers.s` holds a script for each line. Their IDs start at 10600 (`LIVING_TRAINER_SCRIPTS`), counted from 0: 0–5 for the runners by ID, 6–9 for searchers, 10–13 for the same four people while they battle a wild Pokémon, 14–17 for duelists, 18–21 for headbutters, 22–25 for their wild battles, 26–29 for people fishing, 30–33 for theirs and 34–37 for traders. The game’s table of shared script files at ARM9 `0x020FA4A4` is full, so `LivingTrainers_LoadScriptFiles` in overlay 129 wraps the only call to its lookup, at `0x020400F4`, and handles this range first. `RollTrainer` gives each regular a line that nobody else in that role on the map has, and it stays with them. A searcher’s or headbutter’s script goes up by 4 for a wild battle and back down after it. The range is also how the code tells roles apart, and the game saves it with the object. Battle scripts skip `faceplayer`. Messages 0–25 are the lines, and 26–39 are for [battles with the player](#battles-with-the-player). Keep places out of all of them.
- **Dispatch.** `routinepointers` replaces movement 1’s empty init/update callbacks at ARM9 `0x020FCEE0` and `0x020FCEE4`. Builds reuse `base/arm9.bin`, so deleting an entry there leaves its old pointer in the ROM. That is why the empty `Route29Runner_Init` stays. This is a global table. Keep the movement, ID and script checks in `src/field/route29_runner.c` so unrelated objects retain the original idle behaviour. `rom.ld` defines the native `Runner_*` calls. The runner code lives in field overlay **131**.
- **Rolling people.** `FreePerson` picks someone from `sPeople`, skipping anyone who is already there with either of their sprites, and each companion independently picks a base species from 1–493 plus `sWanderingDexExtras` in `include/constants/wandering_dex.h`, rerolling Legendary and Mythical Pokémon and Unown. `IsTrainerBannedSpecies` in `include/trainer_species.h` holds that list, which generated trainer parties share. Smeargle is only excluded from parties. Their tags are `MON_OVERWORLD_TAG_START + species`. All 510 tags and corresponding textures were found in the build. Vanilla follower IDs can be invalid in this fork. Leave the player’s follower alone.
- **Cyclists.** `RollRunner` makes one runner in six a cyclist (`CYCLIST_ODDS`), sprite 38 or 39, unless there already is one. They follow the runners’ lines, doors and dialogue but have no Pokémon. They are the last two entries of `sPeople`, after `LIVING_TRAINER_PEOPLE`, so no other trainer rolls them and they have no fishing sprite. A step uses native command `0x50`, 3 frames a tile instead of 4. With the pause after each step, which a script needs to be able to halt them, a cyclist takes 4 frames a tile and a runner 6.

### The roster

`gLivingTrainers` in `src/living_trainers.c` holds an 18-byte `LivingTrainer` for each regular (everyone but the runners): their sprite, their Pokémon, any wild opponent, their position, their Badges, their script and their progress. A record with sprite 0 is empty, because some mixes have fewer than eight people. There are eight records for each of two maps, the player’s and the one next to it. The records are the trainers. Map objects are only how they look near the player. The roster is 308 bytes in overlay 129, which stays loaded through battles, menus and other maps. Overlay 131 does not.

- **Near the player.** `Remember` copies the map objects into the record every frame, so it is current even when the game removes them on a map change.
- **Away from the player.** Searchers and duelists stop where they are, including in the middle of a battle, and continue with the same opponent when the player returns. 
- **Off the map.** A map’s people are kept for three minutes of field time away from it (`FORGET_FRAMES`), or until a third map needs the place. After that the next visit rolls new people.
- **Runners.** They have no record. Once out of sight they are gone, and the next one is somebody new.
- **Saving.** The roster is not saved. The game saves map objects, so a continued game remembers the regulars who were near the player (`Adopt`) and rolls everyone else around them. Runners are removed, because it is not known which map their line belongs to. Every character carries `LAYOUT` in the lowest three bits of `param[1]`, which the game saves. Raise it whenever the IDs or scripts change. `Adopt` then removes characters from older saves and new people are rolled. It also removes those with the IDs used before 64.

Keep shared variables out of `.bss` in overlay 129. `scripts/build/generate_ld.py` takes them for Thumb functions and gives the field overlay an address that is one too high. Use `section(".data")`, as here.

### The controller

`ManageTrainers` in `src/field/route29_runner.c` decides who has map objects, for every type of trainer. It has two callers.

- **Every frame.** `LivingTrainers_FieldFrame` wraps the call to `PlayerAvatar_UpdateMovement` at ARM9 `0x0203E16C` in the field’s main loop. The game only makes that call while the player can move, so nobody appears or vanishes during a script, menu or fade. It does not depend on any trainer existing or standing on loaded ground.
- **While the field loads.** `LivingTrainers_FieldLoad` wraps the follower setup call at overlay 1 `0x021E654A`, on arriving by a warp and after a battle or menu. The screen is still black, so it may place trainers in view. The ground may not be loaded yet, so this pass only checks for other characters on the tile. The Fly arrival takes a different branch and skips it.

**Distance.** `ShowIfNear` creates a trainer or a pair of duelists when all of their tiles are within 15 tiles of the player on both axes but still out of view. `HideIfFar` removes them once they are all more than 15 tiles away. **Runners.** Every six to fourteen seconds `SpawnRunner` picks a random line, then a random tile of it that is out of view, on loaded ground and about to lead past the player. At most three exist at once (`RUNNERS_SHOWN`). Each takes a random free ID of the six, which sets their dialogue. They are removed beyond 13 tiles, because the lines end 14 or more tiles past both borders of the route, or as soon as they have gone through a door. The camera shows about 9 tiles to each side, 9 north and 7 south, and at least 16 tiles of ground are loaded in every direction. The game skips a character’s update while the ground under it is not loaded (flag bit 12, checked at `0x0205FD98`), so keep these distances below 16.

**Encounter check.** Searchers, headbutters and people fishing are only created if `rollSpecies` finds a grass, Headbutt or Old Rod Pokémon for the map’s encounter bank. A map without an encounter bank can still have ecology for its Headbutt trees, as Azalea does. `rollSpecies` therefore takes the map ID too. `verify_encounter_overlay.py` checks every map with trees. Do not wait for generation to fail instead: on a map without grass encounters `CreateEcologyWildMon` succeeds and returns its placeholder, Wooloo. The check loads overlay 152 once for each roster.

**Room.** `HasRoom` refuses to create anyone unless the graphics slots and texture memory can take the largest sprites they could roll. See the graphics budget below.

**Creating.** `0x0205E1D0` takes an event record and works in the middle of a visit. Pass the final ID, script and sprite, because it loads the graphics. The `CreateSpecialFieldObject` wrapper always uses ID 0. **Removing.** `0x0205E3CC` alone leaves the graphics loaded until the next map change, which would fill all 29 slots. Call `0x0205E420`, then `0x021FA108`, then `0x0205E3CC`. The first two are what the game does when it swaps a sprite. Wait a frame before reusing an ID, or old shadows can attach to the new character.

**Two maps at once.** `FindMaps` looks up the map under the player and 16 tiles to each side of them in the field’s map matrix, and gives the ones with living trainers a place in the roster. Both have people at the same time, so nothing changes when the player crosses the border. It does not look diagonally, so people on a map that only touches at a corner appear late. Every character carries the keep flag (bit 10), or the game would remove them at the border. Living trainers are only ever removed by distance. Wild Pokémon are rolled for the player’s map, so a trainer on the other one waits with their next wild battle until the player is there.

**Runners at a border.** Lines of both maps end and start on the same two tiles. At the end of a line, `ChangeMap` picks a random line of the other map that starts there. The top bit of the line number says which of the two maps it belongs to.

### Starting places

`scripts/build/gen_living_trainer_spots.py` scans the maps in its `MAPS` table and writes `build/living_trainer_places.bin`, which is installed as member 20 of `a/0/2/8`. The file starts with a bit for each map that has living trainers (68 bytes), then a 32-bit offset for each of the 540 map headers. Each map has a `LivingTrainerMap` with the runners’ lines, then rectangles of 6 bytes each for grass and duel areas, then places beside headbutt trees and places to fish of 4 bytes each. Route 29 has 13 grass areas, 11 duel areas and 36 places beside trees. Cherrygrove has no grass, 7 duel areas, 16 places beside trees and 24 to fish. Route 30 has 16 grass areas, 18 duel areas, 16 places beside trees and 16 to fish. Route 31 has 8, 5, 8 and 14. Run the generator to see the others.

**Terrain files.** A land member (`a/0/6/5`) has a 16-byte header, `0x1234`, the size of a block of sound data, that block, and then the 32×32 tile attributes. The block is empty on most routes but not in Cherrygrove or New Bark. Reading the tiles from byte 20 regardless shifts every row, which sent the first Cherrygrove runners through walls. The generator therefore also checks that each door in `MAPS` stands on a door tile (`0x69`, or `0x6D` and `0x6E` for gates and caves).

`LoadMap` in `src/field/route29_runner.c` reads the lines into one of two 522-byte buffers in overlay 131, once per map or field reload. `RollRegulars` reads the places into a temporary allocation. More maps therefore cost no overlay space. `HasPlaces` keeps the 68 bytes of map bits loaded. A map without lines, grass, duel areas, trees or places to fish rolls nobody for them.

`narcs.mk` only runs the generator when the file is missing or one of its inputs changes (the script, `data/Headbutt.c`, the Apricorn tree placements or the lists of NPCs). The result is always the same otherwise. It reads the terrain and events from `rom.nds`, plus the extra Apricorn trees from `patch_apricorn_trees.py` and the tiles in `ADDED_NPCS` of NPCs that other patches add. It stops if the route has terrain in `rawdata/changed_maps`, which only Cinnabar Island has. It ignores folders with `failed` in their name, as the build does. Route 42’s terrain is the original. On every build the event patch compares the file with the final event list and stops the build if an object, sign or warp stands in an area or on a line. It does not scan again.

The event check covers every map in `MAPS` and the reach of original NPCs who wander.

- **Ground.** People stand on `0x0000`, `0x0400` and `0x0D00` (wood). `0x0600` is stairs, but also the paving of town squares. A tile of it counts as a square if it is part of a paved area of 4×4, and people stand there too. Runners’ lines share the squares instead of spreading out over them (`USED_COST`), which leaves the rest free. Lines of a neighbouring map that end on this one are kept clear as well. If a town has no grass and at least eight duel areas, `RollRegulars` always rolls two duels.
- **Grass areas** are at least 2 tiles wide and 4 long, and reachable from the path. Each gets at most one searcher. The trainer starts with their Pokémon behind them and two more tiles of the area ahead.
- **Duel areas** contain only ground where any row of four tiles along their axis works. The first `duelAreasEast` entries hold rows going east and the rest rows going south. No row touches grass, the runners’ lines, the landing tile of a ledge or a tile beside an object, sign or warp, or leaves people nearby without a short way around. They stay 4 tiles from the neighbouring maps. Areas under 12 tiles are left out to save space.
- **Headbutt trees** come from the route’s `treeCoords` in `data/Headbutt.c`, the same trees the player can use. The entry is the Pokémon’s tile and the direction of the tree. The tiles on both sides of it, along the tree line, must be clear too and follow the same rules as duel rows, except that they may be on a runner’s line as long as it is not next to a ledge jump. The trainer takes one side at random and the wild Pokémon lands on the other.
- **Places to fish** need two free tiles side by side at the shore, for the trainer and their Pokémon, with two tiles of deep water (behaviour `0x10` or `0x15`) in front of both. People may stand in shallow water (`0x17`) and on sand (`0x21`), which runners avoid. The entry is the trainer’s tile, the direction of the water and the side the Pokémon is on. Cherrygrove’s are nearly all along x = 536, facing west. The water there is 8 pixels lower than the beach. The game treats more than about a tile as blocked.

`RollRegulars` picks one of three mixes with equal odds: 4 searchers and 1 duel, 3 and 1, or 2 and 2. It adds one or two headbutters and, if the map has places for them, one or two people fishing, who take records from searchers. One or two traders do the same, or one if there are two duels. With too few records, each role gets one person first. It places duels and headbutters first, at least 12 tiles from each other on one axis. People fishing and traders keep 6 (`CLOSE_SPREAD`), because shores are short and Cherrygrove has little room. About 2% of visits to Cherrygrove have no trader in the simulation. The terrain is usually not loaded at that point, so the lists must only hold valid tiles.

### Grass searchers

`SearchGrass` in `src/field/route29_runner.c` has no path. `RollSearcher` sets the first line. A line is 3–6 steps, and also ends at the edge of the grass (behaviour `0x02`) or at an obstacle. The next line starts without a pause. The Pokémon uses the same `Follow` and `CanSwap` code as the runners, so they swap tiles when running back.

**Switching lines.** `ChooseLine` runs back along the same line 70% of the time, steps over one or two tiles and then runs back 20% of the time, and turns across the line 10% of the time. A new line needs three clear grass tiles (`SHORTEST_LINE`), otherwise the trainer runs back. If a character is in the way, it tries to step around and continue, then to step over and run back, then to turn across, and only then runs back. `SEARCH_DIR` also holds the direction after stepping over, so a switch continues correctly after the trainer is unloaded and uses no extra memory. Trainers never leave the grass but can end up anywhere in their patch, so do not rely on their starting tile.

**Switching to a battle and back.** `PHASE_LEFT` in the state bytes counts down steps while running (8–39 the first time, then 20–51) and attacks while battling (4–11). At zero, `StartBattle` turns the trainer to face its Pokémon, which is always one tile behind, and creates a wild one on the grass tile beyond it. If that tile is blocked or not grass, the player is more than 11 tiles away (13 north or south), there is no room or generation fails, the trainer runs a few more steps and tries again. `EndBattle` removes the wild Pokémon after an attack by the trainer’s own. The trainer’s script range records which phase it is in.

### Headbutters

`LureWild` in `src/field/route29_runner.c` has the Pokémon ram the tree with the `sHeadbutt` drawing offsets, then waits 40–71 frames. The first state byte holds the direction of the tree. After every second hit (`HITS_PER_DROP`) it calls `StartBattle`, which needs no grass here and passes the Headbutt method to `RollWild`, so the species come from the route’s Headbutt ecology slots. The wild Pokémon falls into place for 10 frames (`FALL_FRAMES`, vertical part of the drawing offset). From there it is the same battle as a searcher’s, and `EndBattle` returns to the tree. If the landing tile is taken, the player is too far or there is no room, the trainer keeps going and tries again after two more hits. The player’s own Headbutt finds nothing 1 time in 4, which does not apply here.

### Fishing

People fishing use the headbutters’ code. `LureWild` tugs the trainer towards the water instead (`sTug`) and waits 90–217 frames between tugs, about 3 to 7 seconds. After every second tug `StartBattle` rolls a Pokémon with the fishing method. The rod depends on the trainer’s Badges: Old Rod below 4, Good Rod below 8, then Super Rod. The wild Pokémon jumps out of the water in front of the trainer’s Pokémon, not in a row with both like in other wild battles, so `WildDirection` gives its place. Only other characters can block that tile. They never turn to the player, because every frame of their sprite holds the rod.

**Sprites.** Each of the 27 people in `sPeople` has a second sheet, graphics **1862–1888** in `a/0/8/1`, with tags from **7000** in the same order. `scripts/dev/draw_fishing_sprites.py` drew them from the normal sheets into `data/graphics/overworlds/appended`. The build only uses those PNG and palette files, so touch them up by hand if needed. Running the script again overwrites them. They have the same format, size and frame order as the normal sheets, so a person fishing costs no more graphics memory than anyone else. Keep each at 15 colours plus the transparent one. Half the time the game first tries the Fisherman (347).

### Traders

`RollTrader` puts a trader and their Pokémon on two tiles of a duel area. The first four state bytes are a random seed, which `GetTradeLists` turns into both lists each time they are needed, so they take no memory and survive saving. It only accepts species that are their own first stage in `data/BabyMons.c`, read with the native function at `0x0207123C`. That leaves 212 families.

**The script.** All four lines go to `trade_talk` in `scr_seq_living_trainers.s`. It uses script command `living_trainer` with the actions `OFFERS`, `WANTS`, `CHECK` and `EXCHANGE` (`Trade` in `src/field/route29_runner.c`), and `BEATEN` once the trade is done. Messages 48–51 are the greetings, 52–58 the menu and 59–64 what they want, by how many there are. The mark is the same as for battles (`WantsMark`).

**The trade.** The script uses the game’s own trades. `load_npc_trade 0` prepares the first one and `EXCHANGE` changes it: the species, item, OT and `tradeno`, which becomes `NPC_TRADE_LIVING_TRAINER`. `npc_trade_exec` calls `CreateTradeMon_Internal`, swaps the Pokémon and only then plays the animation. For that `tradeno` it skips the fixed IVs and nickname and takes the level from the trade. The game’s trades do not evolve Pokémon.

**From the PC.** `trade_party_select` opens the Day Care’s picker (`DaycarePC_HandleScript` in `src/portable_pc.c`) with action 4. It uses party context 3 instead of 18, which has no Store option, and its own box messages (bank 25, 66 and 67). Slot 254 (`DAYCARE_BOX_SELECTION`) means a Pokémon from the PC, and `DaycarePC_GetSelection` returns it. `EXCHANGE` stores its address and box in the `NPCTrade`, in place of the IVs. `src/npc_trade.c` wraps the two steps of the native trade task, at `0x020679A2` and `0x020679AC`. The first gives the animation the boxed Pokémon. The second puts the new one in its place in the box, without touching the party. Every other trade goes to the native functions.

### Battles with the player

**Badges.** `RollTag` gives every trainer 0–16 Badges when they are rolled, with four times the odds for the player’s own count (`MATCH_ODDS`, 4 in 20). `param[1]` holds the count in bits 3–7, whether the player beat them in bit 8 and a team number from 0–63 in bits 9–14. The event record is 16-bit and bit 15 must stay clear. Regulars keep the value in their record. A runner loses it when they go out of sight.

**Who can battle.** `WantsBattle` needs the same Badge count and no earlier loss to the player. Trainers who are already battling keep their mark, but their `battle` script says they are busy instead of offering. The others offer again after their wild battle. Duels never end, so duelists never get to it. No trainer flag is set, so a trainer who is rolled again later is new.

**The mark.** `AddMark` creates the native exclamation mark (overlay 1 `0x02200540`, graphics 9) with its own update callback. The native one stays above the character until someone deletes it, and it asserts if the character is gone. `Mark_Update` checks both first and deletes the effect. `gLivingTrainers.marks` holds a bit per trainer so nobody gets two, and `LivingTrainers_FieldLoad` clears it because effects do not survive a field reload. A mark uses the same pools as the grass rustles and is skipped when they are nearly full, then tried again every frame.

**The script.** The `talk` macro calls `living_trainer`, script command 209 (the unused `DummyTextTreasure`), which `routinepointers` sends to `LivingTrainers_ScriptCommand` in overlay 131. It is only valid while the field is loaded. It returns the offer, trainer entry and Badge count in script variables. After a win the script records it on the trainer. A loss is a normal whiteout.

**Talking.** A trainer’s tile changes at the start of a step and they take one every 7 frames. The native check (`0x0203DBF8`) only looks for someone on the tile in front of the player on the frame A is pressed, so moving trainers are hard to talk to. Three wrappers in the overlay 1 A-press handler (`0x021E6C24`) help. `LivingTrainers_FindPersonInFront` sends an A press at a trainer’s Pokémon or wild opponent to the trainer. When people, signs and terrain all find nothing, `LivingTrainers_FindOtherScript` looks for the closest trainer up to 4 tiles ahead and at most 2 to the side, and `LivingTrainers_StartOtherScript` passes that trainer to the script. `CanTalkAcross` stops at terrain and objects but not at ledges, other living trainers, Pokémon or the player’s follower. The `living_trainer` command turns the trainer to the player, because the native `faceplayer` only reverses the player’s own direction.

**Trainer entries.** `sPeople` gives each of the 27 sprites and the two cyclists an entry in `data/Trainers.c` with a matching class, name and defeat line. They reuse unused “Mickey” entries, listed last in `sTrainerTextOrder`. The party in the entry is ignored, because `src/field/enemy_party.c` generates teams from the class and Badge count. `gLivingTrainers.team` is mixed into its seed, so people who look alike have different teams. It is 0 in every other battle, which leaves those teams unchanged. The Pokémon following the trainer is not part of the team.

### Battles between characters

`Fight` in `src/field/route29_runner.c` runs from the trainer’s task and alternates attacks between its Pokémon and the opponent. Wild opponents start at `FIRST_WILD`. The first duelist of each pair runs the battle for both, using the second duelist’s Pokémon. Their battle never ends.

An attack is a short lunge and recoil in the drawing offset at object `0x88`, so neither Pokémon leaves its tile. The offset at `0x7C` (`faceVec`) does not work, because `0x021F8D80` clears its horizontal parts every frame on a standing Pokémon. Native hop commands `0x2C`–`0x33` play the ledge-jump sound each time, wherever the object is on the map.

`RollWild` runs before the wild object is created and passes the sprite and shininess in the event record. It builds a full Pokémon with `CreateEcologyWildMon`, the generator behind real grass encounters, then keeps only its sprite and shininess. Level, evolution, form and time of day therefore match what the player can meet. It passes no lead Pokémon, so the player’s lead ability has no effect, and it cannot return a roamer. `RollWild` holds overlay 152 open with `EncounterOverlay_Open` around the whole roll, so each new battle loads it once. Calls made in between reuse the loaded overlay. Refresh the level cap first, because the cached cap can be left over from the previous map. Any call from overlay 131 into resident code needs `LONG_CALL` on its declaration. Without it, the linker sent this call through an ARM veneer and it crashed in the ARM test.

**Shiny Pokémon.** Bit 0 of `param[2]` marks a Pokémon object as shiny. The native check at overlay 1 `0x0220553C` ignores it except on objects 253, 250 and 251 (the follower and Day Care Pokémon). `FieldPokemon_IsShiny` replaces that check and adds the living trainers’ Pokémon. The wild opponent keeps the generated Pokémon’s own result (`SHINY_ODDS`, 1/128) and trainers’ Pokémon use 1/64. The game saves `param`, so a shiny stays shiny for the visit.

**Object loading.** On a map change, `0x0205E104` removes objects from the old map unless they carry the keep flag (bit 10). The new map’s whole event list is then created at once. The drawing code has no distance check, so every object from the event list holds its graphics slot until the map changes. Living trainers free theirs when they are removed. Objects near a map edge can be shared with the neighbouring map through event entries with script `0xFFFF`.

**Field effect sprites.** Grass rustles, emotes and dust share one sprite pool, separate from the character graphics budget. Anyone standing in tall grass holds one rustle, and anyone moving holds up to three. The native pool has 32 sprites and the grass effect never checks for a full pool. It then wrote its position to address 0, which is the interrupt handler in ITCM, and the game froze without a message. `src/field/grass_rustle.c` raises the pool to 64 and cancels a new rustle when fewer than 8 sprites or 8 effect tasks (of 80) are left. None of the other overlay 1 effects that create a sprite through `0x021F1740` check for a full pool either. The tall grass (behaviour `0x03`) on Route 36 has the same guard, `TallGrassRustle_Init`. Those that follow walking characters, created at `0x021FF596` and `0x021FFD2A`, still need it before living trainers use maps where they appear.

**Graphics slots.** The field allows 64 map objects and 32 distinct overworld graphics at once. Three graphics slots are reserved, leaving 29. Each Apricorn tree colour is a separate graphic, as is the bare tree, even though every tree is placed as sprite 262. Harvesting also spawns a fruit object with its own graphic and switches the tree to the bare sprite, so `GRAPHICS_LIMIT` stops living trainers at 27. Reusing a sprite costs no extra slot. In native test runs Route 29 peaked at 18 slots.

**Texture memory.** Map and character textures share one 256 KiB pool, whose free list starts at `0x021D84E4` (`gFreeTextures`). The game does not check for a failed allocation at `0x02025B40`. It would upload the new sprite to address 0, over the map’s textures. `HasRoom` therefore needs a free block for the largest possible sprites plus 16 KiB for the player’s follower and field effects.

| Texture | Size |
| --- | --- |
| Trainer | 6,144 B |
| Most Pokémon | 4,096 B |
| Large Pokémon (for example Steelix, Wailord and Ursaluna) | 16,384 B |
| Player | 12,288 B |
| Route 29 map and buildings | 68,432 B |
| Largest map and buildings (Routes 35–37 and Ecruteak) | 84,944 B |
| Fixed effects, measured on Route 29 | about 17,000 B |

That leaves about 176 KB for characters on Route 29 and 160 KB on the heaviest maps. On the heaviest, after the player, a large follower and the spare 16 KiB, about 11 trainers with normal Pokémon fit, close to the slot limit. With only large Pokémon it is 5. The map figures come from each area’s texture files and only Route 29 was checked against live memory. The lowest largest free block in native test runs was 53 KB. The palette pool is mostly empty and is not a limit.

### Movement and collision details

**Lines.** The file holds lines from each way out of the map to every other one, each with the exit it leads to and its own ledge jumps, because ledges only work one way. The generator finds them with Dijkstra’s algorithm. A tile of grass costs 3 extra steps and a turn 0.6. Tiles on or next to an earlier line cost 2.5 more, which keeps the lines apart. Tiles beside deep water cost 3 more, which leaves the shore free for people fishing. A line is one byte per straight part, with the direction in the top two bits and up to 63 tiles below, ending with 0. Route 29 has three lines each way between its borders and two each way between the gate and either border (`LINES`, `DOOR_LINES`). There are none from one door to another, except between two gates. `way_in` and `way_out` make an exit that runners only come from or only go to, and `one_way` in `Map` leaves out single pairs. Ledges make Route 46 one-way: runners come from Route 45 or Dark Cave and leave by the gate to Route 29, where they only come out. New Bark Town has no lines of its own. Route 29’s turn around there. Route 29 has 10 lines, Cherrygrove 22, Route 30 6 and Route 31 12. The lines of a map must fit in 512 bytes (`LIVING_TRAINER_LINE_BYTES`) with their starting tiles. A ledge counts as a tile of the line. `FirstTile` and `NextTile` walk along a line. The runner’s native 16-byte `unkD8` stores the line, how far along it they are, delays, a detour of up to 16 steps in two bits each and a movement completion flag. The game can serialize this block. Keep saved state small and avoid storing pointers in it. Raise `LAYOUT` after changing it or the lines.

**Doors.** An exit in `MAPS` is a `border`, out of sight, or a `door`, which is the warp’s own tile. A `gate` is a door that leads on to another area. Route 29’s is the gate to Route 46, with two warp tiles. Route 31 has the gate to Violet City, at (518, 269) in and (518, 270) out, and Dark Cave at (565, 269). Runners come out at (626, 389) and go in at (627, 389). A door one tile wide uses the same tile for both. In towns, use the doors of Pokémon Centers, Marts and Gyms, but not of houses. Cherrygrove’s are the Mart at (555, 391) and the Pokémon Center at (564, 391). Doors of buildings are solid, so a runner’s last step ignores the terrain and only checks for people. The top bits of a line’s starting tile say whether it starts and ends at a door (`fromDoor`, `toDoor`). Object flag bit 9 (`INSIDE`) hides a character, as the game’s own invisibility command does.

- **Coming out.** `PickStart` uses the door whenever it is within view, unless the player is within two tiles or somebody stands in or before it. The Pokémon starts hidden on the trainer’s tile and appears when it follows them out.
- **Going in.** `GoInside` hides the trainer at the end of the line and has the Pokémon follow. `ManageTrainers` then removes both in full view.
- **Blocked.** A runner who cannot leave the doorway goes back inside after four tries, so nobody stands in the way of the player’s only way in.

Runners play no door animation or sound. The gate has no animated door, but most buildings in towns do.

`CheckTile` checks each move and every tile of a detour. Bit 2 means the ground and bit 4 that someone is in the way. It replaces the native `0x02060B90`, which has three problems for runners. It overlooks people whose height differs by 16 pixels, so on stairs two or more tiles long it misses the person one step away. It blocks ground 20 or more pixels above or below the character. It does not block water. `CheckTile` ignores height and only allows plain ground (behaviour 0), grass and tall grass. `CanAppear` ignores height too, or nobody could appear above or below the player’s level. A terrain-only failure can mean the next map section is unloaded. Runners stagger retries by ID. `FindPass` measures the steps to every tile within 5 tiles, then chooses the tile of the line that leaves the fewest steps in total, and the furthest one if several do. A detour that is already heading the right way therefore joins the line further on instead of returning to it. It keeps right where both sides are equal. After four failed tries it also accepts another line, preferably in the same direction, as long as that line is clear for as far as the search can see. After twelve it turns back along any line going the other way. The wait before each try grows with the number of failed tries. The middle of Route 29 has a passage two tiles high that nearly every line uses, so turning back sooner made runners step back and forth between lines there. The search checks up to 120 tiles at about 2,000 instructions each on Route 29, so think about frame time before raising `RADIUS`. Recheck every queued step. `CanSwap` allows an object-only collision with the runner’s own partner in both planning and execution. Without that exception the player can trap a pair against terrain.

The trainer looks up its live partner by ID + `TRAINERS` through the object manager at offset `0xB4`. Its task advances both native movements and waits for both to finish. The Pokémon enters the tile the trainer vacates. This also handles swaps. Avoid adding a second movement tick in the partner callback.

**Claiming a tile.** The native movement only gives a character their new tile on its first frame. `RunStep` runs that frame at once. Before, it came one update later, and two trainers could both start a step to the same free tile.

**Height.** Routes 30 and 31 have several levels, joined by stairs. New characters are created at height 0, like the original NPCs in the events. The game sets the real height from the ground before their first update. Talking from a distance only works at the player’s own height.

**Ledges.** When the next tile of a line is a ledge in the direction of travel (`sLedges`), the runner checks the landing tile and jumps. A blocked landing counts as an obstacle. The Pokémon moves onto the takeoff tile and jumps on the trainer’s next step. Native commands `0x38`–`0x3B` jump two tiles north, south, west and east in 16 frames in the ARM test. Detours can jump ledges too, so a runner can go around someone who stands on a landing tile.

### Next step — other maps

To add a map, add it to `MAPS` in the generator. It then checks the final events on every build. The controller, IDs, dialogue and borders work for any map. Counts below cover the 70 outdoor maps on the main matrix: 42 routes, 5 water routes and 23 towns.

1. **Original NPCs.** Add those to remove to `VANILLA_NPCS`, after a review for quests, gifts and services, and those that other patches add to `ADDED_NPCS`. The routes have about 230 fixed trainers. Living trainers can stand in the way of scripted scenes. In Cherrygrove that is the rival scene at the eastern exit, where runners pass.
2. **Exits.** Two maps next to each other must share the tiles at their border, as Route 29 and Cherrygrove do (`WEST_R29`, `EAST_R29`), with everyone keeping to the right. Where the next map has no living trainers, end the lines at least 14 tiles past the border. Change those ends when it gets them. A line has at most 255 steps. Route 32’s longest is 225. Routes 27 and 45 may need shorter lines. A map with more doors needs fewer lines for each.
3. **Generator.** Every outdoor map is at the matrix’s lowest height. Routes 47 and 48 have bridges with other behaviours (`0x70`–`0x73`) and are left out for now. Water splits Routes 27 and 42, which need `one_way` pairs or separate exits. It refuses maps with edited terrain, which is only Cinnabar Island.
4. **Who appears.** `RollRegulars` rolls the same mixes everywhere, without those the map has no place for, and three runners at most. Only one of the 23 towns has a useful amount of grass, so the others mostly have runners, duels and traders. Water routes have almost no ground.
5. **Scenes.** Living trainers can stand in the way of a scripted scene. Playtest the rival in Azalea and the Kimono Girl in Violet City, as well as the rival in Cherrygrove.
6. **Graphics.** `HasRoom` already measures this, but maps with up to 13 different original sprites leave room for fewer people.
7. **Space.** Overlay 131 has 6,764 bytes free and overlay 129 has 5,152. The two line buffers take 1,044 bytes of overlay 131. The next larger tables there are evolution levels (7.4 KB) and wild held items (5.9 KB).

For this matrix (`a/0/4/1` member 0) the header grid begins at byte 8, followed by one height byte per cell and then the 16-bit land member IDs. The `a/0/6/5` members have 32×32 little-endian tile attributes at byte 20. Ordinary ground is `0x0000` and `0x0400`, grass is `0x0002`, and the ledges are `0x8038`–`0x803B` (east, west, north, south).

**Space budget.** With the maps up to Azalea Town, `build/output.bin` uses 47,744 bytes starting at `0x023D3060`, leaving **5,152 bytes** before reserved data at `0x023DFF00` in overlay 129. `build/output_field.bin` uses 61,844 bytes from `0x023C2400`, leaving **6,764 bytes** before `0x023D3000` in overlay 131. The overworld sprite table used to take 10.0 KB of overlay 131. Followers now take one byte per species there (`gFollowerSizes`), and `FindOverworldGraphics` in `src/overworld_graphics.c` works out the rest of an entry. It replaces the lookups at overlay 1 `0x021F92DC` and `0x021FA248`. The entry it returns for a follower or a person fishing only lasts until the next call. The largest tables left are evolution levels (7.4 KB) and wild held items (5.9 KB). Compare before and after each build. Check the full allocated sections, including data and BSS. The linker’s `_end` alone missed trailing data in this build. Run `scripts/dev/verify_resident_layout.py` against the packed ROM.

**Verification.** This workstation has ignored, optional helpers `scripts/local/_native_jump.py` and `scripts/local/_test_ledge.py`. Run from the repo root with `python -m scripts.local._native_jump` and `python -m scripts.local._test_ledge` on the matching build. The first runs native jump code with field services stubbed. The second runs compiled callbacks with simulated collisions and timing. Both were written for the first version of the runners, and `_test_ledge.py` no longer matches the code. They do not verify rendering, real field timing or save/reload behaviour. The user handles emulator playtesting.

## Badge gate blocks (field scripting)

Reusable pattern: walk-past coord trigger → script checks badge count → message + step player back, or pass through if requirement met.

**IDs:** [Field map IDs](#field-map-ids-dont-mix-them-up) — Route 46 gatehouse: header **134**, scr_seq **226**, zone_event **130** (we once patched scr_seq **134**, a dungeon, by mistake).

### Recipe for a new gate

1. **Zone events** — copy vanilla JSON from pret (`files/fielddata/eventdata/zone_event/<index>_<MAP>.json`) into `data/zone_event/`. Add a `coords` entry:
   - `scriptId`: gate script slot + 1
   - `x`, `z`, `w`, `h`: rectangle on the guard line (`w` = width in x, `h` = depth in z)
   - `var`: must **not** be `0` (that disables the trigger); use e.g. `VAR_TEMP_x400F`
   - `val`: compare value (often `0`)
2. **Script** — in the matching `armips/scr_seq/scr_seq_XXXXX_<MAP>.s`, use an empty slot (often `_000`):
   - `scrcmd_609`, `lockall`, `count_badges`, compare, `goto_if_ge` pass branch
   - else: `faceplayer`, `npc_msg <index>`, `apply_movement obj_player, …`, `wait_movement`, `wait_button_or_walk_away`, `closemsg`, `releaseall`
   - Step-back movement: **`step 13` (south) + `step 1` (face down)** — relative `step 104` only turned the player without moving
3. **Text** — gate line in the map’s msg bank (`data/text/<bank>.txt`); add a line, set `npc_msg` to that index
4. **Build** — Docker `make test.nds -j24` → test in `test.nds`

### Zone event rebuild (Makefile)

1. Vanilla extract → `build/a032/2_<index>`
2. `tools/zone_event_enc.py` on each `data/zone_event/*.json`
3. Repack → ROM as `a/0/3/2`

Helper files: `tools/zone_event_enc.py`, `data/zone_event/events/event_<MAP>.h`, `scripts/dev/test_zone_event_roundtrip.py`.

### Pokémon League Reception Gate (R22R0101)

Map header **299**, [zone event 270](../data/zone_event/270_R22R0101.json), [scr_seq 213](../armips/scr_seq/scr_seq_00213_R22R0101.s), [message bank 361](../data/text/361.txt). Object 2 moved from the Route 22 exit to (9, 5) facing south. The east exit has no trigger.

- South (Route 26) uses slots 1 and 4, 12 badges, messages 0 and 5.
- North (Victory Road) uses slots 2 and 5, 16 badges, messages 2 and 4.
- West (Route 28) uses slots 3 and 6, `FLAG_GAME_CLEAR`, messages 1 and 3.

Each pair lists the outbound trigger then the talk script, and the denial then the success message. Triggers check facing before enforcing access. A denial steps the player back, while success is silent unless the player talks to the guard. Slot 7 skips vanilla guard repositioning. Preserve Janine’s slots 8–9 and messages 7 onward.

---

## Remove Sudowoodo block (Route 36) — verified

**Goal:** walk Violet ↔ Goldenrod / Ecruteak with **0 badges**; Sudowoodo never blocks the path. **Tested in-game:** tree hidden on first Route 36 visit (new save).

### Wiring (pret decomp)

| What | ID / symbol |
|------|-------------|
| Map header | `MAP_R36` = **40** |
| zone_event member | **037** (`037_R36.json`) |
| Sudowoodo object | `obj_R36_usokky` |
| Hide flag | `FLAG_HIDE_ROUTE_36_SUDOWOODO` (**450**) |

Mom intro (`scr_seq_t20_mom_script0.s`) **`setflag FLAG_HIDE_ROUTE_36_SUDOWOODO`** with other world-clearance flags — before the player can reach Route 36. Route 36 scr_seq stays vanilla.

**Option B (fallback):** remove `obj_R36_usokky` from `037_R36.json` if the flag alone leaves collision (not needed — Mom flag sufficient).

**Out of scope for now:** Floria / SquirtBottle / flower-shop chain, moving Sudowoodo encounter elsewhere.

---

## Remove Route 32 badge gate (south of Violet) — verified pattern

**Goal:** walk Route 32 toward Union Cave / Azalea with **0 badges**; no Cooltrainer M stop, no invisible barrier line.

### Wiring (pret decomp)

| What | ID |
|------|-----|
| Map header | `MAP_R32` = **36** |
| zone_event member | **033** (not 040 — that is Route 39 / Moomoo Farm) |
| scr_seq member | **232** (not 225 — that is Route 29) |

Vanilla gate: **coord script 3** at `(475,305)`; **obj1** sprite **328** `(477,305)` script **2** (GSMIDDLEMAN1 — renders as an old man). No Miltank barrier sprites (those live on Route 39 member 040). No outdoor-matrix duplicate found (unlike Mahogany).

| File | Role |
|------|------|
| `tools/patch_zone_event_r32_badge.py` | Remove blocker NPC, barriers, coord trigger |
| `tools/patch_scr_seq_r32_badge.py` | OnLoad sets flags **550/552**; NOP walk-past/coord/talk scripts |
| `narcs.mk` | Hook after scr_seq / zone_event extract |

**Test checklist:** new save → leave Violet south → no NPC stop, path walkable toward Ruins/Union Cave.

---

## Remove Surge / Erika Cut trees — gym access

**Status:** verified in-game (Aug 2026). 0 badges, no Cut — Vermilion Gym door, Celadon Gym door, and Erika inside Celadon Gym all reachable.

**Goal:** reach Vermilion and Celadon Gyms (and Erika inside her Gym) without Cut — [Story-3](DESIGN-STORY.md#story-3-story-and-script-policy).

| Map | zone_event member | Trees removed |
|-----|-------------------|---------------|
| Vermilion City | **051** → `2_051` | 1 outside Gym |
| Celadon City | **052** → `2_052` | 1 outside Gym |
| Celadon Gym | **352** → `2_352` | 3 inside maze |
| Ilex Forest (`D36R0101`) | **114** → `2_114` | 1 @ **(16, 62)** — header **117** ≠ eventsBank **114** |
| Route 35 (`MAP_R35` = **39**) | **036** → `2_036` | 1 @ **(380, 265)** — optional; `tools/patch_zone_event_r35_cut_tree.py` |

Cut trees are `SPRITE_TREE` (86) + `std_field_cut` (script 10000) objects — **not** Blender map geometry.

| File | Role |
|------|------|
| `tools/patch_zone_event_gym_cut_trees.py` | Strip matching tree objects from the members above (incl. Ilex `2_114`) |
| `narcs.mk` | Hook after zone_event extract |

Surge Gym interior keeps the trash-can puzzle (no cut trees there).

**Verified:** new save, 0 badges, no Cut mon — Vermilion/Celadon gym doors; Ilex Forest Route 34 ↔ 35; optional Route 35 outdoor tree.

---

## Heal after every battle

**Status:** Recovery runs when the encounter writes the final party back to the save, before overworld restoration. The Repel step handler no longer heals. Test immediate rematches and follower selection on both desktop and phone.

**Design:** [Battle-1](DESIGN-BATTLES.md#recovery) — full HP/PP/status restore after every battle (wild, trainer, flee; no special exclusions).

| What | Where |
|------|--------|
| Toggle | `HEAL_AFTER_BATTLE` in `include/config.h` (enabled by default; comment out to disable) |
| Form / items hook | `Battle_End` @ overlay 12 **`0x0B90`** → `BattleEndRevertFormChange` only (no heal in battle overlay) |
| Writeback | ARM9 `0x0205239C` gets the save party at `0x020523AE` and passes it as the destination at `0x020523E2`. The existing single-call hook runs `BattleBoxSpike_CopyPartyResult` in `src/battle_box_spike.c`. |
| Timing | Restore borrowed slots and apply pending catches first. Call native party copy `0x020748B8`, then `HealParty(to)` outside the Battle Box branch. The battle outcome and source party remain available for result processing. |
| Recovery | ARM9 `0x02090C1C` is the same routine used by the partner encounter path at `0x0205081E`. It restores HP, clears status and replenishes PP. Paths that skip player party writeback do not invoke this hook. |

**Historical step-heal limitations:**

- Party stays injured on the field until the **first full step** — follower sprite/order can lag (e.g. lead fainted in battle) until party menu refresh.
- **Turn-in-place** (no step) can enter another battle without heal.
- **Back-to-back trainer chains** at one tile can run multiple fights with no step between.
- A pending heal flag in ARM9 scratch near `0x021FF940` proved unreliable. The current hook needs no pending state.

**Oct 2026 — party corruption (“Bad Eggs”):** iterating **`party->members[i]`** or using **`party->count`** instead of **`Party_GetMonByIndex`** / **`PokeParty_GetPokeCount`** caused **`SetMonData`** on wrong memory — checksum failures, Bad Eggs in slots 1+, possible **`LDMIA with Empty Rlist`** on later battles. **Corrupted saves are not repaired by a fixed ROM**; test on a new save.

**Agent notes (do not repeat without new evidence):**

| Attempt | Result |
| -------- | ------ |
| Pending flag + heal on `StoreFieldSysPtr` (ARM9) | **Crash before fade** if pending is set — heal during `Battle_End` party sync. Do not call heal from `StoreFieldSysPtr`; preserve **`r0`** if adding other logic there. |
| Pending flag + heal on step/menu only | Stable but heal often **did not run** (flag/trigger/save pointer issues). |
| Overlay 12 hook @ **`0xEB6`** (any stub) | **Crash before fade** — 8-byte patch clobbers post-`pop` insns; bad branch (e.g. PC **`0x021E3FA0`**, undef **`0x0100091F`**). On a dirty tree, re-extract overlay 12 from **`rom.nds`** or patch vanilla bytes back @ **`0xDE8` / `0xEB6`**. |
| `HealAfterBattle_*` C from battle overlay @ `Battle_End` | **Crash** — do not `bl` save/party code from overlay 12/130 stubs. |
| Heal in `BattleEndRevertFormChange` / start of `Battle_End` | No lasting heal — vanilla overwrites save party after sync. |
| Heal on `UnloadOverlayByID(OVERLAY_BATTLE)` | No heal — path did not run reliably in testing. |
| `WIPE_SYS_EndCheck` hook | **Load/overworld crash** — do not skip first 8 bytes of vanilla; restore @ **`0x0200FB5C`**. |
| Second hook @ overlay `080011A2` (“end of `Battle_End`”) | **Battle-start crash** — site is not battle-end-only. Removing the hook from `hooks` **does not** revert bytes in `base/overlay/overlay_0012.bin`. |
| Heal every step (safe iteration) | **Works** for HP/PP/status; see limitations above. |

**If [KB-2](#kb-2--post-battle-return-to-field-crash) or heal regressions return:** bisect with `HEAL_AFTER_BATTLE` off in `config.h`. For **battle-start** crash after overlay experiments, re-extract overlay 12 from `rom.nds` (preferred) or restore 10 vanilla bytes @ `080011A2` through `080011AB`. Helper: `python scripts/local/check_overlay12_hook.py`. For **end-of-battle** heal, use a **verified** hook after vanilla party sync (decomp/xref) — not another guessed offset; consider vanilla **`heal_party`** scr cmd **282** or decomp heal helper instead of hand-rolled `SetMonData` loops.

**Files:** `include/heal_after_battle.h`, `src/battle_box_spike.c`, `rom.ld` and the existing ARM9 party-copy entry in `hooks`. No overlay-12 heal hook.

**`bytereplacement` (repo tool):** at pack time, **`scripts/build/make.py`** writes literal hex bytes into **`base/arm9.bin`** or **`base/overlay/overlay_NNNN.bin`** (see [DS code injection — bytereplacement](https://ds-pokemon-hacking.github.io/docs/generation-iv/guides/hgss-code_injection/#bytereplacement)). Used elsewhere in this fork for table sizes and hook stubs. **Not part of the shipped step-heal fix** — only needed if you experimentally patched overlay 12 / WIPE and need to undo bytes without a full **`make restore_build`**.

---

## Gym Leader HM rewards (Johto pilot)

**Status (Nov 2026):** all **16** Leaders playtested — badge, level-cap line, HM or mart mention, TM choice, and rematch. **Morty**’s pre–Burned Tower elder line is still blank ([KB-8](TODO.md#known-bugs)). Whitney’s first win still cries and withholds the badge; the reward block runs on the talk after the chase.

**Design:** [World-3](DESIGN-WORLD.md#world-3-hms-and-field-moves), [Battle-3](DESIGN-BATTLES.md#first-defeat-rewards) — after the badge fanfare, choose the field reward by **`count_badges`** (any-order Gyms), then award the Gym TM. Badge counts **1** and **4** announce shop availability for Flash and Headbutt respectively. Cave entry checks for a Pokémon that knows Flash.

| What | Where |
|------|--------|
| Toggle | `GYM_BADGE_COUNT_FIELD_REWARDS` in `include/config.h` |
| Field HM use | `OPENWORLD_FIELD_MOVES_NO_BADGE_GATE` — [Field HM badge bypass](#field-hm-use-without-per-gym-badge-flags) (verified Sep 2026) |
| Shared logic | `armips/include/gym_badge_hm_reward.inc` — level cap (`10 + 4×badges`, 80 at 16) + HM table |
| Shared text | `data/text/854.txt` — level cap, HM names, TM intro |
| Falkner | scr_seq **859** — slots **0–5** patched (`tools/patch_scr_seq_gym_falkner.py`, armips slots **1–5**). Zone event is **131** (`T22GYM0101`) and stays vanilla — do **not** edit member **365** (that is the Saffron Poké Mart). TM choice in slot **1** (Aerial Ace + Pluck always, Roost @**4**), rematch **712**, text **558** indices **20–26** — [Violet Gym](#violet-gym-falkner--859--zone_event-131). `FLAG_GOT_TM51_FROM_FALKNER` (**115**) |
| Morty | member **922**, slot **1** — `scr_seq_morty_gym_slot1.s`, text **614** (blank-line bank; labels **20–24**, rematch **25–28**). Fling + Payback always, Shadow Claw @**2**, Shadow Ball + Dark Pulse @**6**. Rematch **715**. `FLAG_GOT_TM30_FROM_MORTY` (**166**) |
| Pryce | member **932** — **append-only** ([Mahogany Gym — Pryce scr_seq 932](#mahogany-gym--pryce-scr_seq-932)); text **622** labels **10–13**, rematch **14–17**. Hail only below **2** badges, Avalanche @**2**, Blizzard @**8**, Ice Beam @**10**. Rematch **716**. `FLAG_GOT_TM07_FROM_PRYCE` (**210**) |
| Jasmine | member **913**, slot **0** — `scr_seq_jasmine_gym_slot0.s`, text **606** labels **25–28**, rematch **29–32**. Steel Wing only below **2** badges, Gyro Ball @**2**, Iron Tail + Flash Cannon @**6**. Rematch **717**. `FLAG_GOT_TM23_FROM_JASMINE` (**194**) |
| Clair | member **943**, slot **0** — `scr_seq_clair_gym_slot13.s`, text **631** labels **14–15**, rematch **16–19**; zone_event **137** — [Blackthorn Gym](#blackthorn-gym--clair-rising-badge). Dragon Claw only below **8** badges, then Dragon Pulse. Rematch **719**. `FLAG_GOT_TM59_FROM_CLAIR` (**218**) |
| Bugsy | member **869**, slot **1** (script **2**) — `scr_seq_bugsy_gym_slot1.s`, text **567** labels **7–9**, rematch **10–13**. Silver Wind only below **4** badges, U-turn @**4**, X-Scissor @**6**. Rematch **713**. `FLAG_GOT_TM89_FROM_BUGSY` (**127**). Playable room is `MAP_T23GYM0102`; entrance **868** has no battle. On-transition slot **16** (level scripts **642**) initializes the puzzle and clears hide flag **746** |
| Whitney | member **886**, slot **0** only — `scr_seq_whitney_gym_slot0.s`, text **582** labels **14–18**, rematch **19–22**. First win cries (no badge). Slot **1** chase and slot **4** on-transition stay vanilla. Badge talk: Attract only below **2** badges, Facade @**2**, Return @**4**, Hyper Beam + Giga Impact @**8**. Rematch **714**. `FLAG_GOT_TM45_FROM_WHITNEY` (**133**) |
| Chuck | member **877**, slot **0** — `scr_seq_chuck_gym_slot0.s`, text **574** labels **15–19**, rematch **20–23**. Brick Break only below **4** badges, Bulk Up + Drain Punch @**4**, Focus Punch @**6**, Focus Blast @**8**. Rematch **718**. `FLAG_GOT_TM01_FROM_CHUCK` (**186**). Still increments `VAR_UNK_4134` and sets `VAR_SCENE_ROCKET_TAKEOVER` when that counter is **3**. On-transition slot **1** (level scripts **650**) — leave vanilla. `VAR_TEMP_x4000 == 0` still shows the training line |
| Brock (Kanto) | member **752**, slot **0** — `scr_seq_brock_gym_slot0.s`, text **462**, trainer **253** / rematch **720**; TM choice + badge gating + rematch — [Pewter Gym](#pewter-gym--brock--gym-tm-choice-pool-prototype). `FLAG_GOT_TM80_FROM_BROCK` (**383**) = took a Brock TM. On-transition slot **3** (level scripts **525**) clears hide flag **756** on entry |
| Misty (Kanto) | member **760**, slot **0** — `scr_seq_misty_gym_slot0.s`, text **469** (pre **8**, post **9**, badge **10**, revisit **13**, labels **17–19**, rematch **20–23**); trainer **254** / rematch **721**; TM03 / TM18 / TM55 (Brine **4** badges) — [Cerulean Gym](#cerulean-gym--misty--gym-tm-choice-pool). `FLAG_GOT_TM03_FROM_MISTY` (**384**). On-transition slot **3** (level scripts **533**) — leave vanilla; slots **4–7** = Machine Part / Rocket (story skip flags) — do not patch |
| Lt. Surge (Kanto) | member **778**, slot **23** (script **24**) — `scr_seq_surge_gym_slot23.s`, text **485**; trainer **255** / rematch **722** — [Vermilion Gym](#vermilion-gym--lt-surge--gym-tm-choice-pool). **`MAP_T06GYM0101` (365)** is the playable interior (warp from Vermilion **051**). `MAP_T08GYM0101` (480) / scr **809** is **Fuchsia Gym (Janine)**, not Vermilion. `FLAG_GOT_TM34_FROM_LT_SURGE` (**385**). On-transition **script 23** = slot **22** (level scripts **551**) repairs fence collision for Thunder Badge holders; slots **0–21** retain the trash-can puzzle |
| Janine (Kanto) | member **809**, slot **1** (script **2**) — `scr_seq_janine_gym_slot1.s`, text **514** (pre **0**, post **1**, badge **2**, revisit **4**, labels **19–21**, rematch **22–25**); trainer **257** / rematch **724**; TM06 always, TM84 @**6**, TM36 @**8**. Below **6** badges the menu is skipped and TM06 is given directly — [Fuchsia Gym](#fuchsia-gym--janine--gym-tm-choice-pool). `FLAG_GOT_TM84_FROM_JANINE` (**301**). On-transition slot **0** (level scripts **582** = `02 01 00`) — leave vanilla |
| Blue (Kanto) | member **743**, slot **0** — `scr_seq_blue_gym_slot0.s`, text **454**; trainer **261** / rematch **727**; Swagger always, Safeguard @**2**, Double Team @**4**, Swords Dance @**6**, Trick Room @**8**. Below **2** badges the menu is skipped — [Viridian Gym](#viridian-gym--blue--gym-tm-choice-pool). `FLAG_GOT_TM92_FROM_BLUE` (**382**). On-transition slot **2** — flag flip only |
| Erika (Kanto) | member **786**, slot **0** — `scr_seq_erika_gym_slot0.s`, text **492**; trainer **256** / rematch **723**; Bullet Seed always, Grass Knot @**2**, Giga Drain @**4**, Solar Beam + Energy Ball @**8**. Below **2** badges the menu is skipped — [Celadon Gym](#celadon-gym--erika--gym-tm-choice-pool). `FLAG_GOT_TM19_FROM_ERIKA` (**292**). On-transition slot **2** (level scripts **559**) — leave vanilla. Do not rewrite zone **352** (cut trees) |
| Sabrina (Kanto) | member **829**, slot **0** — `scr_seq_sabrina_gym_slot0.s`, text **531**; trainer **258** / rematch **725**; Skill Swap + Psych Up always (menu is never skipped), Calm Mind @**4**, Dream Eater @**6**, Psychic @**10** — [Saffron Gym](#saffron-gym--sabrina--gym-tm-choice-pool). `FLAG_GOT_TM48_FROM_SABRINA` (**386**). On-transition slot **4** (level scripts **602**) — leave vanilla |
| Blaine (Kanto) | member **15** (`2_015`), slot **0** — `scr_seq_blaine_gym_slot0.s`, text **053**; trainer **259** / rematch **726**; Sunny Day always, Will-O-Wisp @**2**, Fire Blast + Overheat @**8**, Flamethrower @**10**. Below **2** badges the menu is skipped — [Cinnabar Gym](#cinnabar-gym--blaine--gym-tm-choice-pool). `MAP_D11R0106` (**457**), not a `*GYM0101` header. `FLAG_GOT_TM50_FROM_BLAINE` (**381**). Level scripts **276** use slots **8** and **9** — leave vanilla |
| Patch tools | `tools/patch_scr_seq_gym_{falkner,morty,pryce,jasmine,clair,brock,misty,surge}.py` — all but Pryce use `patch_script_slot()` (appends the new slot body, repoints only that slot; vanilla bytes never move); **Pryce is special** (do not rebuild 932) |
| Badge test hook (fixed Nov 2026) | `hooks` line `PlayerProfile_TestBadgeFlag_hook 02028F98` used branch register **r1**, which is the `badgeNumber` argument — the stub overwrote it with the hook address, so every non-bypass `TestBadgeFlag` returned FALSE (trainer card showed no badges, `CheckBadge` always 0, mart badge rows hidden) while `count_badges` / save menu still counted correctly. Now **r2**. **Rule:** the last column in `hooks` is the scratch register for the jump stub — pick one that is **not an argument** of the hooked function (r0–r3 are args) |
| Slot order pitfall | Vanilla slot bodies are often stored **out of table order** (e.g. 943: slot 0 at byte 274, slot 1 at 26). The old `extract_scripts` + `build_scr_seq` rebuild silently dropped / misaligned slots — fixed in `patch_scr_seq_gym_falkner.py` only. Ferry / rod-guru / Mom / other patchers still carry their **own copy** of the old rebuild; unaudited — suspect them first if a patched map crashes on entry or an NPC runs the wrong script |
| Map header lookup | Script IDs in zone_event / level scripts are **1-based** (script N = slot N−1). Find a map's scr_seq / level-script / msg / zone_event members from the arm9 map header table (24-byte entries) before patching |
| Verify | `scripts/build/verify_falkner_gym_hm_patch.py build/a012/2_859 …`; Clair: `scripts/build/verify_clair_gym_patch.py build/a012/2_943` |
| Recon | `scripts/dev/inspect_gym_slots.py` (after `build/a012_vanilla` exists) — leader trainer id per slot |

**Text bank indexing:** `msgenc` treats every line as a message index, including blank lines. Vanilla dumps of `558.txt` / `614.txt` have a blank line between each string — leader scripts must use indices **0, 2, 4, 6, 8** for pre / post / badge / TM / already-beaten. **`622.txt` compacted (0–4).** `606.txt` keeps two placeholder lines at 3–4 so TM = 5 and already-beaten = 6 (Steelix trade strings stay at 7+). **`631.txt` (Blackthorn Gym)** is compact (one string per line, **14** messages) — Clair leader uses **3** pre, **4** post-win, **7** TM flavor; TM intro is **`854` index 9** via `non_npc_msg_extern` (same as Morty). **Before editing any gym text bank, decode indices** (`tools/msgenc -d … build/text/7_NNN`) — off-by-one in `631` shows post-win “Take it.” before battle or bag-full text after TM.

**HM rows (badges earned → reward):** 2 Cut, 3 Rock Smash, 5 Fly, 6 Surf, 7 Strength, 10 Whirlpool, 12 Waterfall, 14 Rock Climb. Counts **1** and **4** use bank **854** to announce **TM70 Flash** and **TM05 Headbutt** in Poké Marts. The badge-count inventory lives in `src/field/mart.c`. Other counts without an HM row award the badge and Gym TM.

**Flow:** win dialogue → `GiveBadge` → receipt → `SEQ_ME_BADGE` → shared level-cap line → **`count_badges`** → HM line (if row) + `SEQ_ME_WAZA` + silent `giveitem` → shared TM intro + fanfare + TM + Leader flavor text.

**Test:** beat a Gym as **2nd** badge → Cut; as **5th** → Fly; badge **1** or **4** → no HM, TM only.

### Mahogany Gym — Pryce scr_seq 932

**Do not** patch Pryce with `patch_slot1()` / `build_scr_seq()` like Morty or Jasmine. Member **932** is only **528 bytes** and **two** script entries with retail-specific layout:

| Slot | File offset | Role |
|------|-------------|------|
| **0** | **190** | Ice puzzle, entering the last room, Pryce battle, badge fanfare (`trainer_battle` @ **222** in vanilla) |
| **1** | **10** | Short flag script (~25 bytes), **not** the Leader talk script |

Rebuilding the offset table (or replacing “slot 1” with a full Leader script) breaks slot **0** → crash when entering Pryce’s room. Bisect: `GYM_BADGE_COUNT_FIELD_REWARDS` off leaves vanilla **932** and confirms the HM patch path, not ice tiles alone.

**Working approach** (`tools/patch_scr_seq_gym_pryce.py`, verified in-game Oct 2026):

1. Copy the retail **528-byte** member verbatim (offset table: slot **0** → **190**, slot **1** → **10**).
2. Leave bytes **190–315** unchanged except the badge-owned branch at **210** (room entry through `SEQ_ME_BADGE` + `wait_fanfare`).
3. Replace the vanilla TM tail (**315–528**) with opcode **22** `goto` to bytecode appended at file offset **528** (pad remainder with `scr_end` / zero).
4. Append `armips/scr_seq/scr_seq_pryce_gym_hm_ext.s` → `build/pryce_gym_hm_ext.bin` (`gym_badge_hm_reward.inc` + the TM choice). Hail is item **334**. Below **2** badges the menu is skipped.
5. Retarget the badge-owned `goto_if` at file **210** to `_pryce_revisit` in that extension (armips `-sym`). That branch used to enter the photo script at **376**, which this trampoline already overwrites. Revisit is now bag-full retry or rematch trainer **716**. Decline uses text **622** index **4**.

`scripts/build/verify_falkner_gym_hm_patch.py` accepts HM bytecode in the appended tail (whole-member scan for **932**). Recon: `scripts/dev/decode_pryce_932.py`, `scripts/dev/inspect_gym_slots.py` on `build/a012_vanilla/2_932`.

`scr_seq_pryce_gym_slot1.s` is a **Morty-style skeleton only** — not wired into the retail 932 patcher; keep for reference if 932 is ever restructured.

Mahogany **town** rocket skip is unrelated — [Skip Mahogany Rocket arc](#skip-mahogany-rocket-arc--post-clear-town-on-load).

### Field HM use without per-Gym badge flags

**Status: verified in-game Sep 2026** — Mom HM02 + party Fly without Storm Badge; Goldenrod dept mart shelves still badge-gated.

**Toggle:** `OPENWORLD_FIELD_MOVES_NO_BADGE_GATE` in `include/config.h` (on by default with open-world HM work). Covers party-menu HM checks and direct A-button HM interactions. Required for [OPENWORLD_TESTING_GRANTS](#open-world-starting-inventory-new-saves) HM02 to work from the party menu — granting the item alone is not enough; vanilla `FieldMove_CheckFly` still demands Storm Badge without this hook.

Vanilla `FieldMove_Check*` (arm9 ~`0x02067F00`) calls `PlayerProfile_TestBadgeFlag` for a **specific** Gym badge before returning `FIELD_MOVE_RESPONSE_NEED_BADGE` (2). That is independent of gym HM grants and of `FLAG_GOT_HM*`.

| What | Where |
|------|--------|
| Hook | `src/field_move_badge.c` → `PlayerProfile_TestBadgeFlag_hook` @ arm9 `0x02028F98` |
| Party-menu bypass | When caller LR is in `0x02067F87`–`0x0206888B` (party field-move checks), return TRUE |
| Direct interactions | `scripts/build/patch_field_hm_badges.py`, wired through `narcs.mk`, patches member **146**. The direct actions check for a learned move across the party and PC regardless of the party-menu badge bypass setting |
| Preserved | Mart badge shelves (`ScrCmd_MartBuy`, LR in field overlay ~`0x023Cxxxx`), TM teach helpers, other script/map gates |

**Vanilla per-move badge checks** (pret `field_move.c`; rebases: re-scan arm9 for `bl #0x02028F98` from `FieldMove_Check*`):

| Field move | Vanilla badge | `BADGE_*` index |
|------------|---------------|-----------------|
| Rock Smash | Zephyr | 0 |
| Cut | Hive | 1 |
| Strength | Plain | 2 |
| Surf | Fog | 3 |
| Fly | Storm | 4 |
| Whirlpool | Glacier | 6 |
| Waterfall | Rising | 7 |
| Rock Climb | Earth | 15 |

Flash and Headbutt have **no** `TestBadgeFlag` call in vanilla field-move checks — their gates are script/map-side ([World-3](DESIGN-WORLD.md#world-3-hms-and-field-moves)).

**Test:** new save with `OPENWORLD_TESTING_GRANTS` → Mom HM02 → teach Fly → party menu Fly without Storm Badge; Goldenrod dept mart still gates shelves by badge count; Gym-granted HM (e.g. Cut as 2nd badge) usable without owning that Leader’s vanilla badge flag.

**Direct field moves from storage:** Cut, Rock Smash, Strength, Rock Climb, Surf, Waterfall, Whirlpool, and Headbutt use command **208**, subcommands **31–33**, to find the first non-Egg Pokémon that knows the move, buffer its nickname, and play the shared show-Pokémon effect where applicable. The search checks the party first, then the PC in box and slot order. The learned move and the action's normal terrain and state requirements determine eligibility. Fly uses a field-party Pokémon through the Pokémon menu.

**Automatic Flash:** The outdoor warps from Routes 31, 45, and 46 into Dark Cave and both Route 10 entrances into Rock Tunnel start shared field-move script **10019** (member **146**, slot **19**). It uses the same collection lookup and nickname buffer. Command **208/34** enters at the original destination anchor, then the script applies the native Flash weather effect. Map setup carries that lighting between sections of the same cave.

`armips/scr_seq/scr_seq_cave_flash.s` uses message bank **854**, indexes **13–14**. Every entrance is approached from the south. On denial, the script moves the player south one tile and moves an active follower north at the same time if it occupies that tile.

`scripts/build/patch_field_hm_badges.py` adds slot **19** by shifting the existing entry offsets together and preserving the shared script body. Several entries point into other scripts, so rebuilding the member as a list of separate script bodies breaks those shared entry points. After a build, run `python scripts/build/patch_field_hm_badges.py build/a012 --verify` to check the direct field-move patches.

**Traversal hooks:** The native traversal tasks in overlay **1** share a performer resolver at **0x021F3100**. It supplies a temporary copy of a boxed Pokémon for the duration of the serialized field task. Shore Surf checks the collection at **0x021E7534** during the A-button interaction. Waterfall checks at **0x021F252E**, after the movement handler confirms direction, Surf state, and waterfall terrain.

**Movement lag regression (Dec 2026):** The original Waterfall hook at **0x021E6BBE** could scan up to **900 PC slots** on ordinary movement updates whenever no party Pokémon knew Waterfall. Keep the collection lookup behind the native traversal checks. The rebuilt packed ROM was checked to confirm that ordinary movement skips the scan, valid waterfall approaches accept a boxed Pokémon that knows the move, and an approach with no move user refuses traversal.

**Playtest status:** The user confirmed **Cut, Headbutt, and Surf** in DeSmuME before the lag fix. Retest overworld movement in the rebuilt ROM and test **Waterfall, Whirlpool, Rock Smash, Rock Climb, and Strength** with a boxed-only move user. Include both Waterfall directions, prompt cancellation, and a check that having the HM in the Bag is insufficient when no Pokémon knows the move. Verify the packed script inputs with `python3 scripts/build/patch_field_hm_badges.py build/a012 --verify`.

**Out of scope (for now):** `FLAG_GOT_HM02` and changes to Surf terrain restrictions ([Future-14 § Field HMs from the full collection](DESIGN-FUTURE.md#field-hms-from-the-full-collection)).

### Fly map — Kanto destinations

**Status: implemented, awaiting in-game cross-region Fly confirmation** — `OPENWORLD_FLY_MAP` in `include/config.h`. Kanto scrolling and Johto ↔ Kanto selection use ARM9 hooks. **`Pokegear_GetMapUnlockLevel`** on linked arm9 at **`0x0202EE70`** (pret getter — **not** **`0x0202EE84`**, mid-function in rebased arm9 → Fly crash). Do **not** hook overlay 101 into overlay 129 (Fly map may unload 129).

Vanilla gates the Fly / Pokégear map on **`SavePokegear.mapUnlockLevel`** (0 = Johto scroll only, 2 = full Kanto), set by story **`ScrCmd_804`** — not by Mom’s `UpgradePokegear(1)` and **not** by `PlayerProfile.gameClear`. Cross-region spot picking compares each flypoint’s region to **`mapApp->curRegion`** (struct field @ **+0x0E** in overlay 101). Pret’s **`ov101_021EA7E4`** label does **not** line up with the live retail gate (see attempts below).

| Hook | File | ARM address |
|------|------|-------------|
| `Pokegear_GetMapUnlockLevel_hook` (clamp return to ≥ 2) | `src/fly_map_openworld.c` | arm9 `0x0202EE70` |

Individual cities still require **`FLAG_SYS_FLYPOINT_*`** (Pokémon Center visit). Re-scan after rebases: `python scripts/dev/verify_fly_map_hooks.py` (after `base/` exists).

`PokegearTownMap_LaunchApp_hook` replaces the ARM9 launcher at **0x0203EAB0** before entering the map application. It preserves vanilla allocation (heap **11**, size **0x2C**), argument initialization (**0x02092D8C**), application launch (**0x0203EA5C**), and ownership/return pointer. For kind **0** (Fly), only transient `args.x/z` become **(28×32, 6×32)**, the native neutral Indigo region. This permits either region in the unmodified destination filter, as already used by Abra. Actual map ID, matrix marker/cursor coordinates, save pointer, visit flags, selection/cancellation and Fly landing/animation tasks remain native. Kind **1** (ordinary town map) keeps its original arguments. No saved location or actual Indigo map is changed.

Validation: `python scripts/dev/verify_cross_region_fly.py` exercises the installed ARM9 hook and compiled launcher from Johto, Kanto and Indigo source arguments, verifies marker/result/save-pointer preservation and unchanged ordinary town maps, and compares the function bytes against packed overlay 129. Run `python scripts/dev/verify_abra_travel_arm.py` and `python scripts/dev/verify_center_abra.py` for Abra regression coverage. Playtest Fly in both directions, same-region Fly, unvisited destinations and cancellation after reloading `test.nds`.

**Target ([World-1](DESIGN-WORLD.md#world-1-world-transportation), [World-3](DESIGN-WORLD.md#world-3-hms-and-field-moves)):** once HM Fly is unlocked, fly to **visited cities in both regions** without E4 or SS Aqua story prerequisites — without setting `gameClear` on new saves.

#### Cross-region fly attempts (pinned)

**Historical attempts:** Kanto **map scroll** via arm9 **`Pokegear_GetMapUnlockLevel`** hook @ **`0x0202EE70`** was the only working change before the launcher fix above.

**Tried (overlay 101, retail base ~`0x021E7740`):** pret-named helpers and guessed **`0x021EF09C`** / **`0x021E81A8`** patches — crash, no-op, or no cross-region spot pick. Pret labels do not match live callers; need BL graph from party Fly → overlay 101, not symbol grep.

**Resolved approach (Nov 2026):** retain the native spot filter and supply the neutral region through launcher arguments, as with Abra. The failed overlay patches are not required. Earlier session recon was **`scripts/local/`** only (not in git).


### Unown roamers

- **Release and advice** — `armips/include/unown_roamer_release.inc` checks the four native puzzle flags (2423–2426). `scripts/build/patch_alph_roamer_notice.py` adds the one-time notice after the underground landing movement and camera shake. Flag 2522 records the notice. The Research Society's Unown advice menu uses the four puzzle flags.
- **Movement and persistence** — `src/field_roamer.c` uses the native route adjacency table for ordinary movement and a 1-in-16 long-jump roll. The Kanto pool skips Routes 12 and 18 as destinations and uses connections across them. The ordinary wild-battle exit at ARM9 `0x02050C8E` saves the punctuation forms' HP and status to the miscellaneous save block. Encounter finalization restores those values after setting level 45.
- **Map and escape** — Overlay 101 draws two extra markers in the native roamer loop and scrolls them with the map. `scripts/build/patch_unown_map_icons.py` builds their tiles from members 532 and 533 of the base ROM's Pokémon icon archive. The enemy escape handler checks sleep and freeze at execution time. Subscripts 516 and 517 play recovery and then run the native enemy escape when trapping checks pass.

### Violet Gym (Falkner) — 859 / zone_event 131

**Status (Nov 2026):** Elevator and guide hide verified. TM choice is in the leader slot and still needs a playtest: Aerial Ace and Pluck from the first badge (menu always opens), Roost at **4**. Rematch trainer **712**.

Vanilla Violet Gym uses **six scr_seq slots**, not just the leader. Open-world patches scr_seq **0–5** only. Zone event member **131** (`T22GYM0101`) stays vanilla. Member **365** is the Saffron Poké Mart (`T11FS0101`); an object-removal patch aimed at “Violet Gym obj 3” deleted that mart’s specialty clerk (obj **3**, script **2**). Do not strip objects from **131** either: guide NPCs stay in the file and are hidden with flags **739** / **740**.

| Slot | Role | Patch |
|------|------|-------|
| 0 | OnLoad | **`patch_scr_seq_gym_falkner.py`** — keep vanilla **`violet_gym_init` (324)** (3D lift platform + gymmick save); prepend **`setflag` 739/740** (Sprout-skip guide hide); **`hide_person 1`** (opcode **101**) right after init and again before `scr_end`. **Must not** omit init (lift disappears; **`VioletGymElevator`** crashes). **Must not** remove **obj 1** from zone_event (init / `hide_person` need the object index). |
| 1 | Falkner leader + HM table | `scr_seq_falkner_gym_slot1.s` |
| 2 | Hint NPC (zone **131** obj **3**, script **3**, flag **740**) | `scr_seq_falkner_gym_slot2.s` — hidden by flag; leave the object in place |
| 3 | Sprout gate talk (obj 1 script 3) | `scr_seq_falkner_gym_slot3.s` — obj 1 hidden after OnLoad |
| 4 | Upper lift pad (obj 2 script 4) | `scr_seq_falkner_gym_slot4.s` — `violet_gym_elevator` (vanilla slot **4** was empty) |
| 5 | Lower lift (engine scripts **10201** / **10202**) | `scr_seq_falkner_gym_slot5.s` — elevator only (no TM51 / Roost gate) |

**Zone_event 131 (vanilla, not patched):** Falkner **obj 0** (script **2**), guide **obj 3** (script **3**, flag **740**), guide **obj 4** (script **6**, flag **739**). `hide_person 1` in the OnLoad script still needs **obj 1** present on this member.

**New saves:** `openworld_story_skip_flags.inc` sets **739** and **740** so the guide stays hidden on first gym entry.

**Pitfalls:** `hide_person` is opcode **101** (not **102**). Dropping obj 1 without the OnLoad patch crashes on `hide_person`; skipping **`violet_gym_init`** removes the lift. Recon helpers (optional): **`scripts/local/`** — `decode_falkner_gym.py`, `disasm_scr_seq.py`, `scan_violet_gym.py`.

### Next leaders

| Leader | scr_seq | Leader slot | Notes |
|--------|---------|-------------|--------|
| **Whitney** | **886** | **0** (slots 1 and 4 vanilla) | Shipped — cry on the first win; badge, level cap, HM, and TM menu on the post-chase talk. |
| Bugsy | **869** | **1** | Slot **16** keeps Bugsy in the Gym. Viridian Forest member **115** checks the Hive Badge on entry for flag **611** and uses bank **132** for the Leafeon hint. |
| Chuck | **877** | **0** | Shipped — slot **1** on-transition left vanilla. Rocket scene still keys off `VAR_UNK_4134 == 3`. |
| Janine | **809** | **1** | Shipped — [Fuchsia Gym](#fuchsia-gym--janine--gym-tm-choice-pool) |

**Template for “easy” leaders (Falkner / Morty / Pryce / Jasmine pattern):** one leader slot, copy script skeleton, set badge + TM constants, fix **text indices** (blank-line banks vs compact), wire `narcs.mk` + patch py + verify member.

### Blackthorn Gym — Clair (Rising Badge)

**Status (Nov 2026):** Open-world Leader battle verified with **0** prior Johto badges. Clair awards the **Rising Badge** in the Gym and tells the player it admits them to Dragon’s Den. The shrine trial is a separate side quest.

**Design:** [Story-3 Gyms](DESIGN-STORY.md#gyms--access-and-story-policy) — drop 7-badge / Goldenrod Rocket gates and grant the Rising Badge in the Gym.

**Map IDs (retail):** interior `MAP_T30GYM0101` — zone_event member **137** (`137_T30GYM0101.json`), scr_seq member **943** (not **938**, which is a different map). Clair is zone **obj 0**, sprite **359** (`SPRITE_GSLEADER8`), **script 1**. Script IDs are **1-based**: script 1 = slot **0**. Slot **1** (script 2) is the on-transition script (level scripts member **716**) — patching it crashes / hangs on gym entry.

| What | Where |
|------|--------|
| Leader script | scr_seq **943**, slot **0** — `armips/scr_seq/scr_seq_clair_gym_slot13.s` → `build/clair_gym_slot13.bin` (filename legacy: was wrong member/slot) |
| scr_seq patch | `tools/patch_scr_seq_gym_clair.py` — `patch_script_slot(0, …)`; `trainer_battle` **39→35** (fork Leader id **35**) |
| Clair object | zone_event **137** — `tools/patch_zone_event_blackthorn_gym_clair.py` sets **obj 0** → script **1** |
| Text | `data/text/631.txt` — leader **3** pre, **4** post-win, **7** TM flavor, **9** revisit; plaque **11–12**; TM intro **`data/text/854.txt` index 9** |
| Badge grant | `GiveJohtoBadgeOpenWorld` → `RunNewCommand` case **3** in `src/script_new_cmds.c` |
| TM flag | `FLAG_GOT_TM59_FROM_CLAIR` (**218**) — `_already_beaten` still grants TM if badge already owned |
| Build / verify | `narcs.mk` → `2_943`, `2_137`; `scripts/build/verify_clair_gym_patch.py build/a012/2_943` |

**Flow (shipped):** pre-battle (**631** **3**) → Morty-style `trainer_battle` + `check_battle_won` → post-win (**631** **4**) → `GiveJohtoBadgeOpenWorld` + midgame badge var → `SEQ_ME_BADGE` → `gym_badge_hm_reward.inc` (level cap; badge **1** → Flash mart line) → TM choice. Below **8** badges only Dragon Claw is legal, so the menu is skipped. At **8+** the menu is Dragon Claw + Dragon Pulse. Rematch trainer **719**; decline uses index **9**. Loss: **631** **5** then `white_out`.

**Pitfalls:** Do not use **631** file line numbers as script indices (duplicate Yo! lines at **2–3** shift Clair intro to **3**). Vanilla slot **0** ended at msg **5** with no badge (Den trial design). Wrong scr_seq member (**938**) patches a non-playable gym map.

**Dragon’s Den:** `scripts/build/patch_blackthorn_story.py` runs after the Blackthorn ferry script patch because that patch reseeds member **941**. Blackthorn’s map initializer checks the **Rising Badge** and selects the blocking or side-position guard (flags **514/515**). The shrine uses script **112**, event **259**, and text **130**. The quiz retains its original questions. Flag **234** records completion and permits a reward retry if the Bag is full. Flag **1357** tracks the Draco Plate grant.

**Silver’s Den double battle:** Script **111**, event **239**, and text **129**. The Den’s initializer and coordinate trigger use **0x415E** for this encounter. Both paths check the Hall of Fame flag **2404** before allowing the battle. The initializer recognizes the old completed state (**0x40FC = 2**) for existing saves. The Den writes both states after a win. Mt. Moon can still write the old variable without rearming the Den battle. Clair’s photo starts at message **29** after skipping the phone branch.

**Silver’s name:** Open-world mode skips the naming prompt. `CenterHub_LoadMap` writes Silver to the shared rival-name field in `SAVE_MISC_DATA` before loading field events. This applies on existing saves as well as on new games, and keeps the standard name buffers used in dialogue.

### Pewter Gym — Brock + Gym TM choice pool (prototype)

**Status (Nov 2026):** **Verified in-game** — first win (badge, level cap, HM row, badge-gated TM menu, farewell) **and** rematch (offer / decline / battle / TM pick). Brock = first Kanto leader on the shared HM/level-cap flow **and** the [Items-2 § Gym TMs](DESIGN-ITEMS.md#gym-tms) choice-menu template (Misty = second). Template for rolling the TM choice out to the other leaders.

**Map IDs:** `MAP_T03GYM0101` (473) → scr_seq **752**, level scripts **525**, msg bank **462**, zone_event **426**. Brock = zone **obj 1** (sprite 373), **script 1 = slot 0**. Level scripts **525** = `02 04 00 …` → on-transition **script 4 = slot 3**. Open-world mode clears flag **756** on entry so Blue’s badge, phone status and time of day cannot hide Brock.

| What | Where |
|------|--------|
| Leader script | `armips/scr_seq/scr_seq_brock_gym_slot0.s` → `build/brock_gym_slot0.bin` |
| Patch / verify | `tools/patch_scr_seq_gym_brock.py build/a012/2_752` (`patch_script_slot(0, …)`); `scripts/build/verify_falkner_gym_hm_patch.py build/a012/2_752`; both in `narcs.mk`, `.s` listed in `SCR_SEQ_PATCH_ONLY` |
| Text | `data/text/462.txt` — menu labels **10–15** in **unlock order** (0-badge: TM37/39/69, then TM80 @4, TM71 @8, TM26 @12); menu picker values **0–5** in that same order |
| Vanilla facts | trainer **253** (unchanged in fork), `GiveBadge BADGE_BOULDER` + `addvar VAR_UNK_4135` (Kanto badge var) + `settrainerflag` **308** / **685** (gym trainers), `FLAG_GOT_TM80_FROM_BROCK` (**383**) |

**Flow:** pre (**0**) → `trainer_battle 253` → post-win (**1**) → badge + vars → "received Badge" (**2**) → `SEQ_ME_BADGE` → `gym_badge_hm_reward.inc` → `_tm_grant`: prompt (854/12) → `touchscreen_menu_hide` → `menu_init 1,1,0,0,VAR_SPECIAL_RESULT` → six `menu_item_add <local msg>, 255, <n>` → `menu_exec` → `touchscreen_menu_show` → `switch` sets `VAR_SPECIAL_x8004` = TM item → `hasspaceforitem` → `callstd std_give_item_verbose` ("obtained TM##" + fanfare) → `setflag FLAG_GOT_TM80_FROM_BROCK` (now means "took a Brock TM"). Revisit with flag unset → straight to menu (bag-full retry); flag set → msg **5**.

**Rolling the TM choice out to another leader (recipe):**

1. **Find the map's members** from the arm9 map header table (24-byte entries; Blackthorn entry at `base/arm9.bin` `0xf7918` = map 141, so `base = 0xf7918 - 141*24`; fields: scripts, level scripts, msg bank, …, zone_event). Dump the level-scripts member to learn the on-transition script — **never** replace it.
2. **Script IDs are 1-based** (zone_event object script N = scr_seq slot N−1). Check which slot the leader object uses in zone_event before patching.
3. **Menu labels must be in the map's local msg bank** (`menu_init` reads the local bank; extern banks are not supported). Dump the whole bank to `data/text/<bank>.txt` (`tools/msgenc -d -c charmap.txt build/text/7_<bank> …` in Docker), normalize CRLF→LF, **append** labels at the end (never shift existing indices). **Decode and `nl -ba` the bank** — script `npc_msg` / menu indices are **0-based line indices** (line 18 in the dump = index **17**, a common off-by-one when appending after a 16-line vanilla bank).
4. Label format `TM## MoveName` — move names from `sMachineMoves[]` in `src/item.c` (fork may differ from vanilla, e.g. TM05 = Headbutt). Item id = `328 + TM# − 1` (TM01 = 328, TM80 = 407).
5. Copy Brock's `_tm_grant` block; keep **`touchscreen_menu_hide` / `touchscreen_menu_show` around the menu** — without hide the menu never draws and the game soft-locks on the prompt (A does nothing).
6. **`menu_item_add` values are 0–N**, matching the `switch` / `case` labels. An unmatched result falls through to the 0-badge TM.
7. Every Johto and Kanto leader is on this menu. Pryce stays append-only (932).

**Pool data:** [`data/gym_tms/gym_tm_pools.tsv`](../data/gym_tms/gym_tm_pools.tsv) — one row per `(Leader, TM)` with move stats (from `data/Moves.c` / `sMachineMoves`), **Min Badges**, and **Status** (`In game` vs `Proposed`). Hand-edited planning sheet; **not read by the build yet** — when rolling a leader out, copy its Min Badges into that leader's `.s` (`BADGES_TMxx`) and flip Status. If a future generator emits menu labels / gating from it, wire it in `narcs.mk` and keep the TSV as the source of truth.

**Badge gating (shipped for Brock):** `count_badges VAR_SPECIAL_x8000` before `menu_init`; ungated TMs added first, then gated TMs in **ascending** requirement order, each preceded by `compare VAR_SPECIAL_x8000, BADGES_TMxx` / `goto_if_lt _menu_show` (one early exit skips all higher tiers). Menu **values stay fixed per TM** (not display position), so the `switch` table is unchanged. Brock: Sandstorm / Rock Tomb / Rock Polish **0**, Rock Slide **4**, Stone Edge **8**, Earthquake **12** (count includes the badge just won). Every pool needs at least one **0**-badge entry or the menu could be empty.

**Rematch (shipped for Brock):** badge owned + TM flag set → msg **16** offer + `yesno` (0 = yes, 1 = no). No → vanilla msg **5**. Yes → msg **17** → `trainer_battle 720` (vanilla phone-rematch entry, filled by [Battle-5 party generation](#generated-trainer-parties-battle-5) at the **current** Gym Leader cap) → loss `white_out`; win → msg **18** → `clearflag FLAG_GOT_TM80_FROM_BROCK` (so a bag-full reward is retried instead of re-offering a battle) → same `_tm_grant` menu (gated by **current** badges). No badge, HM, level-cap or shop lines on rematch. Every TM grant (first win or rematch) ends with a **per-leader farewell** (msg **19**, personality line inviting a rematch). Script entry checks `FLAG_GOT_TM80_FROM_BROCK` **before** `CheckBadge` (jumps straight to the rematch offer) — added while the badge-test hook bug was live; harmless redundancy now.

**Per-leader text to author when rolling out:** TM labels, rematch offer, rematch accept, rematch win, farewell (4 custom lines + labels). Check `data/Trainers.c` for a vanilla rematch trainer id (same `TRAINERCLASS_LEADER_*`, higher index — e.g. Brock 253 / 720).

**Shipped:** every Johto and Kanto leader uses the choice menu. Generating labels from `src/item.c` is still hand-typed. Menu height with >6 entries is untested (Brock is the largest pool at 6). If only one pool TM is unlocked, skip the menu and give that TM. Menu values are **0–N**, matching the `switch` cases.

### Cerulean Gym — Misty + Gym TM choice pool

**Status (Nov 2026):** shipped in tree — same flow as [Pewter Gym](#pewter-gym--brock--gym-tm-choice-pool-prototype) (HM / level cap, TM menu, rematch). Playtest before calling verified.

**Map IDs:** `MAP_T04GYM0101` (427) → scr_seq **760**, level scripts **533**, msg bank **469**, zone_event **382**. Leader **script 1 = slot 0**. Level scripts **533** → on-transition **script 4 = slot 3** (leave vanilla).

| What | Where |
|------|--------|
| Leader script | `armips/scr_seq/scr_seq_misty_gym_slot0.s` → `build/misty_gym_slot0.bin` |
| Patch / verify | `tools/patch_scr_seq_gym_misty.py build/a012/2_760`; `scripts/build/verify_falkner_gym_hm_patch.py build/a012/2_760`; `narcs.mk` + `SCR_SEQ_PATCH_ONLY` |
| Text | `data/text/469.txt` — indices **0–16** vanilla (Rocket / sign / leader / Machine Part); **17–23** appended (TM labels + rematch + farewell). Prompt **854** index **12** |
| Vanilla facts | trainer **254**, rematch **721**, `GiveBadge BADGE_CASCADE` + `addvar VAR_UNK_4135`, `FLAG_GOT_TM03_FROM_MISTY` (**384**). Vanilla slot **0** had no `settrainerflag` — not added |

**Pool:** Water Pulse / Rain Dance (**0** badges), Brine (**4**). Three-menu entry count (no >6 scroll test).

### Vermilion Gym — Lt. Surge + Gym TM choice pool

**Status (Nov 2026):** shipped in tree — same Brock/Misty flow. Playtest before calling verified.

**Map IDs:** playable interior **`MAP_T06GYM0101` (365)** → scr_seq **778**, level scripts **551**, msg bank **485**, zone_event **322**. `MAP_T08GYM0101` (header **480**) / scr_seq **809** / text **514** is Fuchsia Gym — see [Janine](#fuchsia-gym--janine--gym-tm-choice-pool).

| What | Where |
|------|--------|
| Leader and transition scripts | `armips/scr_seq/scr_seq_surge_gym_slot23.s` → `build/surge_gym_slot23.bin` and `build/surge_gym_slot22.bin` |
| Patch / verify | `tools/patch_scr_seq_gym_surge.py build/a012/2_778`; `verify_falkner_gym_hm_patch.py` |
| Text | `data/text/485.txt` — leader lines **0–5**, puzzle and Gym sign text **6–14**, TM and rematch text **15–23**, hint text **24–47** |
| Vanilla facts | `BADGE_THUNDER`, rematch **722**, `FLAG_GOT_TM34_FROM_LT_SURGE` (**385**) |

**Pool:** Shock Wave / Charge Beam (**0**); Thunder Wave (**2**); Thunder (**8**); Thunderbolt (**10**). Five-entry menu (same pattern as Brock).

The first win opens the fences and removes all six collision objects (**0–5**), setting their shared hide flag (**794**). The vanilla transition makes the objects invisible with `VanishOverworld`, which leaves their collision active. Slot **22** repairs earlier saves that have the Thunder Badge without flag **794**. Write the badge check to `VAR_TEMP_x4000` in the transition script. Writing to `VAR_SPECIAL_RESULT` (**0x800C**) crashed on entry because the transition runs without the dialogue task environment. The vanilla transition behavior and trash-can puzzle remain active before the first win.

### Gym Leader Pokémon hints

- **Reward entry points.** After a first clear or rematch win, call the shared `armips/include/gym_pokemon_hint_menu.inc` routine at `_tm_grant`. A Bag-full retry jumps directly to `_tm_menu` so the player only gets one hint per win. Whitney enters the reward flow at her post-chase badge handoff. Pryce uses the existing append-only extension. Blue skips hints.
- **Scrollable menu.** Use `ListLocalText`, `AddListOption`, and `ShowList`. Set every option’s highlight message to **255**. Using **254** replaced the question with a blank description when the menu opened. Store the list selection in a separate variable from the lookup result. The list command truncates choice values to eight bits, so pass roster indices even for species with IDs above 255.
- **Roster and text.** In `src/script_new_cmds.c`, keep each Leader’s species array in the same order as the consecutive labels in that Gym’s text bank. Use the engine species constants, since the ecology TSV’s index can disagree with its label (Togepi is one example). Preserve blank message slots when adding labels and use the ROM charmap’s apostrophe, as in Farfetch’d.
- **Wild lookup.** The encounter overlay looks up the family in the current save and ranks locations by the lowest ordinary encounter level for that starting city. Check the actual encounter bank’s method rate before suggesting a map, since grouped cave floors can differ. Pass the map ID to `buffer_map_sec_name`. Game Corner and Research Society routes are handled separately from wild lookup. The Society reward and revival dialogue can be present before the corresponding services are implemented.

### Fuchsia Gym — Janine + Gym TM choice pool

**Status (Nov 2026):** shipped in tree. Playtest before calling verified.

**Map IDs:** `MAP_T08GYM0101` (480) → scr_seq **809**, level scripts **582**, msg bank **514**, zone_event **433**. Real Janine is zone **obj 2** (sprite **372**, hide flag **755**), **script 2 = slot 1**. Level scripts **582** = `02 01 00` → on-transition **script 1 = slot 0** (leave vanilla; it shows the real Janine). Disguise trainers stay in other slots.

| What | Where |
|------|--------|
| Leader script | `armips/scr_seq/scr_seq_janine_gym_slot1.s` → `build/janine_gym_slot1.bin` |
| Patch / verify | `tools/patch_scr_seq_gym_janine.py build/a012/2_809`; `verify_falkner_gym_hm_patch.py` |
| Text | `data/text/514.txt` — vanilla **0–18**; appended **19–25** (TM labels in unlock order, rematch, farewell) |
| Vanilla facts | trainer **257**, rematch **724**, `GiveBadge BADGE_SOUL` + `addvar VAR_UNK_4135`, `settrainerflag` **83 / 84 / 136 / 183**, `FLAG_GOT_TM84_FROM_JANINE` (**301**), `setvar VAR_TEMP_x400B, 111` around `trainer_battle` |

**Pool:** Toxic (**0**), Poison Jab (**6**), Sludge Bomb (**8**). If `count_badges` is below **6**, only Toxic is legal, so `_tm_grant` skips the choose prompt and menu and gives TM06. At **6+** the menu is Toxic + Poison Jab; at **8+** Sludge Bomb is added. Same skip applies on a rematch.

### Viridian Gym — Blue + Gym TM choice pool

**Status (Nov 2026):** shipped in tree. Playtest before calling verified.

**Map IDs:** `MAP_T02GYM0101` (496) → scr_seq **743**, level scripts **516**, msg bank **454**, zone_event **448**. Blue is zone **obj 5** (sprite **375**, hide flag **758**), **script 1 = slot 0**. Level scripts **516** = `02 03 00` → on-transition **script 3 = slot 2** (leave the body; `patch_scr_seq_gym_blue.py` only flips `setflag 758` to `clearflag` so he is visible). Slot **3** stays the open-world coord skip.

| What | Where |
|------|--------|
| Leader script | `armips/scr_seq/scr_seq_blue_gym_slot0.s` → `build/blue_gym_slot0.bin` |
| Patch / verify | `tools/patch_scr_seq_gym_blue.py build/a012/2_743` (also OnLoad + coord); `verify_falkner_gym_hm_patch.py` |
| Text | `data/text/454.txt` — vanilla **0–10**; appended **11–19** |
| Vanilla facts | trainer **261**, rematch **727**, `GiveBadge BADGE_EARTH`, `FLAG_GOT_TM92_FROM_BLUE` (**382**). First win still sets trainer flags **681–684** and the vanilla post-win flags |

**Pool:** Swagger (**0**), Safeguard (**2**), Double Team (**4**), Swords Dance (**6**), Trick Room (**8**). Below **2** badges only Swagger is legal, so the menu is skipped. Those five left the department floors and Game Corners; both corners stay at **6** TMs and both TM floors at **5**.

### Celadon Gym — Erika + Gym TM choice pool

**Status (Nov 2026):** shipped in tree. Playtest before calling verified.

**Map IDs:** `MAP_T07GYM0101` (395) → scr_seq **786**, level scripts **559**, msg bank **492**, zone_event **352**. Erika is zone **obj 5** (sprite **371**, hide flag **754**), **script 1 = slot 0**. Level scripts **559** = `02 03 00` → on-transition **script 3 = slot 2** (leave vanilla). Zone **352** is also the Celadon cut-tree member — do not rewrite it.

| What | Where |
|------|--------|
| Leader script | `armips/scr_seq/scr_seq_erika_gym_slot0.s` → `build/erika_gym_slot0.bin` |
| Patch / verify | `tools/patch_scr_seq_gym_erika.py build/a012/2_786`; `verify_falkner_gym_hm_patch.py` |
| Text | `data/text/492.txt` — vanilla **0–6**; appended **7–15** |
| Vanilla facts | trainer **256**, rematch **723**, `GiveBadge BADGE_RAINBOW`, `settrainerflag` **326 / 356 / 336 / 346**, `FLAG_GOT_TM19_FROM_ERIKA` (**292**) |

**Pool:** Bullet Seed (**0**), Grass Knot (**2**), Giga Drain (**4**), Solar Beam (**8**), Energy Ball (**8**). Below **2** badges only Bullet Seed is legal, so the menu is skipped. At **8** both Solar Beam and Energy Ball are added together.

### Saffron Gym — Sabrina + Gym TM choice pool

**Status (Nov 2026):** shipped in tree. Playtest before calling verified.

**Map IDs:** `MAP_T11GYM0101` (410) → scr_seq **829**, level scripts **602**, msg bank **531**, zone_event **366**. Sabrina is zone **obj 5** (sprite **369**, hide flag **753**), **script 1 = slot 0**. Level scripts **602** = `02 05 00` → on-transition **script 5 = slot 4** (leave vanilla).

| What | Where |
|------|--------|
| Leader script | `armips/scr_seq/scr_seq_sabrina_gym_slot0.s` → `build/sabrina_gym_slot0.bin` |
| Patch / verify | `tools/patch_scr_seq_gym_sabrina.py build/a012/2_829`; `verify_falkner_gym_hm_patch.py` |
| Text | `data/text/531.txt` — vanilla **0–9**; appended **10–18** |
| Vanilla facts | trainer **258**, rematch **725**, `GiveBadge BADGE_MARSH`, `setflag` **2456**, `settrainerflag` **230 / 415 / 368 / 369**, `FLAG_GOT_TM48_FROM_SABRINA` (**386**) |

**Pool:** Skill Swap (**0**), Psych Up (**0**), Calm Mind (**4**), Dream Eater (**6**), Psychic (**10**). Two TMs are legal from the first badge, so the menu always opens.

### Cinnabar Gym — Blaine + Gym TM choice pool

**Status (Nov 2026):** shipped in tree. Playtest before calling verified.

**Map IDs:** `MAP_D11R0106` (457) — the burned gym inside the Cinnabar cave, not a `*GYM0101` header. scr_seq **15** (`build/a012/2_015`), level scripts **276**, msg bank **53** (`data/text/053.txt`), zone_event **412**. Blaine is zone **obj 0** (sprite **374**, hide flag **757**), **script 1 = slot 0**. Level scripts **276** reference scripts **9** and **10** (slots **8** and **9**) — keep the puzzle in slot **8**. Slot **9** now clears hide flag **757** on entry so Blaine is always available.

**Cinnabar visit.** Island script **815** uses slot **3** to show Blaine after the Volcano Badge until flag **1345** records a successful Flame Plate gift. Slot **4** offers his photo on repeat interaction until the player leaves. Slot **2** displays the town sign independently of the initializer. The ferry retains slot **5**.

**Seafoam B4F.** Header **275** calls script **3** of member **14** on entry and script **2** on battle resume. The level 50 Articuno requires ten badges. Flag **364** records capture, **1344** records a knockout and **774** controls visibility. After a knockout, entry respects the existing respawn state.

| What | Where |
|------|--------|
| Leader script | `armips/scr_seq/scr_seq_blaine_gym_slot0.s` → `build/blaine_gym_slot0.bin` |
| Patch / verify | `tools/patch_scr_seq_gym_blaine.py build/a012/2_015`; `verify_falkner_gym_hm_patch.py` |
| Text | `data/text/053.txt` — vanilla **0–25**; appended **26–34**. Filename is zero-padded so it overwrites narc member `7_053` |
| Vanilla facts | trainer **259**, rematch **726**, `GiveBadge BADGE_VOLCANO`, `setflag` **613 / 665 / 319 / 320 / 316**, `clearflag` **666**, `FLAG_GOT_TM50_FROM_BLAINE` (**381**) |

**Pool:** Sunny Day (**0**), Will-O-Wisp (**2**), Fire Blast (**8**), Overheat (**8**), Flamethrower (**10**). Below **2** badges only Sunny Day is legal, so the menu is skipped. At **8** both Fire Blast and Overheat are added together.

---

## Full party EXP share (interim)

**Status:** verified in-game.

**Design:** [Battle-4](DESIGN-BATTLES.md#battle-4-experience) — full-party EXP per KO (not split), and the same living party members receive that KO’s EVs, including those at the badge cap. Battle-limit recipients when [Future-8](DESIGN-FUTURE.md#future-8-dynamic-battle-rosters) lands. Fainted bench mons get nothing. No Exp Share item required.

| What | Where |
|------|--------|
| Toggle | `FULL_PARTY_EXP_SHARE` in `include/config.h` (enabled by default) |
| Hook | `Task_DistributeExp_Extend` in `src/battle/battle_script_commands.c` |

**Verified:** bench mons gain EXP (and level) from wild/trainer KOs while only one mon is out in battle.

**EVs:** the same KO pays EVs to every living, non-egg party member, including Pokémon at or above the badge cap. Fainted party members are skipped. Vanilla's per-mon EV `bl` in `Task_DistributeExp` (`0x02245B3A`) is nop'd in `bytereplacement`; `GivePartyEffortValuesForFaint` grants them once per faint or capture-exp task. Macho Brace, Power items, and Pokérus still apply per recipient inside `DistributeEffortValues`.

---

## Trainer level scaling

**Status:** level band and **species** stage adjust verified in-game (Sep 2026) — e.g. authored Alakazam → Abra/Kadabra at low caps; Gym Leader cap enabled. **Moves at scaled level:** fixed ([KB-16](#kb-16--encounter-moves-not-rebuilt-after-specieslevel-change)). Gym trainers use the ordinary level band and the Gym type filters in [Battle-5](DESIGN-BATTLES.md#battle-5-generated-trainer--gym-parties).

**Design:** [Battle-2](DESIGN-BATTLES.md#cap-ladder) — `GetTrainerLevelCap` follows the player ladder through 15 badges. At 16 badges the trainer cap is **75** except for Victory Road Silver (264, 268, 272) and League teams (244–247, 418, 701–705), who use **80**. Lance in Dragon’s Den shares the Champion class but uses **75**. Ordinary trainers: uniform random level in **`[cap−4, cap]`**. Gym Leaders: **every slot at cap exactly**. Trainers never exceed **80** (Champion uncap does not apply to NPCs). Generated parties / dynamic battles: [Battle-5](DESIGN-BATTLES.md#battle-5-generated-trainer--gym-parties), [Future-8](DESIGN-FUTURE.md#future-8-dynamic-battle-rosters).

| Feature | Toggle | Where |
|---------|--------|--------|
| Rescale levels | `TRAINER_LEVEL_SCALING` | `MakeTrainerPokemonParty()` in `src/field/enemy_party.c` — `CountPlayerBadges()`, `PickTrainerLevelInBand()` |
| Level-up moves | `TRAINER_LEVEL_APPROPRIATE_MOVES` | Same — skips NARC move sets when set; **`ClearMonMoves`** then **`InitBoxMonMoveset()`** after stage adjust ([KB-16](#kb-16--encounter-moves-not-rebuilt-after-specieslevel-change)) |
| Stage adjust | `TRAINER_SPECIES_STAGE_ADJUST` | Same — `AdjustEncounterSpeciesForLevel()` in `include/encounter_species_stage.h` (requires level scaling): walk **prevos** (level-up + synthetic), then **forward** to the stage for scaled level. Tables: `gen_level_up_evo_tables.py` + `gen_synthetic_evo_edges.py`; `patch_level_up_evo_addrs.py` patches overlay 129 (shared with [wild stage adjust](#runtime-pipeline)). Docker/Linux check: `python3 scripts/dev/verify_encounter_stage.py` (compiles actual shared C) |
| Stronger trainer cap | `STRONGER_TRAINER_CAP_LEVEL` | `IsStrongerTrainer()` covers all 16 Gym Leaders, Elder Li, the Elite Four, Champion, Kimono Girls, Silver, Eusine, and Kiyo. Requires level scaling. |

**Dependencies:** moves and stage adjust require `TRAINER_LEVEL_SCALING`; Gym Leader cap requires level scaling.

---

## Generated trainer parties (Battle-5)

**Phase 1:** `TRAINER_RANDOM_SPECIES` in `include/config.h` enables generated species in `MakeTrainerPokemonParty()` for ordinary opposing trainer parties, including Gym Leaders and rematches. Link, Frontier, tutorial, ally, and custom parties with additional scripted fields use the authored path. The generator uses the current badge level rules and level-up moves for the rolled species.

**Eligibility:** Use the [Wilds-5 dex scope](DESIGN-WILDS.md#wilds-5-pokémon-generations--content-scope), excluding Legendary and Mythical Pokémon (including Phione), Unown, and temporarily Smeargle. Shedinja, Ditto, Wynaut, and Wobbuffet are eligible. `IsTrainerBannedSpecies` in `include/trainer_species.h` holds the permanent exclusions, shared with the living trainers’ followers. Check eligibility before and after applying the shared level-based evolution rules. Each slot skips final species already selected for that trainer, including when several starting species resolve to the same final stage. The species rolls are seeded from the save's trainer ID, opponent trainer ID, and badge count. The battle builder restores the incoming RNG seed on exit.

**Phase 2:** Generated parties use the badge count at battle start: 3 / 4 / 5 / 6 slots at 0 / 1 / 2 / 3+ badges. With two opposing trainers, each gets half that count rounded up (2 / 2 / 3 / 3). A single trainer in a double battle gets the full count. Every generated slot rolls random IVs and starts with no held item. Authored parties retain their own party sizes, IVs, and held items.

**Phase 3:** Gym membership takes precedence over the trainer's ordinary class. Gym Leaders and Leader rematches resolve by class. Gym subordinates resolve by trainer ID from the built zone events and local battle scripts. Match either type on the eligible Pokémon after stage adjustment. Multi-type filters have no slot quotas. When the type pool has no unused species at the rolled level and evolution seed, fall back to the unrestricted eligible pool for an unused species.

**Gym subordinate IDs:** Falkner 29, 50 · Bugsy 10, 67–69 · Whitney 5, 22, 70, 71 · Morty 46, 89, 493, 494 · Chuck 156, 157, 159, 251 · Pryce 480–484 · Clair 110–112, 117, 119 · Brock 308, 685 · Misty 297, 298, 676–678 · Lt. Surge 232, 337, 396 · Erika 326, 336, 346, 356 · Janine 83, 84, 136, 183 · Sabrina 230, 368, 369, 415 · Blaine 689–694 · Blue 681–684. Jasmine has no subordinate battles.

**Class filters:** `GetTrainerTypeMask()` in `src/field/enemy_party.c` holds the mapping. Unmapped classes and Blue use All. Juggler accepts Psychic and the Voltorb line outside Gym overrides. Blackthorn Gym trainers and Dragon’s Den trainers **500–502** share Clair’s Dragon filter and [family exceptions](DESIGN-DATA.md#clair-and-lance-roster-filters). Champion Lance uses the Dragon filter with his own family exceptions.

**Phase 4:** Family exceptions expand the eligible pool for the named opponent and their rematches. They use the ordinary level-based stage selector, and Gym subordinates inherit only the Gym type filter. Brock allows Vulpix, Jasmine allows Mareep, Misty allows Togepi, Blaine allows Rhyhorn, Pryce allows Seel, and Sabrina allows Venonat. Karen allows Oddish (including Bellossom) and Gastly, Koga allows Pineco, and Bruno allows Onix. Juggler's Voltorb exception uses the same family check. Misty can roll Togepi itself at low levels even though ordinary trainer stage adjustment skips babies.

**Phase 5:** Kimono Girls roll exclusively from Eevee and all eight of its evolutions at any level, without duplicates. Their party size and levels still follow the ordinary badge rules. Other curated class pools are deferred.

### Rollout

1. Generate random eligible species for opponent parties across the game.
2. Scale party size to 3, 4, 5, and 6 Pokémon at 0, 1, 2, and 3+ badges, respectively.
3. Add simple trainer and Gym type filters, with an unrestricted option. Check the type of the final level-adjusted species.
4. Add Gym Leader exceptions, such as Misty's Togepi line.
5. Curate species lists for trainer classes that need more than a type filter.
6. Curate moves and give each trainer a TM pool. Build legal movesets from the Pokémon's level-up learnset and compatible TMs.
7. Improve movesets using STAB, coverage, and physical or special stat fit.
8. Add badge-scaled EVs, IVs, natures, and held-item selection.

### Phase 6 move blacklist

Open the [Trainer Move Catalog](../scripts/dev/trainer_move_catalog.html) and select **Review status moves** to see the current candidates for tiering.

Exclude these moves from generated trainer movesets, including level-up candidates and machine or tutor candidates. Keep species learnsets as they are. Sketch is excluded from ordinary generated sets. The separate Smeargle moveset remains a future task.

- After You, Follow Me, Helping Hand, Rage Powder, Quash, Wide Guard, Heal Pulse, Teleport, Splash, Sketch, Grudge, Spite, Embargo, Sweet Scent, Roar, Whirlwind, Block, Mean Look, Perish Song, Healing Wish, Lunar Dance, Memento, Parting Shot, Recycle, Switcheroo, Trick, Snatch, Magic Coat, Imprison, Quick Guard, Guard Split, Power Split, Guard Swap, Power Swap, Psych Up, Mimic, Kinesis, Laser Focus, Mist, Misty Terrain.
- One-hit KO moves — Fissure, Guillotine, Horn Drill, and Sheer Cold.
- Belch, Dream Eater, Snore, and Sleep Talk are blacklisted in the normal candidate pool. TM82 can roll in trainer inventories. Sleep Talk is deferred until the synergy pass.

### Phase 6 status move tiers

- **S tier** — Belly Drum, Cotton Guard, Dragon Dance, Glare, Leech Seed, Milk Drink, Minimize, Nasty Plot, Quiver Dance, Recover, Roost, Shell Smash, Slack Off, Soft-Boiled, Spore, Strength Sap, Spiky Shield, Swords Dance, Tail Glow.
- **S-tier utility attacks** — Nuzzle (Paralysis), Fake Out (no shared group), and Stone Axe (Entry hazards). Treat these as status picks during moveset selection. These can also compete for the first slot using their damage scores.
- **Self-KO status picks** — Explosion (A tier) and Self-Destruct (B tier) share a group and have zero damage score.
- **A tier** — Acid Armor, Agility, Amnesia, Autotomize, Bulk Up, Calm Mind, Charm, Coil, Confuse Ray, Cosmic Power, Curse, Detect, Disable, Double Team, Eerie Impulse, Encore, Fake Tears, Feather Dance, Hone Claws, Iron Defense, Light Screen, Lovely Kiss, Moonlight, Morning Sun, Reflect, Rock Polish, Sleep Powder, Stun Spore, Synthesis, Take Heart, Taunt, Thunder Wave, Toxic, Will-O-Wisp, Wish, Yawn.
- **B tier** — Aqua Ring, Aromatherapy, Aurora Veil, Baby-Doll Eyes, Baton Pass, Captivate, Cotton Spore, Defend Order, Defog, Destiny Bond, Electric Terrain, Endure, Focus Energy, Gastro Acid, Grassy Terrain, Gravity, Hail, Haze, Heal Bell, Hypnosis, Ingrain, Life Dew, Magnet Rise, Metal Sound, Noble Roar, Poison Gas, Poison Powder, Protect, Rain Dance, Rest, Safeguard, Sandstorm, Scary Face, Screech, Snowscape, Spikes, Stealth Rock, Sticky Web, Stockpile, String Shot, Substitute, Sunny Day, Sweet Kiss, Tailwind, Teeter Dance, Tickle, Torment, Toxic Spikes, Toxic Thread, Trick Room, Venom Drench, Work Up.
- **C tier** — Acupressure, Attract, Charge, Conversion, Conversion 2, Copycat, Dark Void, Defense Curl, Entrainment, Flash, Flatter, Growth, Growl, Harden, Heart Swap, Howl, Leer, Lock-On, Metronome, Mind Reader, Pain Split, Play Nice, Power Trick, Psycho Shift, Role Play, Sand Attack, Simple Beam, Sing, Skill Swap, Smokescreen, Soak, Supersonic, Swagger, Swallow, Tail Whip, Tearful Look, Transform, Withdraw, Worry Seed.

### Phase 6 moveset test tool

If the generator selects zero moves, the Pokémon gets up to four moves from its level-up learnset at its current level, including moves normally banned from generated sets. This fallback spends no TMs. The tester marks these picks as **Level-up fallback**.

**First pass:** `src/field/trainer_moves.c` rebuilds generated opponent sets from level-up moves, badge-unlocked HMs, and five TM rolls per badge. It spends TM copies from the ace backward, uses one attacking move per type and one status move per assigned group, and chooses later slot categories randomly. All generated opponents use the same TM roll rules. Untiered status moves are skipped. Gym reward and shop gates are mirrored in the trainer TM unlock table.

**Offline tester:** [Trainer Moveset Tester](../scripts/dev/trainer_moveset_viewer.html) embeds the ROM’s moveset, EV, IV upgrade, and held-item rules compiled to WebAssembly, along with the packed move, level-up, and machine compatibility data from the build. It runs ten trials by default on one sample or a manually entered party, with a shared starting TM inventory and a different seed for each trial. Each build shows its held item, per-stat EVs, and IVs before and after upgrades. Select Gym Leader to apply the leader EV and IV budgets. Inputs are final base-form species and levels, and random samples use tester seeds. Rebuild the snapshot with `scripts/dev/build_trainer_moveset_viewer.py` after changing the rules or packed tables.

By default, pick a random badge count and eligible Pokémon, derive a trainer level from that badge tier, and roll one TM inventory. Print the case seed, badge count, species, form, level, typing, unlocked HMs, and TM inventory with copy counts. Print the full legal move pool with each move's sources, damage score or status tier, and status groups. Run selection ten times on that fixed case with different selection seeds, restoring the starting TM inventory each time. Show each resulting set, why each move was chosen, and which TM copies it consumed.

Support replay by seed, overrides for badge count, species, level, and TM inventory, and a batch mode that checks many randomly sampled cases. Include a full-party mode to exercise TM depletion and ace priority across multiple Pokémon. Assert that generated moves have legal sources, TM copies are never overspent, each attacking type and status group appears at most once, and the first move is damaging when a legal attack is available. Print the seed and complete input on failure so an unusual case can be replayed on its own.

**Trainer EVs:** Generated opponents get 51 EVs per badge at battle start, or 102 per badge for Gym Leaders. Cap at 510 and distribute across all six stats, with at most one EV difference. Apply before recalculating stats.

**Trainer IVs:** Generated Pokémon keep their six natural IV rolls. After move selection, ordinary trainers get one upgrade at badge 8 and one more per badge through 16. Gym Leaders get two plus badge count, capped at 18. Upgrade the lowest remaining imperfect IV on the team to 31 each time, breaking ties with the existing trainer RNG. Apply before the final stat recalculation. The upgrades require no held item.

**Trainer held items:** `src/field/trainer_items.c` rolls one eligible item per generated Pokémon after moves and IV upgrades. Use battle-start badge count and the trainer RNG. Type boosters look at the generated attacks, resist berries use the shared battle type chart, and species gear checks the holder's species. Authored parties do not use this selector.

See [Future-7](DESIGN-FUTURE.md#future-7-trainer-party-improvements) for the trainer party backlog.

---

## Player badge level cap & Rare Candies

**Design:** [Battle-2](DESIGN-BATTLES.md#rare-candies) — EXP stops at badge cap; **Rare Candies may exceed the cap**.

**Day Care IV training:** `src/daycare_training.c` reuses the high three bytes of each native deposit’s step word for a marker, elapsed seconds, and IVs gained. Native deposit, withdrawal, and slot compaction handle the word with the Pokémon. The trainer uses the clock phase before applying the rest offset and continues while the field loop runs a child application, including battles. Time spent in Day Care worker scripts pauses progress so a withdrawal quote stays stable. Standard script member **265** handles worker dialogue. The native Day-Care Man call trigger **5** now announces IV completion using bank **661**, entries **12–13**.

**Day Care breeding:** `src/daycare_breeding.c` calls the native PID and egg builders when production succeeds, copies the boxed egg into a five-entry queue in `SAVE_MISC_DATA`, and restores the party hatch-cycle counter after calling the native builder. Step-based production is bypassed while party egg hatching still uses steps. The indoor worker’s state ignores the egg queue so deposits and withdrawals remain available. The outdoor worker uses native accept/decline dialogue and consumes the oldest egg after a successful pickup or explicit decline. The expanded Misc record changes the save layout.

**Save migration:** Run `python scripts/dev/migrate_daycare_save.py old.dsv converted.dsv` to convert the pre-breeding Wandering Heart layout to the egg-queue layout. Use matching `.sav` or `.dsv` extensions. The tool checks both save banks, preserves the gameplay and PC data, and creates a separate file with an empty egg queue.

| Piece | Where |
|-------|--------|
| `GetLevelCap()` | `src/pokemon.c` — `GetPlayerLevelCapForBadges(PlayerProfile_CountBadges(...))`; **100** when `PlayerProfile.gameClear` |
| Trainer cap helper | `include/player_level_cap.h` (inline; shared with `enemy_party.c`) |
| `IMPLEMENT_LEVEL_CAP` / `UNCAP_CANDIES_FROM_LEVEL_CAP` | `include/config.h` (on) |
| `ALLOW_LEVEL_CAP_EVOLVE` | Optional — Rare Candy at cap runs level-up evolution check (off by default) |
| EXP / candy hooks | `ImplementLevelCap_hook` (battle EXP), `Pokemon_TryLevelUp` @ ARM9 (level-up + **EXP clamp at cap** — empty bar), `CanUseItemOnMonInParty`; `CapRareCandies` only when UNCAP off |
| Day Care | IV training replaces level gain. The withdrawal hook at `0x0206BFC4` still branches through **r3** to preserve the DaycareMon pointer in r1. The level readout at `0x0206C0A0` uses the deposited Pokémon’s actual EXP. |
| Wild catch above cap | `ShouldPreventMonCapture` / `PrintBallBlockedMessage` in `other_battle_calculators.c` — deflect + “too strong” msg when wild level **>** `GetLevelCap()` ([Battle-2 § Wild catches](DESIGN-BATTLES.md#wild-catches-above-the-player-cap)) |

---

## Paid ferry / local bypass NPCs (reusable recipe)

**Status:** Route 42 reference implementation **verified in-game** (Aug 2026).

**Use when:** geography blocks travel (water without Surf, long mandatory gaps) and you want a **diegetic paid bypass** instead of a bridge edit or global fast travel. Same toolchain as badge gates, but adds **object NPCs** + **append scr_seq slots** instead of coord triggers.

**Do not use for:** story roadblocks (prefer removing them) or map-wide walkability (that is `land_data`, not scripts).

**IDs:** [Field map IDs](#field-map-ids-dont-mix-them-up) — Route 42: header **44**, scr_seq **252**, zone_event **041**, msg **399**.

**Facing constants (object `facingDirection`):** pret `DIR_NORTH=0`, `DIR_SOUTH=1`, `DIR_WEST=2`, `DIR_EAST=3` (`global_fieldmap.h`).

**scriptId on objects/bg events = scr_seq slot index + 1** (slot `_006` → scriptId **7**).

### Recipe for a new ferry pair (copy Route 42)

1. **Recon in-game / DSPRE** — note world `(x, z)` for each shore NPC, landing tile after warp, and nearby sign/bg-event tiles (avoid placing NPC on same tile as a sign).

2. **scr_seq script** — one `.s` per crossing, e.g. `armips/scr_seq/scr_seq_<map>_ferry_west.s`:
   - Output blob: `build/<name>.bin` via `.create "build/....bin", 0` … `.close`
   - Flow: `play_se`, `lockall`, `faceplayer`, offer text (`npc_msg`), `yesno VAR_SPECIAL_RESULT`
   - **HGSS yes/no:** `0` = Yes, `1` = No → `compare VAR_SPECIAL_RESULT, 1` / `goto_if_eq` decline branch
   - `hasenoughmoneyimmediate` / `submoneyimmediate` for fee
   - `fade_screen` → `warp MAP_<X>, WARP_DOOR, <x>, <z>, DIR_*` → fade in → `releaseall` / `end`
   - **Warp facing:** the fifth `warp` argument sets **player facing after landing** (`DIR_NORTH=0`, `DIR_SOUTH=1`, `DIR_WEST=2`, `DIR_EAST=3`). Object `facingDirection` in zone_event only affects the NPC sprite until `faceplayer` runs.
   - **Landing tile:** must be **walkable land** — do not warp onto water or a static Lapras object tile (player can soft-lock). Place landing beside the shore NPC; test both directions in-game.
   - Decline / no-money branches: message + `wait_button_or_walk_away` + `closemsg`

3. **Text** — append lines to the map’s msg bank (`data/text/<bank>.txt`). Reuse indices across ferries on the same map if dialogue is identical. Use curly apostrophe **`’`** (U+2019), not ASCII `'`.

4. **scr_seq patch tool** — copy/adapt `tools/patch_scr_seq_r42_ferry.py`:
   - Set `MEMBER_INDEX`, `PATCH_SOURCES`, `VANILLA_SCRIPT_COUNT`, slot numbers (`WEST_SLOT`, …)
   - **Always rebuild from vanilla** via `extract_scripts()` + `build_scr_seq()` — never insert bytes into the offset table (that corrupts existing sign/story scripts; see **Gotchas** below)
   - Hook in `narcs.mk` after scr_seq extract: `$(PYTHON) tools/patch_scr_seq_<map>_ferry.py $(SCR_SEQ_DIR)/2_<NNN>`

5. **zone_event patch tool** — copy/adapt `tools/patch_zone_event_r42_ferry.py`:
   - Pack `OBJECT_EVENT` (32 bytes): sprite, `movement 15` (stand), `type 0` (NPC), `scriptId`, facing, `x`, `z`
   - Use **unused object ids** above vanilla max; patcher should strip `id >= <first_ferry_id>` before re-adding (idempotent rebuild)
   - Hook in `narcs.mk` after zone_event extract: `$(PYTHON) tools/patch_zone_event_<map>_ferry.py $(ZONE_EVENT_DIR)/2_<NNN>`

6. **Header defs** — extend `data/zone_event/events/event_<MAP>.h` with new `_EV_scr_seq_*` slot `#define`s and `obj_*` ids.

7. **Build & test** — Docker `make -j1` (avoid `make clean` on Windows bind mounts). Close emulator, load fresh `test.nds`. Test: talk to NPC both sides, yes/no, no-money, warp landing visible and walkable, vanilla signs still readable.

### Route 42 reference (verified)

**Goal:** cross both Route 42 water gaps without Surf — one fisherman per outer shore, full crossing per trip.

| File | Role |
|------|------|
| `armips/scr_seq/scr_seq_r42_ferry_west.s` | Slot **6** (scriptId **7**) → warp to `(504, 173)` |
| `armips/scr_seq/scr_seq_r42_ferry_east.s` | Slot **7** (scriptId **8**) → warp to `(427, 178)` |
| `tools/patch_scr_seq_r42_ferry.py` | Rebuild member **252** from vanilla + 2 scripts |
| `tools/patch_zone_event_r42_ferry.py` | Objects **13** / **14** at `(429,177)` / `(502,172)` |
| `data/text/399.txt` | Ferry lines **10–13** |
| `data/zone_event/events/event_R42.h` | Ferry slot + object id defs |

**Fee:** $200. **Sprite:** fishing NPC (`347`).

### Route 40 / Cianwood reference (verified)

**Goal:** cross Route 40 ↔ Cianwood without Surf — one fisherman per shore, full crossing per trip. Route 40 Surf gate middleman removed (`tools/patch_zone_event_w40_surf_gate.py`).

| Shore | Map header | zone_event | scr_seq | Text bank | Ferry NPC | Lapras (static `1023`) | Landing after warp | Post-warp facing |
|-------|------------|------------|---------|-----------|-----------|------------------------|--------------------|------------------|
| Route 40 (Olivine side) | `MAP_W40` **94** | **091** | **962** slot **10** (scriptId **11**) | **744** msgs **13–16** | obj **7** `(248, 277)` | obj **8** `(248, 278)` | Cianwood `(190, 360)` | `DIR_WEST` (face left / toward town) |
| Cianwood (east shore) | `MAP_T24` **75** | **072** | **875** slot **16** (scriptId **17**) | **572** msgs **22–25** | obj **12** `(191, 360)` | obj **13** `(192, 360)` | Route 40 `(249, 277)` | `DIR_NORTH` |

| File | Role |
|------|------|
| `armips/scr_seq/scr_seq_w40_ferry_cianwood.s` | Route 40 → Cianwood warp |
| `armips/scr_seq/scr_seq_t24_ferry_route40.s` | Cianwood → Route 40 warp |
| `tools/patch_scr_seq_w40_ferry.py` / `tools/patch_scr_seq_t24_ferry.py` | Append ferry scripts to members **962** / **875** |
| `tools/patch_zone_event_w40_ferry.py` / `tools/patch_zone_event_t24_ferry.py` | Shore NPCs + Lapras |
| `data/text/744.txt` / `data/text/572.txt` | Offer / accept / decline / no-money lines (destination + **$200** in offer; no Lapras mention in dialogue) |

**Fee:** $200. **Sprite:** fishing NPC (`347`).

**Gotcha:** Cianwood text indices are **22–25** (0-based line numbers in `572.txt` after appended ferry lines) — off-by-one here showed “All aboard!” as the offer instead of the fare prompt.

### Route 31 / Route 45 Dark Cave reference

**Goal:** bypass Dark Cave on foot between Violet-side Route 31 and Blackthorn-side Route 45 — one hiker per outdoor cave mouth, full crossing per trip.

| Shore | Map header | zone_event | scr_seq | Text bank | Hiker NPC | Landing after warp | Post-warp facing |
|-------|------------|------------|---------|-----------|-----------|--------------------|------------------|
| Route 31 (Violet side) | `MAP_R31` **35** | **032** | **230** slot **6** (scriptId **7**) | **378** msgs **16–19** | obj **9** `(566, 270)` + Quagsire **10** `(567, 270)` | Route 45 `(650, 199)` | `DIR_SOUTH` |
| Route 45 (Blackthorn side) | `MAP_R45` **47** | **044** | **258** slot **5** (scriptId **6**) | **405** msgs **3–6** | obj **15** `(649, 199)` + Quagsire **16** `(648, 199)` | Route 31 `(565, 270)` | `DIR_SOUTH` |

| File | Role |
|------|------|
| `armips/scr_seq/scr_seq_r31_ferry_r45.s` | Route 31 → Route 45 warp |
| `armips/scr_seq/scr_seq_r45_ferry_r31.s` | Route 45 → Route 31 warp |
| `tools/patch_scr_seq_r31_ferry.py` / `tools/patch_scr_seq_r45_ferry.py` | Append ferry scripts to members **230** / **258** |
| `tools/patch_zone_event_r31_ferry.py` / `tools/patch_zone_event_r45_ferry.py` | Shore hiker NPCs |
| `data/text/378.txt` / `data/text/405.txt` | Offer / accept / decline / no-money lines |

**Fee:** $200. **Sprite:** hiker `SPRITE_MOUNT_2` (**333**).

**Companion Pokémon.** Lapras **1023** and Quagsire **1050** use static NPC graphics tags. Vanilla Quagsire tag **626** crashed as a zone event and has no entry in the expanded graphics table. The current base-form tag is `MON_OVERWORLD_TAG_START + species` (**2695** for Quagsire), which resolves to the same file and callback parameters as **1050**. Route 29 rolls a base species from the Wandering Dex when each companion object is created and assigns the expanded tag before graphics initialization. Keep the player's special follower object independent.

**Gotcha:** Route 31 msg indices are **16–19** in `378.txt` (append after vanilla line 17 / index 16).

### Route 46 → Route 45 (one-way mountain lift) reference

**Goal:** one-way paid bypass from lower Route 46 up to north Route 45 near Blackthorn — hiker + Rhydon at the south end of Route 46 only.

| Shore | Map header | zone_event | scr_seq | Text bank | Hiker NPC | Landing after warp | Post-warp facing |
|-------|------------|------------|---------|-----------|-----------|--------------------|------------------|
| Route 46 (departure) | `MAP_R46` **48** | **045** | **259** slot **3** (scriptId **4**) | **406** msgs **4–7** | obj **7** `(627, 366)` + Rhydon **8** `(626, 366)` | Route 45 `(663, 199)` | `DIR_NORTH` |

| File | Role |
|------|------|
| `armips/scr_seq/scr_seq_r46_ferry_r45.s` | Route 46 → Route 45 warp |
| `tools/patch_scr_seq_r46_ferry.py` | Append ferry script to member **259** |
| `tools/patch_zone_event_r46_ferry.py` | Shore hiker + Rhydon NPCs |
| `data/text/406.txt` | Offer / accept / decline / no-money lines |

**Fee:** $200. **Sprites:** hiker **333** (`SPRITE_MOUNT_2`); Rhydon **1020** (vanilla static slot in `overworld_table.c`).

### Blackthorn / Route 44 (Ice Path bypass) reference

**Goal:** paid outdoor warp between Blackthorn City and Route 44 — bypasses walking through Ice Path without editing any Ice Path maps.

| Shore | Map header | zone_event | scr_seq | Text bank | Hiker NPC | Landing after warp | Post-warp facing |
|-------|------------|------------|---------|-----------|-----------|--------------------|------------------|
| Blackthorn City | `MAP_T30` **89** | **086** | **941** slot **17** (scriptId **18**) | **629** msgs **15–18** | obj **10** `(692, 166)` + Piloswine **11** `(693, 166)` | Route 44 `(626, 171)` | `DIR_SOUTH` |
| Route 44 (bridge) | `MAP_R44` **46** | **043** | **257** slot **4** (scriptId **5**) | **404** msgs **7–10** | obj **16** `(627, 170)` + Piloswine **17** `(626, 170)` | Blackthorn `(691, 166)` | `DIR_SOUTH` |

| File | Role |
|------|------|
| `armips/scr_seq/scr_seq_t30_ferry_r44.s` | Blackthorn → Route 44 warp |
| `armips/scr_seq/scr_seq_r44_ferry_t30.s` | Route 44 → Blackthorn warp |
| `tools/patch_scr_seq_t30_ferry.py` / `tools/patch_scr_seq_r44_rod_guru.py` | Append ferry to **941** / rebuild **257** (rod guru + ferry) |
| `tools/patch_zone_event_t30_ferry.py` / `tools/patch_zone_event_r44_ferry.py` | Shore hiker + Piloswine NPCs |
| `data/text/629.txt` / `data/text/404.txt` | Offer / accept / decline / no-money lines |

**Fee:** $200. **Sprites:** hiker **333**; Piloswine **1051** (registered in `overworld_table.c` like Quagsire **1050**).

**ID gotchas:** map header **89** ≠ zone_event **086** (Olivine-class). Walkable Route 44 is zone_event **043**, not pret **`046_R44`** (Ice Path junction chunk). Rod guru stays obj **15** on **043**; ferry uses **16–17**.

### Kanto coastal ferry mesh reference

**Goal:** four paid water-route stops linked by a **3-choice destination menu** (`ListLocalText` / `AddListOption` / `ShowList`, same UI as Mom’s starter/city pick). Flow: offer → yes/no → $200 → “Where to?” → warp. **Not** a simple pairwise yes/no ferry.

| Stop | Map header | zone_event | scr_seq | msg bank | Fisherman + Lapras | scriptId |
|------|------------|------------|---------|----------|-------------------|----------|
| Pallet Town south shore | `MAP_T01` **49** | **046** | **735** slot **8** | **446** msgs **6–13** | obj **3–4** `(1036, 375)` / `(1036, 376)` | **9** |
| Cinnabar Island beach | `MAP_CINNABAR_ISLAND` **57** | **054** | **815** slot **5** | **519** msgs **22–30** | obj **3–4** `(1030, 503)` / `(1030, 504)` | **6** |
| Seafoam cave mouth | `MAP_W20` **92** | **089** | **960** slot **2** | **742** msgs **2–9** | obj **12–13** `(1125, 504)` / `(1124, 504)` | **3** |
| Route 19 (Fuchsia) | `MAP_W19` **91** | **088** | **958** slot **6** | **740** msgs **6–13** | obj **18–19** `(1203, 469)` / `(1203, 470)` | **7** |

**Landing tiles** (shared constants in `armips/scr_seq/kanto_waters_landings.s`):

| Destination | Warp map | Landing `(x, z)` | Facing |
|-------------|----------|------------------|--------|
| Pallet Town | `MAP_T01` **49** | `(1037, 375)` | north |
| Cinnabar Island | `MAP_T09` **57** | `(1031, 503)` | south |
| Seafoam cave mouth | `MAP_W20` **92** | `(1126, 504)` | north |
| Route 19 (Fuchsia) | `MAP_W19` **91** | `(1204, 469)` | north |

| File | Role |
|------|------|
| `armips/scr_seq/kanto_waters_landings.s` | Shared warp targets, fee, map constants |
| `armips/scr_seq/scr_seq_t01_kanto_ferry_pallet.s` | Pallet script (→ Cinnabar / Seafoam / Fuchsia) |
| `armips/scr_seq/scr_seq_t09_kanto_ferry_cinnabar.s` | Cinnabar script (→ Pallet / Seafoam / Fuchsia) |
| `armips/scr_seq/scr_seq_w19_kanto_ferry.s` | Route 19 script (→ Pallet / Cinnabar / Seafoam) |
| `armips/scr_seq/scr_seq_w20_kanto_ferry.s` | Route 20 script (→ Pallet / Cinnabar / Fuchsia) |
| `tools/patch_scr_seq_kanto_waters_ferry.py` | Append scripts to members **735**, **815**, **958**, **960** (+ legacy **961**) |
| `tools/patch_zone_event_kanto_waters_ferry.py` | Shore fishermen + Lapras on **046**, **054**, **088**, **089** |
| `data/text/446.txt` / `519.txt` / `740.txt` / `742.txt` | Ferry dialogue + destination labels |

**Fee:** $200. **Sprites:** fisherman **347**; Lapras static OW **1023** (registered in `overworld_table.c`).

**Menu labels:** Pallet Town, Cinnabar Island, Seafoam Island, Fuchsia City (no “Near …” prefix).

**Gotchas:**

- **Map header ID ≠ scr_seq / msg index** — Cinnabar uses zone_event **054** but scr_seq **815** and msg **519** (pret `map_headers.h` row for `MAP_CINNABAR_ISLAND`). Do **not** patch scr_seq member **054** or msg **741** for the beach fisherman.
- **Blaine shares zone_event 054** — vanilla Blaine (obj **1**, spr **374**) uses scriptId **5** (scr_seq **815** slot **4**, msg **519** line **10**). Ferry fisherman must use scriptId **6** (appended slot **5**). Wrong scriptId shows Blaine post-gym dialogue.
- **Pallet visible shore** — matrix water chunk **090** / scr_seq **961** is **not** used; ferry NPC lives on land member **046** so the fisherman is visible from town.
- **Route 21 water NPCs removed** — zone_event **090** no longer hosts ferry objects; scr_seq **961** append is harmless dead code unless a water-side NPC returns.
- **Seafoam stop** on walkable **089** near east cave warp `(1127, 501)`.
- **Text bank indexing:** `msgenc` treats every line as an index — split merged strings (Route 19 “All aboard!\nWhere to?” bug) before wiring `npc_msg` indices.

**Route 19 access (Mom intro):** `FLAG_UNLOCKED_WEST_KANTO` alone only affects Route 22 gate dialogue; clearing Fuchsia’s south shore also sets Blaine-equivalent flags in Mom intro: `FLAG_UNK_265`, `FLAG_HIDE_ROUTE_19_WORKMEN_*`, and `FLAG_MAPTEMP_010`–`014` (hide STOP signs, workmen, and rock-smash boulders).

**Route 36 Sudowoodo (Mom intro):** `FLAG_HIDE_ROUTE_36_SUDOWOODO` (**450**) in the same block (see [Remove Sudowoodo block](#remove-sudowoodo-block-route-36--verified)).

**Vanilla cleanup (Mom intro):** with `OPENWORLD_STORY_SKIP_AND_STARTING_ITEMS`, `armips/include/openworld_story_skip_flags.inc` sets early-route hide flags, rival/Elm skips, Azalea + Mahogany rocket flags, and **`FLAG_BOAT_ARRIVED` (235)** + **`FLAG_UNK_0F2` (242)** / pret S.S. Ticket from Elm for SS Aqua repeat-travel (ticket item already granted). Pier/gangplank scr_seq patches: [§ SS Aqua](#ss-aqua-olivine--vermilion). Mahogany Rocket **story flags** are not duplicated on map load when the define is on — `tools/patch_scr_seq_t28_rocket.py` removes the old Mahogany frame trigger. **Kanto Fly map** uses `SavePokegear.mapUnlockLevel`, not `gameClear` — see [Fly map](#fly-map--kanto-destinations).

### SS Aqua (Olivine ↔ Vermilion)

**Design:** [World-1 § SS Aqua](DESIGN-WORLD.md#ss-aqua-olivine--vermilion). **Mom intro** (`openworld_story_skip_flags.inc`) sets **`FLAG_BOAT_ARRIVED` (235)** and grants the S.S. Ticket for open-world repeat travel.

**Build:** `narcs.mk` runs **`tools/patch_scr_seq_ss_aqua_weekday.py`** on four scr_seq members, then **`scripts/build/verify_ss_aqua_weekday_scr_seq.py`**. **In-place bytecode only** — never `build_scr_seq()` on these members (vanilla uses non-sequential empty-slot pointers; rebuilding the offset table silenced all pier scripts).

| scr_seq | Map | What is patched |
|--------|-----|-----------------|
| **152** | `P01R0101` Olivine pier | Ticket seaman slot **2** (scriptId **3**): `GetWeekday` → `goto` allow-boarding; `GoToIfUnset FLAG_GAME_CLEAR` → ticket path; embark **`clearflag 235`** → **`setflag 235`** (×2 in slot) |
| **154** | `P01R0103` Vermilion pier | Ticket seaman slot **1** (scriptId **2**): weekday `goto`; embark **`clearflag 235`** → **`setflag 235`** |
| **153** | `P01R0102` Olivine gangplank / ship deck | Slot **0** (scriptId **1**): **`GoToIfSet FLAG_BOAT_ARRIVED`** neutralized (rel **0**) — vanilla showed msg **256** “ship not moving” when **235** is set (opposite of pier logic) |
| **155** | `P01R0104` Vermilion gangplank | Same gangplank fix on slot **0** |

**Who to talk to:** pier **ticket** seaman only for boarding — Olivine zone_event **240** obj **2** (scriptId **3**); Vermilion **386** obj **1** (scriptId **2**). Other pier sailors use empty or facing-only scripts (no dialogue). After the ticket flow, the **gangplank** sailor (scriptId **1** on ship maps **330** / **387**) walks you aboard.

**Optional ship events.** `scripts/build/patch_vermilion_story.py` keeps the ticket check and uses the normal passenger roster from both ports. Deck **156** maps fresh and legacy arrival states **0/7** to **1** in **0x40CB**. Boarding and disembarking preserve hide-and-seek **4**, reunion **5** and reward claimed **6**. Captain **157** gives a clue or Plate lore only. Grandfather **161** gives one Ability Patch and allows a Bag-full retry. The B1F duty sailor (event **300**, object **1**) shares flag **538** with the sleeping sailor. Both battle exits in **158** leave the search state alone.

**Diglett’s Cave.** Script **5** keeps the photo return hook, shows Brock after the Boulder Badge and routes his talk directly to the original trade and photo scripts. Flag **357** records the trade. Pewter Gym **752** independently keeps Brock available.

**Cycling Road Biker Challenge.** Trainer script **953** routes Charles (**312**, Route 18) to the challenge after a win by direct talk or line of sight and on repeat conversations. Count undefeated Route 17 trainers **313-315** and **572-579** from the normal trainer flags. Flag **1349** marks the Toxic Plate grant only after the Bag check and item handoff. Route 18 bank **358** supplies progress and prize text. Fuchsia bank **517** provides the hint.

**Pret refs:** `scr_seq_0152_P01R0101.s` (pier), `scr_seq_0153_P01R0102.s` (`scr_seq_P01R0102_000` gangplank), `scr_seq_0154_P01R0103.s`, `scr_seq_0155_P01R0104.s`; msg **256** gangplank block line.

**Verify (after `make`):**

```text
scripts/build/verify_ss_aqua_weekday_scr_seq.py build/a012/2_152 build/a012/2_154 build/a012/2_153 build/a012/2_155
```

### Debug helpers (keep using these)

| Script | Purpose |
|--------|---------|
| `scripts/dev/inspect_zone_event.py build/a032/2_<NNN>` | bg events, objects, coords |
| `scripts/dev/inspect_scr_seq.py build/a012/2_<NNN>` | script slot offsets |
| `scripts/dev/dump_scr_seq_slots.py build/a012/2_<NNN>` | slot sizes + bytecode heads |
| `scripts/dev/verify_scr_seq_patch.py build/a012_vanilla/2_<NNN> build/a012/2_<NNN>` | confirm vanilla slots unchanged |
| `scripts/dev/scan_scr_seq_msgs.py build/a012/2_<NNN>` | list `npc_msg` indices per script slot |
| `scripts/dev/extract_msg_banks.py <bank>…` | decode vanilla msg banks from ROM into `data/text/<bank>.txt` |
| `scripts/dev/decode_r42_objects.py` | quick object field dump (adapt member path) |

Vanilla scr_seq for recovery: `build/a012_vanilla/2_<NNN>` (extracted from `rom.nds` on first patch run).

### Gotchas

- **scr_seq append corruption:** inserting into the offset table shifts script bodies without updating old pointers → signs and story scripts break silently. `patch_scr_seq_r42_ferry.py` must **extract vanilla bodies and rebuild the table** (`build_scr_seq()` in `tools/patch_scr_seq_r42_ferry.py` / `tools/append_scr_seq_script.py`).
- **SS Aqua scr_seq:** patch **152–155** in place on the extracted member file (`patch_scr_seq_ss_aqua_weekday.py`). Do **not** rebuild the scr_seq table for pier members — same rule as Route 32 badge NOP patches.
- **Healthy scr_seq size:** Route 42 member ~**1188 bytes** (8 scripts). Multi‑MB member = corrupt; patcher resets from vanilla when `count != VANILLA_SCRIPT_COUNT` or size > 8 KB.
- **Duplicate NPCs on rebuild:** zone_event patcher must delete prior ferry objects by id before re-adding.
- **Sign overlap:** bg-event signs and object NPCs on the same tile fight for interaction; offset NPC one tile from sign.
- **land_data ≠ ferry:** walking on water still needs terrain edits; ferries only skip the gap via warp. **`scripts/dev/apply_changed_maps.py`** runs before ROM pack (`Makefile` `all` target): replaces `base/root/a/0/6/5` members from `rawdata/changed_maps/**/*.bin` (filename must start with **NARC member index**). Skips paths containing **`failed`** (Route 42 bridge experiments stay archived only). **DSPRE:** `map{col}_{row}c` in the export name is matrix cell coords; the numeric prefix is the land_data member (e.g. Cinnabar **`205`** = `map32_15c`). **Do not** confuse `MAP_R42` header id **44** with land_data members **082–084**.

### Mt. Mortar and Lake of Rage story scripts

- **Kiyo’s Fist Plate:** Mt. Mortar B1F uses script member **098** and text bank **121**. The reward entry handles both the first win and retries after a full Bag. Keep flag **269** for the win and **268** for the claimed reward. A first-reward crash at **PC 0x0500014C** came from encoding `closemsg` as decimal **35**. The command is decimal **53**, written as `35 00` in little-endian hex. Opcode **35** consumes two halfword operands, so the interpreter read into following commands. Check opcode numbers and operand widths against `armips/include/scriptmacros.s` when translating a hex dump into a Python patch.
- **Lake of Rage:** Script member **938** and event member **085**. The Red Gyarados paths contain both show and hide commands for Lance and Dragonite. Skip both actor-command blocks before removing their records. The reward is now a **Splash Plate** (item **299**). Keep flag **201** and the other state writes because the lake’s load script uses them. Pryce’s Lake phone encounter is separate from his Gym rematch.
- **Underground Path:** `scripts/build/patch_underground_path.py` removes the entrance blockers in event members **010** and **011** independently of the former Radio Director flag **600**. Script member **181** keeps Uncle Rage at script ID **1** and a no-op entry for header **426** at ID **2**. Flag **356** still records TM64 delivery. No candy is checked or consumed.
- **Lavender Town:** `scripts/build/patch_lavender.py` redirects House of Memories member **774** slot **0** and Radio Station member **775** slot **3** to the assembled interactions. Mr. Fuji uses Route 27’s first conscious party member check with a **220** friendship threshold. Flag **1351** records delivery of the Spooky Plate. Event member **394** keeps Director **5** at **(9, 3)** without a hide flag and removes Director **2**. Flag **287** controls the EXPN Card and the Music Director’s follow-up dialogue.
- **Rock Tunnel B1F:** Event member **407**, object **18** at **(15, 31)** is the western Rock Climb pickup. Keep script **7199** and replace flag **1296** with **1352** for the guaranteed Stone Plate in `src/field/field_pickups.c`. This preserves prior Plate collection and makes the Plate available even if the old random pickup was taken. Object **13** at **(5, 37)** remains a breakable rock.
- **Power Plant:** `scripts/build/patch_power_plant.py` installs the scripts from `armips/scr_seq/scr_seq_power_plant.s`. Route 10 member **191** and repaired plant member **195** share a ten-badge threshold. Preserve the exterior resume cleanup for flag **164**. Outcome **1** sets defeat flag **1353**, **4** sets capture flag **330**, and either qualifies for the Manager’s Zap Plate. Flag **1354** records successful delivery. After defeat, the Hall of Fame can clear hide flag **663** for a retry. Blue no longer clears it. The Vermilion Gym initializer in member **778** clears Surge’s hide flag **752** after puzzle setup.
- **Union Cave B2F:** The item ball at Lapras’s former spot keeps flag **1359**. The field pickup handler in `src/field_pickups.c` uses that flag to award a fixed **Insect Plate** and bypass the random reward picker.
- **Ice Path 1F:** The former Waterfall ball is object **0** in event member **117**, using flag **1111** and pickup script **7149**. The field pickup handler uses that flag to award a fixed **Icicle Plate**. The nearby hiker checks the same pickup flag in script member **099**, so his post-pickup dialogue at index **2** in text bank **122** avoids naming the item.
- **Route 43 gate and Fishing Guru:** The eastern gate runs the toll from script member **256**, IDs **2–3**, even if flag **506** hides the Rockets. Header member **501** starts the initializer and checks variable **0x410F** for the frame trigger. Clear that header, end both toll entries, and remove the Rocket objects from event member **231**. The guard uses script ID **4**, text bank **403**, and reward flag **206** for Sludge Bomb. Removing his hide flag keeps the reward accessible on existing saves. The Fishing Guru’s size contest uses script member **940** and text bank **628**. Preserve text indices, including the gate bank’s placeholder at index 5.

### Route 42 bridges (abandoned)

**Status:** abandoned in favour of ferry NPCs above. Bridge metatile/collision experiments archived under `rawdata/changed_maps/route_42/failed attempt at bridge/` (members 082–084). See pret `041_R42.json` for vanilla sign/warp coords during recon.

**IDs (same map):** header **44**, zone_event **041**, scr_seq **252**, encounters **52**, text **399**. Shared Johto matrix — world coords ~x 422–504, z ~164–184.

Water walkability is **`land_data.narc`** (`a/0/6/5`), not scr_seq. hg-engine rebuilds scr_seq/zone_event automatically; land_data persists in `base/root/` until re-extracted from `rom.nds`.

**Pret references:** `files/fielddata/eventdata/zone_event/041_R42.json`, `scr_seq_0252_R42.s`.

---

## Skip Mahogany Rocket arc — post-clear town on load

**Goal:** Mahogany Town behaves as if the Rocket Hideout was cleared — gym accessible, rocket grunts gone, shady RageCandyBar salesman gone, Route 43 gate normal — without running the hideout event chain. **Red Gyarados at Lake of Rage must remain** (do not set flags 483, 362, 201, or 202).

### Wiring (pret decomp)

| What | ID / symbol |
|------|-------------|
| Map header | `MAP_T28` = **87** |
| scr_seq member | **930** — patched via `tools/patch_scr_seq_t28_rocket.py` |
| scr_seq init header | **703** — vanilla frame trigger for script ID **6** (slot **5**) |
| zone_event member | **084** |
| Scene var | `VAR_SCENE_ROCKET_TAKEOVER` (`0x4077`) → **5** (post-clear) |

Vanilla OnLoad (`scr_seq_T28_005`) **starts** the takeover (`VAR_SCENE_ROCKET_TAKEOVER = 2`, sets rocket flags). **`tools/patch_scr_seq_t28_rocket.py`** ends that entry (**38**) immediately in open-world mode and clears the frame trigger (preserves overlapping script layout — **do not** rebuild the offset table).

**Flags set:** hide rocket town NPCs (439–444), shady salesman (498), Lance in shop (504), Route 43 gate rockets (506); restore normal shopkeeper (`clearflag` 487), gate guard (`clearflag` 507); hide hideout interior NPCs if entered. **`clearflag FLAG_ROCKET_TAKEOVER_ACTIVE`** (2459), **`clearflag FLAG_UNK_0C5`** (197), **`setflag FLAG_BEAT_RADIO_TOWER_ROCKETS`** (198), **`setflag FLAG_ROCKET_HIDEOUT_CLEARED`** (202, Route 43 toll). With **`OPENWORLD_STORY_SKIP_AND_STARTING_ITEMS`**, the same flag/var block runs at **Mom intro** (`openworld_story_skip_flags.inc`); Mahogany no longer schedules the Rocket scene.

**Gym blocker:** hide flag **439** on obj1. **East exit:** remove middleman obj0 `(540,175)` from zone_event **084** *and* matrix duplicate **043** (script 65535 — visible from Route 44); remove exit coord script 2; remove bigman obj2 `(523,184)`. **Route 44:** remove all three junction NPCs from **046** (incl. sprite 325 blocker) plus matrix duplicates in **090**.

**Build note:** `tools/extract_scr_seq_vanilla.py` seeds `build/a012` from `rom.nds` every scr_seq rebuild. Do not extract scr_seq from `base/root` after a bad build — member files can get shuffled/corrupted.

**Flags left alone (Gyarados):** `FLAG_HIDE_LAKE_OF_RAGE_RED_GYARADOS` (483), `FLAG_CAUGHT_RED_GYARADOS` (362), `FLAG_GOT_RED_SCALE` (201). Flag **202** is hideout-cleared (pret name), not Gyarados hide.

| File | Role |
|------|------|
| `armips/scr_seq/scr_seq_t28_005_patch.s` | OnLoad replacement bytecode |
| `tools/patch_scr_seq_t28_rocket.py` | Clear header **703** and end entry **38** in open-world mode (keep slot 0 @ **101**) |
| `tools/patch_zone_event_t28_rocket.py` | zone_event **084** (town) + **043** (outdoor matrix) |
| `tools/patch_zone_event_r44_rocket.py` | zone_event **046** (Route 44) + **090** (outdoor matrix) |
| `narcs.mk` | Hook after scr_seq / zone_event extract |

**KB-9 / KB-23 regression:** Header **684** in Olivine and header **703** in Mahogany both scheduled the old Rocket scene every frame while **0x4134 = 4**. The skipped scenes left that value unchanged, so script scheduling could starve field input. Remove both frame conditions. Olivine keeps its transition initializer and the separate **0x40A5** Baoba-skip condition.

**Test checklist:** load Mahogany (new + existing save) → no rocket grunts, gym enterable, shop normal, Route 44 reachable, Lake of Rage red Gyarados still present.

---

## Removing / skipping story NPCs (reusable recipe)

**Use when:** a roadblock NPC should be gone from the start (or after a scripted state) — gym blockers, arc skip, etc. Same toolchain as badge gates + ferries, but usually **delete objects** and/or **set hide flags** instead of adding new ones.

**Status:** Mahogany rocket-skip **verified in-game** (Aug 2026). Expect the same multi-layer trap on other Johto outdoor blockers.

### Goldenrod, Route 34, and Ilex Forest

- **Goldenrod:** `patch_goldenrod_story.py` keeps `VAR_SCENE_ROCKET_TAKEOVER` (**0x4077**) at **5** in the city, Radio Tower 1F, and Underground basements. Chuck, Jasmine, and Pryce’s custom rewards no longer reactivate it. Whitney’s door blocker and Radio Tower appearance use hide flag **792**. Mom sets that flag and separately registers Radio Card **2**. The gym-exit symptoms in KB-9 and KB-23 still need retesting.
- **Department Store elevator:** scr_seq **905** uses menu return value **5** (label **122**) for B1F, which routes to warehouse map **200**. Value **6** (label **121**) goes to the 6F Atrium. Follow the selection branch to its destination before changing a menu entry.
- **Route 34:** the Day Care introduction starts outdoors (zone **035**, script ID **4**, scene **0x408E**) and continues indoors (scr_seq **238**). The final outdoor script and the indoor scene register the four phone numbers. The rod guru patch rewrites member **237** from vanilla, so run `patch_route34_story.py` afterward or it will restore the outdoor scenes and Power Herb reward.
- **Ilex:** map **117**, zone **114**, scr_seq **092**, text **115**. The Kimono Girl (object **12**) uses script ID **16** on interaction. The Headbutt demonstration remains coordinate script ID **17** at **(37, 42)** and only plays while **0x40EA** is **0**. A save that has already seen it needs an earlier save to retest the trigger. The tutor’s interaction in slot **2** checks for four badges after the opening line.
- **Dialogue input and followers:** `wait_button` also accepts D-pad input and turns the player. Use `wait_ab_press` when dialogue should only advance with A or B, and avoid trailing page breaks when the script already waits for input. Opcode **729** tests whether the follower is active. Opcode **730** can return true when no follower is active.

### Two layers of “remove this guy”

| Layer | What it does | Mahogany rocket example |
|-------|----------------|-------------------------|
| **scr_seq OnLoad** | Force post-event vars/flags; `hide_person N` for map-local ids | `scr_seq_t28_005_patch.s` via member **930** |
| **zone_event objects** | Static overworld spawns — **must patch every copy** | See table below |

**scr_seq alone is not enough** if the NPC still appears: vanilla often duplicates the same `(x, z)` object across **outdoor matrix** zone_event members. Removing only the “town map” member leaves a ghost visible from the connecting route.

### zone_event members to check (Mahogany RageCandyBar)

| Member | Role | Object removed |
|--------|------|----------------|
| **084** | Mahogany Town map | middleman `(540,175)` script **1**, bigman `(523,184)` |
| **043** | Outdoor matrix — Mahogany chunk | middleman `(540,175)` script **65535** ← visible from Route 44 |
| **046** | Route 44 map | sprites **325/328/332** at junction |
| **090** | Outdoor matrix — Route 44 chunk | sprites **328/332** at junction |

**Lesson:** after fixing the “obvious” map member, stand on the **connecting route** and re-check. If still visible, scan vanilla for duplicates.

### Recon workflow (copy for next blocker)

1. **In-game** — note map, world-ish position, sprite look. Confirm blocker is gone functionally but maybe still visible (cosmetic duplicate).
2. **Find map member** — pret JSON / HACK-NOTES / `inspect_zone_event.py build/a032/2_<NNN>`.
3. **Scan all copies in vanilla:**
   ```bash
   # sprite + coords from inspect; search build/a032_vanilla/2_*
   python3 scripts/dev/inspect_zone_event.py build/a032_vanilla/2_<NNN>
   ```
   Grep all members for same `(x,z)` or sprite id near that area (see `tools/patch_zone_event_*` — object match is `(obj_id, script, x, z)`).
4. **Static matrix copies** — script **65535** (`WARP_DOOR`) on an object usually means “display only, no talk” outdoor-layer duplicate.
5. **Patch** — extend or copy `tools/patch_zone_event_<name>.py`:
   - Seed from `extract_zone_event_vanilla.py` (never patch stale `base/root`)
   - `MEMBER_SPECS` dict: member id → list of `(obj_id, script, x, z)` tuples to delete
   - Optional: hide flag on obj instead of delete (gym blocker uses flag **439**)
   - Hook in `narcs.mk` after zone_event extract
6. **State script** (if needed) — OnLoad patch sets scene var + hide flags + `hide_person`. Use **`call` + append** for overlapping scr_seq (T28) or full rebuild when slots are clean (R42 ferry).
7. **Build & test** — `make build/narc/zone_event.narc` for quick iterate, full `make -j1` for `test.nds`. Test from **both** maps (town + connecting route).

**Debug helpers:** same as [Paid ferry § Debug helpers](#debug-helpers-keep-using-these) plus `decode_clear_script.py` for OnLoad bytecode.

### Gotchas

- **One member ≠ one map** — Johto overworld uses extra zone_event members for matrix chunks; same NPC at same world coords can appear in **084 + 043** or **046 + 090**.
- **Delete vs hide flag** — delete for gone-for-good skip; hide flag when vanilla toggles visibility later (gym blocker **439**).
- **coord events** — Mahogany east exit also had a **coord script** blocking walk-through; remove from zone_event coords table, not just the object.
- **Idempotent patchers** — match on `(obj_id, script, x, z)`; raise if vanilla object missing (catches wrong member / already-wrong base).
- **Do not commit `build/`** — patchers re-seed from `rom.nds` each rebuild.

---

## Accelerated game clock

**Design:** [World-4 — Accelerated day/night cycle](DESIGN-WORLD.md#world-4-accelerated-daynight-cycle). **Toggle:** `IMPLEMENT_ACCELERATED_GAME_CLOCK` in `include/config.h` (constants **`GAME_CLOCK_GAME_SECONDS_PER_REAL_SECOND`** = **48**, **`GAME_CLOCK_REAL_SECONDS_PER_GAME_DAY`** = **1800**). Comment out the master define to disable hooks and revert to vanilla RTC.

**After any `hooks` change:** `make clean && make test.nds -j24` — stale **`00 48 00 47`** stubs in `base/arm9.bin` if you skip clean.

| Layer | Files |
|-------|--------|
| Toggles | `include/config.h` |
| Hooks | `hooks` → `scripts/build/make.py` |
| Logic | `src/game_clock.c` |

**DeSmuME:** close ROM before loading a new `test.nds`.

### Rule (30 real minutes = 1 in-game day, wristwatch aligned)

- Real DS RTC is the input; read from **`sRTCWork.time_async`** / **`date_async`** (pret `struct GFRtcWork` @ **`0x021D1048`**).
- Phase = `(h×3600+m×60+s) % 1800` → scaled time-of-day (**48** game seconds per real second within the slot).
- **In-game midnight** on every real **:00** and **:30**.

**Wristwatch check:** **10:05** real (5 min into the 10:00 slot) → **4:00 AM** in-game. **10:00** / **10:30** real → in-game **00:00**.

**Scope:** scaled **time-of-day** only; **calendar date** still real async. Do **not** hook **`GF_RTC_UpdateOnFrame`** or rewrite **`sRTCWork.date/time`** each frame (boot crash / assert history).

### Hooks (all on when master define is set)

| Hook | Address | Reg | Role |
|------|---------|-----|------|
| `GF_RTC_CopyDateTime_hook` | **`0x02014708`** | **2** | Pokegear, many field callers |
| `GF_RTC_CopyTime_hook` | **`0x0201474C`** | **1** | BGM / `IsNighttime`, etc. |
| `GF_RTC_TimeToSec_hook` | **`0x020147A4`** | **0** | Overworld **`AreaLightManager`** tint (reads cache, not Copy) |

**Playtest (Nov 2026):** Pokegear matches wristwatch; ecology land period scaled (**Zubat** in caves during real daytime with cave-ignore flag); overworld tint matches after **`TimeToSec`** hook.

### Policy (not RTC hooks)

- **Bug Catching Contest** — preserve the existing clock hooks; duration is **240 game minutes (four hours)**. The elapsed-minute counter advances through the existing RTC update path, which reads accelerated `GF_RTC_CopyDateTime`. At configured **48×**, four game hours nominally equal **five real minutes**. Daily availability is handled through scripts.
- **Weekday events** — prefer removing day gates (e.g. S.S. Aqua) over faking weekdays on the real calendar.

### Still open

[Remaining RTC surfaces](#remaining-rtc-surfaces) — calendar, daily rollover, berry pots, manual rest ([World-4](DESIGN-WORLD.md#world-4-accelerated-daynight-cycle)).

### Remaining RTC surfaces

After **Copy\*** + **`GF_RTC_TimeToSec`**, these still use **other** paths. Accelerated PoC leaves **real calendar** where noted.

| Source | What it reads | Player-visible examples |
|--------|----------------|-------------------------|
| **`Save_SysInfo_RTC`** via **`Field_Get*`** | Save RTC + map-load sync | Scr **`get_hour`**; trades; day care dates; some dungeon light tasks (**`Field_GetTimeOfDay`**, not **`TimeToSec`**) |
| **`GF_RTC_DateTimeToSec`** | Absolute seconds from cache | **Bug Catching Contest** timer; Pal Park; Safari link gift; overlay 112 |
| **`GF_RTC_CopyDate` only** | Real date | Pokéathlon weekday stock; Lake of Rage Wed layout |
| **Calendar on save RTC** | Real **`date_async`** | Daily rollover (apricorns, Pokérus, loto, …) — **real 24h**, not 30 min |
| **`berry_datetime`**, etc. | Save snapshots | Berry pot growth |
| **`UpdateOnFrame`**, penalty | Raw hardware refresh | Clock-set-back punishment |

**Scaled TOD today:** **`CopyTime`**, **`CopyDateTime`**, **`GetTimeOfDay`**, **`GetTimeOfDayWildParam`**, **`IsNighttime`**, **`TimeToSec`**.

---

## Route 25 trainer challenge prize

`scripts/build/patch_route25_prize.py` changes the single Nugget to one Ability Patch in script 2 of member 216 after the rod guru script is appended. The Bag check and grant share the updated item variable. The existing one-time reward flag is unchanged.

## Apricorn & custom overworld graphics (Items-6)

**Design:** [Items-6 — Apricorn economy](DESIGN-ITEMS.md#items-6-apricorn-economy--poké-ball-rebalance) (renewable harvest, new colours such as purple/grey, distributed crafting TBD). Trees are **field objects** placed at map load, not map terrain — placement is zone_event + scr_seq, not Future-4 geometry edits.

The shared tree script (member **150**, standard script **2800**, text bank **23**) uses custom command **208/subcommand 9** to get the colour, roll **2–3** Apricorns in **0x8005**, and check space for the full bundle before the shake animation consumes the fruit. It then uses the ordinary Bag grant. Mom and the Route 30 man no longer give the Box. Route 30 member **227** skips the old gift cutscene, and member **228** retains the indoor NPC as a colour tip. Kurt points new players to the Pokémon Center crafter.

The tree appearance, fruit animation, and harvest read the same shuffled colour through the native field lookups hooked to `src/apricorn_tree.c`. The full trainer ID seeds a shuffle of the eight active colours to pick the extras and a second shuffle of the balanced bucket to assign slots. The **85** tree objects use unique contiguous slot IDs in `param0` (**0–84**). Slots **0–30** are original; `scripts/build/patch_apricorn_trees.py` places slots **31–59** using offsets from those original objects. Slots **60–62** use absolute coordinates on Route 4 (member **9**, X **1257, 1259, 1261**, Z **107**), east of the pickup. Slots **63–64** flank the Route 25 hidden item (member **26**, X **1326, 1328**, Z **41**). Slots **65–66** are on Route 9 above the Route 10 Pokémon Center (member **14**, X **1425, 1427**, Z **156**). Slots **67–69** line the northwest Route 6 ledge (member **11**, X **1287, 1289, 1291**, Z **260**). Slots **70–73** form a continuous row on the Route 7 ledge (member **12**, X **1258–1261**, Z **235**). Slots **74–80** alternate with the six Route 14 windmills (member **19**, X **1360**, Z **388–424** in steps of six). Route 22 (member **24**) has slots **81–82** south of the pond (X **967, 970**, Z **280**) and **83–84** on the northeast ledge (X **980, 982**, Z **262**). Add new objects with script **2800** and consecutive slots, then update `NUM_APRICORN_TREE` in `include/save.h` (up to the existing **128** ripeness slots). A count change can reshuffle existing saves. Tree tags **428–429** and fruit tags **430–431** use graphics **1858–1861**. Source files in `data/graphics/overworlds/appended/` pack after all follower graphics, and the build checks their sorted indexes. The two Bag items are **2685–2686**. Run `python scripts/dev/verify_apricorn_overlay.py` after packing to check the tree census, shuffle balance, harvest capacity, and archive indexes.

The placement script takes offsets relative to the original tree, with positive vertical offsets pointing north. The original placement list used the opposite vertical sign from that convention, so all seven nonzero vertical offsets were flipped. Verified packed coordinates for those trees are Route 29 **(598, 393)**, Route 46 **(616, 331)**, Azalea **(394, 452)**, Route 37 **(403, 201)**, Route 38 **(315, 174)**, and Pewter **(1071, 79)** and **(1073, 79)**.

### Items-6 capture effects

`src/individual/CalculateBallShakes.c` sets the ball multipliers. Heavy reads effective weight in hectograms through `GetPokemonWeight`. Fast reads the target form’s base Speed and gives the three Johto beasts 10× by species. Net and Repeat use 3×. Love uses 3× for opposite genders and 8× when the two forms share a breedable Egg Group. `scripts/build/gen_friend_ball_families.py` follows evolution links in both directions and folds regional forms into their base species. Friend uses the generated family list for the 8× bonus and sets friendship to 200 on a successful catch.

Dusk uses the encounter map ID. Its explicit map list covers cave-background headers and the interior Ruins of Alph maps. The final digit of the map code determines the draft floor tier, with 0 treated as floor 10. Maps outside the list, including the Ruins of Alph surface, use the outdoor night rule for 4× when `MapHeader_IsOutdoors` classifies them as outdoors.

Level Ball uses the ratio `r = wild level / active Pokémon level`. The multiplier is `7 − 6r` from equal level to half level and `12 − 16r` from half level to quarter level, with 1× and 8× caps at the outer ends. Each segment computes the increment from its lower multiplier anchor in Q4.12 using integer division.

Dream Ball’s capture bonus is 4× for sleep or Comatose. Its Bag icon is wired independently of the throw graphics.

The regular ROM build packs the four separate files in [rawdata/dream_ball](../rawdata/dream_ball) into battle graphics NARC **a/0/0/8** at members **369–372** in sprite, palette, cell, animation order. Edit the NCGR and NCLR for sprite and palette changes, or the NCER and NANR for changes to the poses and motion. The current sprite uses the Poké Ball’s layout and motion with a Dream Ball palette.

[The Dream Ball hooks](../armips/asm/dream_ball.s) preserve Dream Ball item ID **576** in the capture task at **0x0223EBC6**. The original `ItemToBallId` call converted it to Poké Ball ID **4** before the renderer saw it. The sprite member lookup at **0x02232658** uses the four Dream Ball members for ID **576** and delegates other balls to the original lookup. A DeSmuME playtest confirmed the recolor.

For catch-rate verification, inspect `ballCaptureRatio` in `CalculateBallShakesInternal` before the catch formula combines it with HP, status, and other modifiers. The value is Q4.12, with `0x1000` representing 1×. This lets you check Dream Ball’s multiplier independently of the separate sleep modifier and check every ball independently of catch RNG.

### Verified gotcha: do not use `03xx` filenames in `data/graphics/overworlds/`

Sources under `data/graphics/overworlds/*.png` compile to `build/pokemonow/1_<name>.btx0` and repack **`pokemonow.narc`** (`narcs.mk`). For **`1_*`** assets, the **numeric suffix matches the gfx index** referenced from `gOWTagToFileNum` in `src/field/overworld_table.c`.

Follower Pokémon use **`MON_OVERWORLD_GFX_START` (297) + internal species id**:

```c
#define MON_FOLLOWER_ENTRY(species, cbparams) \
    { .tag = ..., .gfx = MON_OVERWORLD_GFX_START + species, ... },
```

So **`0300.png` is not a “free” custom slot** — gfx **300** is **Venusaur** (`SPECIES_VENUSAUR` = 3 → 297 + 3). Adding or replacing **`1_0300.btx0`** without retuning the whole table **inserts or overwrites that narc index**. On a **full / clean** NARC rebuild, every follower (and static OW) with **gfx ≥ 300** can load the **wrong** sheet (**off by one**): e.g. **Turtwig (387 → gfx 684) showing Deoxys (386 → gfx 683)**, **Totodile showing Typhlosion**, and an Apricorn tree object bound to gfx **300** looking like **Venusaur** / the wrong prop.

**Do not** park new Apricorn tree art at **`0300.png`** (or any **`03xx`** that collides with `297 + SPECIES_*` for a real species).

### Safe patterns for new Apricorn tree colours

| Layer | Vanilla reference | New colour (e.g. purple) |
| ----- | ----------------- | ------------------------ |
| Field tree gfx | Tags **262–269** → gfx **251–258**; sources **`0251.png`–`0258.png`** + matching **`.json`** + **`*_pl.pal`** | Append the new art after the follower entries. Register **tag → gfx** in `overworld_table.c` (tree callback **`0x5647`**, fruit callback **`0x5826`**). Add the new tags to the tree and fruit tables. |
| Bag icon | `data/graphics/item/red_apricorn.png` etc. | New PNG + `data/graphics/itemgra.mk` row + item id in `include/constants/item.h` + msg banks (`222`, `830`, `831`–`833`, …). |
| Map placement | `obj_*_bonguri` in zone_event | New objects + harvest scr_seq; save tree state in `APRICORN_TREE` (`include/save.h`). |

**Alternative:** [HGSS new overworlds guide](https://ds-pokemon-hacking.github.io/docs/generation-iv/guides/hgss-new_overworlds/hgss-new_overworlds.md) — props under **`data/graphics/overworlds/custom/`** → **`2_*.btx0`**, then wire **tag / gfx** explicitly (see comment block at top of `overworld_table.c` and **`narcs.mk`**). Do not assume the filename number is safe unless it matches an unused **gfx** slot in the table.

**More context:** [Overworld System Documentation](wiki/Overworld-System-Documentation.md), [Editing Pokémon Data § overworlds](wiki/Editing-Pokémon-Data.md) (`0297` = Bulbasaur follower filename example).

**Rebuild:** after OW or item gfx changes, full Docker `make` so `test.nds` gets a fresh `pokemonow.narc` / itemgra — verify followers on a new save, not only the new tree.

---

## Open-world starting inventory (new saves)

**Toggle:** `OPENWORLD_STORY_SKIP_AND_STARTING_ITEMS` in `include/config.h` (on by default). Same switch enables Mom starting grants, `openworld_story_skip_flags.inc`, start-city zone_event patches, Magnet Train scr_seq bypass, and slim Mahogany OnLoad when rocket flags are set at Mom intro.

**Testing toggle:** `OPENWORLD_TESTING_GRANTS` in `include/config.h` — dev-only extras (100 Rare Candies silent + HMs 01–08 from Mom). Party-menu Fly needs **`OPENWORLD_FIELD_MOVES_NO_BADGE_GATE`** ([Field HM badge bypass](#field-hm-use-without-per-gym-badge-flags)). Optional commented **`OPENWORLD_STORY_FLAG_SWEEP`** for flag-range bisect ([Story flag range sweep](#story-flag-range-sweep-dev)). **Disable before builds for others** ([CHANGELOG § Dev testing grants](../CHANGELOG.md#new-game--starting-experience)).

**Hook:** Mom downstairs cutscene — scr_seq member **845** (`T20R0201`), script slot **0**.

**Loop fix:** keep vanilla init header **618** (OnFrame `var==0`, like retail). Script **0** sets `VAR_SCENE_PLAYERS_HOUSE_1F = 1` on the first frame before any `wait`, so the cutscene cannot re-trigger. Do **not** move this cutscene to OnTransition — that runs too early and crashes on stairs.

**Seated Mom:** [KB-6](#kb-6--seated-mom-dialogue-after-intro) documents slot **1**, the savings menu, and the furniture text mapping.

**Grants:** Rebuilt script **0** inserts items/shoes/dex after UI unlock fanfares. `std_give_item_verbose` already waits for A per item — do not add extra `wait_button` between grants; one `closemsg` after **all** item grants (including HM02) clears the window.

| Grant | Item / command |
|-------|----------------|
| S.S. Ticket | `ITEM_SS_TICKET` (456) |
| Pass | `ITEM_PASS` (480) |
| Poké Balls | `ITEM_POKE_BALL` (4) ×5; marts need **`FLAG_UNK_09A` (154)** — `setflag` with Pokégear ([Mart Poké Ball](#mart-poké-ball)) |
| Running shoes | `give_running_shoes` |
| Pokédex | `FLAG_GOT_POKEDEX` + `GivePokedex` |
| National Dex | `nat_dex_flag_action 1, VAR_SPECIAL_RESULT` (opcode 477) after `GivePokedex` — save bits on Pokedex + PlayerProfile, same as Oak’s upgrade. Not a story flag. `ALWAYS_HAVE_NATIONAL_DEX` in `armips/include/config.s` is a separate getter patch (also changes Bug Contest levels); leave off when Mom grants it. |
| Pokégear | `FLAG_GOT_POKEGEAR` + fanfare |
| Town Map card | `UpgradePokegear(1)` only — **do not** use `town_map` / `WorldMapScreen` (cmd 157); it opens the map UI during `lockall` and softlocks on close |
| Phone numbers | `register_gear_number` — Mom (0), Elm (1), Oak (2) |
| Dev testing grants | `ITEM_RARE_CANDY` ×100 (silent `giveitem`) + `ITEM_HM01`–`ITEM_HM08` when `OPENWORLD_TESTING_GRANTS` is defined; Fly field use via [Field HM badge bypass](#field-hm-use-without-per-gym-badge-flags) |

### Starter selection — Oak and Mom

[Story-1](DESIGN-STORY.md#story-1-starting-city-and-home) and [Story-2](DESIGN-STORY.md#story-2-starter-pokémon-and-intro-flow) use Oak’s overlay 53 and Mom’s field script. The build installs the picker at the state 103 farewell call after the legacy Oak patch or restore step. The original dispatch table and name confirmation stay intact. The picker uses sub BG0, restores its graphics before the farewell and keeps its working buffers in overlay 53’s BSS.

Oak stores the city index **0–17** in `VAR_PLAYER_START_CITY` (the Wilds-1 row) and packs three indices **0–3** into `VAR_PLAYER_STARTER` as `grass + 4 * fire + 16 * water`. Overlay 36 assigns the Trainer ID afterward. Mom’s script 845 sets the home warp, decodes the picks, leaves the grass index in the starter variable, grants the party and registers slot 0. The bedroom, vanilla three-ball picker and `src/starters.c` are separate from this flow.

Keep `src/oak_intro.c`, bank 545 labels and the three grant branches in `scr_seq_t20_mom_script0.s` in sync. Run `python scripts/dev/verify_oak_choices.py` on the built ROM for button and touch paths and all 1,152 combinations.

**Pokémon menu:** `FLAG_GOT_BAG` set during Mom cutscene (not bedroom).

### ID cheat sheet (easy to mix up)

| What | Value | pret / file |
|------|-------|-------------|
| `VAR_PLAYER_START_CITY` | **0x4031** | `armips/include/vars.s` |
| `VAR_PLAYER_STARTER` | **0x4030** | same |
| Map header `MAP_T20R0201` (Mom 1F) | **63** | ≠ scr_seq member |
| Map header `MAP_T20R0202` (bedroom) | **64** | zone_event **061** |
| Map header `MAP_T20` (New Bark outdoor) | **60** | zone_event **057** |
| scr_seq Mom house | member **845** | script **0** = cutscene |
| zone_event Mom 1F interior | member **060** | 2 warps — **do not reindex** |
| zone_event bedroom 2F | member **061** | warp down uses **anchor 1** → 1F warp **slot 1** |
| New Bark player house door | **057** warp **1** at **(695, 396)** | vanilla → header 63; **no** `CITY_DOORS` patch |
| Text bank Mom dialogue | **545** | city prompt **2**, cities **3–20**, grass prompt **21**, species **22–33**, fire/water prompts **34–35** |

### Home = bidirectional door + interior swap

The canonical Mom interior is **`T20R0201`** (scr_seq **845**). See [Story-1](DESIGN-STORY.md#story-1-starting-city-and-home) for the player-facing behavior.

| Step | Direction | Mechanism |
|------|-----------|--------|
| **1** | Mom interior → start city outdoor door | Map-load hook resolves New Bark warp 1 using the saved hometown |
| **2** | Start city outdoor door → Mom interior | Map-load hook redirects the original house entry to Mom’s warp 0 |
| **3** | New Bark door → displaced interior (start ≠ New Bark) | Map-load hook redirects Mom’s original entry to the displaced house’s warp 0 |
| **4** | Displaced interior → New Bark outdoor | Map-load hook redirects the original mapped exit to New Bark warp 1 |

**Designated home doors** (reference for `sHomeDoors` in `src/center_hub.c`). The ROM retains the original outdoor warp tables.

| Idx | City | zone_event | warp | (x, z) | Outdoor hdr | Vanilla interior hdr |
|-----|------|------------|------|--------|-------------|----------------------|
| 0 | New Bark | **057** | 1 | (695, 396) | 60 | **63** (Mom — vanilla) |
| 1 | Violet | **070** | 8 | (459, 254) | 73 | 160 |
| 2 | Azalea | **071** | 4 | (419, 468) | 74 | 163 |
| 3 | Goldenrod | **073** | 14 | (376, 335) | 76 | 205 |
| 4 | Ecruteak | **075** | 1 | (375, 173) | 78 | 85 |
| 5 | Olivine | **074** | 6 | (287, 241) | 77 | 228 |
| 6 | Cianwood | **072** | 7 | (167, 335) | 75 | 385 |
| 7 | Mahogany | **084** | 4 | (537, 174) | 87 | 133 |
| 8 | Blackthorn | **086** | 4 | (684, 168) | 89 | 290 |
| 9 | Pallet | **046** | 0 | (1033, 363) | 49 | 503 |
| 10 | Viridian | **047** | 1 | (1034, 244) | 50 | 497 |
| 11 | Pewter | **048** | 5 | (1037, 111) | 51 | 477 |
| 12 | Cerulean | **049** | 2 | (1304, 131) | 52 | 431 |
| 13 | Saffron | **056** | 14 | (1323, 242) | 59 | 399 |
| 14 | Lavender | **050** | 2 | (1414, 249) | 53 | 436 |
| 15 | Celadon | **052** | 6 | (1225, 261) | 55 | 383 |
| 16 | Vermilion | **051** | 3 | (1301, 309) | 54 | 363 |
| 17 | Fuchsia | **053** | 8 | (1200, 439) | 56 | 481 |

Goldenrod: NE house by Flower Shop (**not** Friendship Checker / `T25R0301`). Saffron: Copycat house warp **14** (**not** warp 7 / `T11R0801`).

#### Step 1 — Mom exit after the Hall of Fame

Keep both original warps in event member **060**. The front door at (3, 10) uses map 60, anchor 1. The stairs at (3, 3) use map 64, anchor 0. When leaving map 63 through the front door, `Home_ResolveTransition` replaces the New Bark destination with the saved hometown’s outdoor map and warp. The player walks out normally after the intro and on every later visit.

The old door used header 0xFFF and anchor 0x100, which read `LocalFieldData.dynamicWarp`. Mom set that shared destination only during the intro. On a post-League save it pointed to the bedroom (map 64, warp −1, coordinates 6, 6). Elevators also use this slot. Leave it available to the engine and resolve home independently. No save migration is needed.

#### Steps 2–4 — Home door swap

`Home_ResolveTransition` runs in the shared Pokémon Center ARM9 map-load hook at **0x02052F94**, before the destination’s map events load. It matches the source map, original destination map, and original destination warp. The hook reads **`VAR_PLAYER_START_CITY` (0x4031)** through **`GetScriptVarPassSave(SavArray_Flags_get(...), ...)`**. The variable reader expects the flags/vars block. Passing the full save object reads the wrong location. A New Bark start or an invalid city keeps the original routes. Oak and older Mom selections use the same saved variable. The New Bark door was verified on an existing Violet save.

### Failed approaches (save future dev time)

| Approach | Why it failed |
|----------|----------------|
| Remove interior exit warp + coord at (3,10) | Reindexes warps → bedroom **061** anchor **1** → wrong slot → **black void** on stairs |
| `set_dynamic_warp` with literal map/x args | Args are var IDs; must `setvar VAR_TEMP_*` first |
| Store the home exit in `dynamicWarp` | A later return can redirect the front door to the bedroom |
| Post-cutscene `warp` to outdoor door | Wrong UX |
| New Bark door coord script / remove static warp | Cascading wrong warps, black screen |
| `FLAG_OPENWORLD_HOME_EXIT` gate on exit | False premise — Mom does not walk player onto door tile |
| scr_seq exit script + removed warp 0 | Same reindex bug as row 1 |
| Patch all outdoor doors → 63 + RAM revert loop | Inverted design; hook crashes on map load; rolled back |
| `Field_InitMapEvents` mid/tail hook in overlay 129 | Overlay overlap / wrong thunk address; abandoned early |

**Deferred:** Copycat/swap-house story scripts inside displaced interiors.

**Build / verify:**

```bash
make test.nds -j24
python scripts/dev/verify_t20_mom_patch.py
python scripts/dev/verify_start_city_patch.py
python scripts/dev/verify_center_hub.py
gcc -w -DCENTER_HUB_HOST_TEST -Iinclude src/center_hub.c scripts/dev/test_center_hub.c -o build/test_center_hub
build/test_center_hub
```

**Files:** `armips/scr_seq/scr_seq_t20_mom_script0.s`, `tools/patch_scr_seq_t20_mom.py` (`2_845`), `src/center_hub.c`, `scripts/dev/verify_start_city_patch.py`, `scripts/dev/verify_t20_mom_patch.py`, `data/text/545.txt`, `armips/include/vars.s`. Init header **618** stays vanilla.

**Bedroom starter:** not used — bedroom scr_seq **846** stays vanilla (**no** `choose_starter`, no OnTransition starter hook). All starter picking is in **Mom script 0** only.

**Change a home door** by checking its outdoor event member, warp index, coordinates, original interior header, and the reciprocal interior exit in `build/a032_vanilla`. Update **`sHomeDoors`**, **`EXPECTED_DOORS`**, and the expected exits in `scripts/dev/test_center_hub.c`. Verify that member **060** still has exactly two warps.

**Dialogue:** Mom intro uses bank **545** strings **0–1**. Slot **1** routes to savings after the cutscene. Fanfares and flags unlock the touch menu during the intro.

**Note:** Test with **new saves** after ROM changes. Story hooks (Elm, rival) still vanilla until Phase 4.

---

## Story flag range sweep (dev)

**Purpose:** find which pret **story flag** (decimal **100–399**, `armips/include/flags.s`) gates some vanilla check — without guessing one flag at a time. First use case: [Mart Poké Ball](#mart-poké-ball) (`InitMartUI` hides `ITEM_POKE_BALL` until a story flag is set).

**Toggles** (`include/config.h`):

| Define | Role |
| ------ | ---- |
| `OPENWORLD_STORY_FLAG_SWEEP` | When defined, Mom intro loops `setflagvar` over an inclusive range (skips normal `FLAG_UNK_09A` mart grant). |
| `OPENWORLD_STORY_FLAG_SWEEP_START` | First flag index (decimal). |
| `OPENWORLD_STORY_FLAG_SWEEP_END` | Last flag index (decimal). |

**Implementation:** `armips/scr_seq/scr_seq_t20_mom_script0.s` (loop at the end of the starting grants); `tools/patch_scr_seq_t20_mom.py` reads `config.h` and passes armips `-equ` values when assembling script **0**. Rebuild scr_seq / full ROM after changing the range.

**Workflow:** bisect `[START, END]` on **throwaway saves** (setting many flags breaks world state). When the minimal flag is known, add a single `setflag` in Mom intro (or the right script), **undef** `OPENWORLD_STORY_FLAG_SWEEP`, and document the flag in [HGSS-STORY-FLAGS.md](HGSS-STORY-FLAGS.md).

**Not runtime config:** the `.nds` does not read an external file; only build-time `config.h` (or future patcher-side cfg) controls the range.

---

## Magnet Train (Goldenrod ↔ Saffron)

**Toggle:** same `OPENWORLD_STORY_SKIP_AND_STARTING_ITEMS` gate as Mom grants.

**Assumption:** Pass (`ITEM_PASS` 480) and S.S. Ticket (`ITEM_SS_TICKET` 456) already in bag from Mom; coord gates keep vanilla `HasItem ITEM_PASS` (passes). No Copycat / power-plant story required.

**Members patched:**

| Member | Map | What changed |
|--------|-----|--------------|
| **893** | `T25R0501` Goldenrod station 1F | OnTransition **006**, OnInit **005**, policeman **000** — `FLAG_RESTORED_POWER` (280) gates → unconditional branch to “power restored” path |
| **834** | `T11R0601` Saffron station 1F | Same for **006** / **005** / **000**, plus NPC **001** (weekday-flavour line gated on power) |

**Ride scripts (895 / 836):** unchanged — no power or ticket checks; only play ride animation after coord gate sets boarding vars.

**Patch style.** Patch the non-sequential table in place. Both stations bypass the power checks (flag **280**) and take the regular boarding dialogue branch (flag **291**) even on the first ride. The regular branch rejoins the Pass check.

**Copycat.** `scripts/build/patch_saffron.py` retains the original transformations and movement routines in member **841**. Flag **281** records the request and **1350** records the Mind Plate. The room and Fan Club use doll hide flags **763** and **764**. The new Fan Club member interaction in **782** leaves Steven’s variable **0x4130** and hide flag **765** alone. Copycat checks Plate capacity before taking the Lost Item. The Pass remains with the player throughout.

**Files:** `tools/patch_scr_seq_train.py` (`2_893`, `2_834` in narcs.mk), `scripts/dev/verify_train_patch.py`, `scripts/dev/scan_train_power.py`.

**Verify:** `make scr_seq_clean && make test.nds -j24`, then `python scripts/dev/verify_train_patch.py`. In-game: new save → Mom intro → Goldenrod or Saffron station → policeman allows platform → pass coord gate → board train.

**Gotcha:** map header IDs ≠ scr_seq members (`MAP_T25R0501` / `MAP_T11R0601` vs **893** / **834**).

---

## Route 4 ledge boost (Cerulean → Mt Moon)

**Status:** **verified in-game** (Aug 2026). NPC **(1270, 118)** / landing **(1270, 116)** — no coordinate tuning needed.

**Goal:** one-way paid bypass below the Cerulean-side ledge — blackbelt + Machoke boost you up 2 tiles for **$100** (same flow as Route 42 ferry, single shore).

**IDs:** [Field map IDs](#field-map-ids-dont-mix-them-up) — Route 4: header **12**, zone_event **009**, scr_seq **178**, msg **328** (not member **178** on zone_event).

No outdoor-matrix duplicate for Route 4 object coords (unlike Mahogany / Route 44).

### Coordinates (verified)

| Constant | Value | File |
|----------|-------|------|
| NPC tile | **(1270, 118)** facing **south** (sprite **344** blackbelt) | `tools/patch_zone_event_r04_boost.py` |
| Machoke companion | **(1269, 118)** (sprite **1014** static Machoke) | same |
| Landing tile | **(1270, 116)** — 2 north of NPC | same + `armips/scr_seq/scr_seq_r04_boost.s` (`LAND_X` / `LAND_Z`) |
| Object ids | **4** (blackbelt), **5** (Machoke) | zone_event patch |
| scr_seq slot | **1** → scriptId **2** | scr_seq patch |

### Files

| File | Role |
|------|------|
| `armips/scr_seq/scr_seq_r04_boost.s` | Paid warp script |
| `tools/patch_scr_seq_r04_boost.py` | Append slot to **2_178** |
| `tools/patch_zone_event_r04_boost.py` | Object on **2_009** |
| `data/text/328.txt` | Trainer tips (0) + boost lines (1–4) |
| `scripts/dev/verify_r04_boost.py` | Post-build check |
| `scripts/dev/find_r04_coords.py` | Recon helper for world `(x,z)` |

**Verify:** `make scr_seq_clean && make test.nds -j24`, then `python scripts/dev/verify_r04_boost.py`.

---

## Olivine Secret Medicine (Jasmine)

**Goal:** Heal Ampharos without a Cianwood fetch. Buy Secret Medicine locally, use it at the Lighthouse.

**Mart:** Olivine Poké Mart **second clerk** (`std_special_mart`, `VAR_SPECIAL_x8004 = 10`) → `sOlivineMart` in `src/field/mart.c`. Full mart layout: [Mart expansion](#mart-expansion-srcfieldmartc). With `MART_EXPANSION`, the first clerk uses badge-tier `ScrCmd_MartBuy` and ignores city extras.

### Mart Poké Ball

Vanilla **`InitMartUI`** drops **`ITEM_POKE_BALL` (4)** from buy lists while Great/Ultra and other stock still show until a pret **story flag** is set.

**Verified (Sep 2026):** **`FLAG_UNK_09A` (154)** alone restores shop Poké Balls. Mom intro sets it with Pokégear / UI unlocks (`scr_seq_t20_mom_script0.s`). Not **`FLAG_MET_PASSERBY_BOY` (153)**, **`FLAG_UNK_0B5` (181)**, or **`FLAG_UNK_15D` (349)** alone. Found via [story flag sweep](#story-flag-range-sweep-dev) (151–156 bracket). Pret name only — vanilla trigger still TBD; index [HGSS-STORY-FLAGS.md](HGSS-STORY-FLAGS.md).

**Price:** `ITEM_SECRET_MEDICINE` buy price **¥500** in `data/itemdata/itemdata.c`. The Cianwood pharmacy now goes straight to its shop. `patch_cianwood_rewards.py` skips the free medicine handoff in script member **881**.

**Lighthouse gate:** Vanilla `scr_seq` member **66** (`D27R0107`) only offers the medicine scene when **`FLAG_GOT_SECRETPOTION`** (185) is set — buying the item alone is not enough. **`Bag_AddItem`** sets that flag when `ITEM_SECRET_MEDICINE` (464) is added (mart purchase or pharmacy).

**IDs:** map header `MAP_D27R0107` = 225; scr_seq member **66**; Olivine mart scr_seq **912** (`T26FS0101`).

**Verify in-game:** Olivine Mart → second clerk → buy Secret Medicine → Lighthouse top → Jasmine uses medicine on Ampharos → Gym.

**Iron Plate:** The Lighthouse exterior ledge uses zone_event member **207**. `patch_olivine_story.py` replaces its existing pickup with flag **1358** and standard pickup script **7058**. The patch sets item **313** in member **141**, slot **58**. Keep the plate on this ledge for the stair route through the Lighthouse. An earlier attempt to deliver it from Amphy crashed during interaction.

**Text:** Lighthouse dialogue in `data/text/094.txt` (msg bank **094**, map `D27R0107`). Edits lines 0–1 (local mart hint) and 3 (item name).

**Lighthouse trap (medicine before Jasmine door):** vanilla `scr_seq` **66** slot **0** jumps straight to the heal scene when **`FLAG_GOT_SECRETPOTION`** (185) is set, skipping the door beat that sets **`FLAG_UNK_1D8`** (472). Mom intro sets post-quest lighthouse state (`VAR_SCENE_LIGHTHOUSE_JASMINE` → **2**, **`FLAG_UNK_1D8`**, **`clearflag FLAG_HIDE_JASMINE_IN_GYM`**, **`clearflag FLAG_HIDE_OLIVINE_GYM_GENTLEMAN/GIRL` (476/477)**, … in `openworld_story_skip_flags.inc`). **`tools/patch_scr_seq_olivine_lighthouse.py`** neutralizes OnLoad door-stop script **4** and fixes the potion **`goto_if`** so medicine no longer skips the scene compare. New saves: battle Jasmine in the Gym without doing the fetch; lighthouse top is optional (healthy Amphy dialogue).

**Olivine Gym gossip NPCs (open follow-up):** map **`MAP_T27GYM0101`** (header **80**) → zone_event member **080** (not scr_seq member **913**). Vanilla **obj 1** script **3** @ **(9, 2)**, **obj 2** script **2** @ **(3, 2)** — msg bank **606** lighthouse flavour. Mom intro clears hide **476/477** so they render like post-fetch vanilla. **`setflag` hide alone still allows invisible-tile talk** (do not rely on flags only). Tried removing objs via zone patch — user still saw ghost dialogue (verify map member **080** in-game before further edits). Proper fix: remove or repoint objs on **080**, and/or NOP scr_seq **913** slots **2–3**, and/or replace **606** strings — see [TODO.md § Olivine Gym gossip NPCs](TODO.md#olivine-gym-lighthouse-gossip-npcs).

---

## Mart expansion (`src/field/mart.c`)

**Toggle:** `#define MART_EXPANSION` in `include/config.h` (on in this fork).

**Design:** [Items-4](DESIGN-ITEMS.md#items-4-shops) (player-facing summary in [CHANGELOG.md](../CHANGELOG.md) § Shops).

### Two clerk models

| Mechanism | Used where | Source |
| --------- | ---------- | ------ |
| **`ScrCmd_MartBuy`** | Goldenrod & Celadon dept **2F** first clerk | Builds list from `sBadgeMart[]` (badge count → `required_badges` threshold). Does **not** merge city-specific extras. |
| **`std_special_mart` + `VAR_SPECIAL_x8004`** | Route/town marts, dept floors, Olivine 2nd clerk | Script picks index → pointer to `u16` array ending in `0xFFFF`. Arrays live in **`src/field/mart.c`**. |

Vanilla **`InitMartUI`** still hides **`ITEM_POKE_BALL`** until **`FLAG_UNK_09A` (154)** — see [Mart Poké Ball](#mart-poké-ball). Mom intro sets that flag.

### Arrays (edit here for stock changes)

| Symbol | Role |
| ------ | ---- |
| `sBadgeMart[]` | Badge-gated balls, repels, berries, TM70, held items |
| `sGoldenrodDepartment*` / `sCeladonDepartment*` | Dept store floors (berries, TMs, vitamins, stones, etc.) |
| `sGoldenrodHerbs[]` | Goldenrod herb clerk → EV-reduction berries |
| `sOlivineMart[]` | Olivine **second** clerk — Secret Medicine + specialty |
| `sCherrygroveCityMart[]`, `sVioletCityMart[]`, … | Per-city specialty shelves |
| `sCianwoodPharmacy[]` | Cianwood shop clerk (not healing stock) |
| `sIndigoPlateau[]` | Indigo mart |
| `sMtMoonSquare[]`, `sMahoganyPreRocketHideout[]`, `sMahoganyPostRocketHideout[]` | Route specials |

**Scr_seq wiring:** each map’s mart script sets `VAR_SPECIAL_x8004` to the index expected by the engine hook (Olivine **10** → `sOlivineMart` — see [Olivine Secret Medicine](#olivine-secret-medicine-jasmine)). When adding a new list, repoint the script constant and rebuild.

**Verify:** build ROM → sample Goldenrod/Celadon dept floors (both clerks), one town specialty mart, badge-gated 2F shelf at 0 vs 8 badges.

**Saffron second clerk:** restored — [KB-18](#kb-18--saffron-mart-second-clerk-vanished). Do not delete objects on zone member **365**.

---

## Hidden Power type from Plates

**Design** [Hidden Power](DESIGN-WORLD.md#hidden-power) and [Unown collection](DESIGN-WORLD.md#world-6-unown-collection-quest). The Bag’s **Use** action sets Hidden Power’s type on the selected Pokémon. All 17 typed Plates work, including Pixie Plate, and remain in the Bag. Press **A** on the result to return to the Bag. A later Plate replaces the previous choice.

**Held Plate damage.** `src/individual/CalcBaseDamage.c` uses `HeldItemPowerUpTable` to match the held item's effect to the move's type. The 17 typed Plate effects select **5530/4096** (approximately **1.35×**) for the base-power modifier. Ordinary type boosters still use **4915/4096** (approximately **1.20×**). This path reads the held effect and type match. Changing the item data's `holdEffectParam` does not change this multiplier.

- **Bag and messages.** Plate entries in `data/itemdata/itemdata.c` use field-use slot 33, the party picker shared with Mints. `src/individual/PartyMenu_HandleUseItemOnMon.c` maps Plate IDs to types before generic item consumption. In `src/party_menu.c`, `PartyMenu_WaitForItemResult` also covers the shared “It won’t have any effect” message, including failed Protein use. `PartyMenu_ItemUseFunc_ReuseItem` exits the picker for Plates. Ability Capsule and Patch confirmations wait through the separate overlay 94 hook at `0x021E5AB6`. Successful Protein, Mint, Pomeg Berry, PP Up, and Rare Candy retain their existing message timing.
- **Saved Pokémon.** `PokemonDataBlockA` stores `MON_DATA_HIDDEN_POWER_TYPE` in five bits of the existing experience word. Zero selects the IV formula. The normal boxed data accessors handle encryption and the checksum. The party and boxed record sizes are unchanged.
- **Battle and type displays.** `CalcHiddenPowerParams` supplies the battle script’s type and keeps the Unown-based 60–100 base power. `GetDynamicMoveType` reads the same saved override for battle calculations. The Fight menu uses that resolver for its bitmap and sprite type icons through the overlay 12 hooks at `0x022688D8` and `0x02268B2C`. The bitmap cache refreshes Hidden Power even when the move ID is unchanged, since two Pokémon can have different types for the same move. The battle party screen and regular summary use the boxed type reader, and field command 670 uses the override when its native type check applies.

**Verification.** The Dec 1 ROM build passed compiled checks for all 17 Plate types and the IV fallback, including the packed Fight-menu hooks, the Bag return after A, and retention through a boxed-record copy. Still to check in-game are the rendered icon, switching between two Pokémon with different Hidden Power types, and applying a Plate on an older save followed by a save and reload.

## Trade-item evolution (use on Pokémon)

**Design:** [Items-3 § Trade evolutions — with held item](DESIGN-ITEMS.md#with-a-held-item) — use the held item **on** the Pokémon (like a stone), no trade required.

**Status:** verified in-game Sep 2026.

- **Trade + held item** — use the item on the Pokémon (Metal Coat, Up-Grade, …); see table below.
- **Trade, no item** — use **Linking Cord** (`ITEM_LINKING_CORD`) like a stone; extra `EVO_STONE` + `ITEM_LINKING_CORD` rows in `data/Evolutions.c` (Kadabra, Machoke, Graveler, Haunter, …).
- **Marts (Linking Cord):** first slot — Goldenrod dept **2F lower** (`sGoldenrodDepartmentLower2F`), Celadon dept **4F** (`sCeladonDepartment4F`); price **¥8000** (itemdata).

### How it works

| Layer | File | Change |
| ----- | ---- | ------ |
| Evolution check | `src/individual/GetMonEvolutionInternal.c` | In `EVOCTX_ITEM_USE` / `EVOCTX_ITEM_CHECK`, `EVO_TRADE_ITEM` matches when `usedItem == param` (direct use). Link Cable + held item still works as fallback. |
| Item usability | `data/itemdata/itemdata.c` | Trade-evo held items get `fieldUseFunc = 20`, `partyUse = 1`, `evolve = TRUE` (same as stones). |
| Evolution data | `data/Evolutions.c` | Unchanged — still `EVO_TRADE_ITEM` rows (Metal Coat → Scizor, Up-Grade → Porygon2, …). |

**Items patched:** King's Rock, Metal Coat, Dragon Scale, Protector, Electirizer, Magmarizer, Up-Grade, Dubious Disc, Reaper Cloth, DeepSea Tooth/Scale, Prism Scale.

**Verify in-game:** buy Metal Coat (Olivine) → use on Scyther → Scizor; Up-Grade (Saffron) on Porygon → Porygon2. Wrong species should show “no effect” like stones.

**Not covered:** `EVO_TRADE_SPECIFIC_MON` (Shelmet/Karrablast). Plain trade lines use **Linking Cord** ([Items-3](DESIGN-ITEMS.md#items-3-evolution-methods-trade--stones)).

---

## Game Corner TM prizes

**Design:** [Items-2 § Game Corner TMs](DESIGN-ITEMS.md#game-corner-tms) — renewable coin-purchased TMs at both Game Corners.

International HGSS prize menus are **hardcoded scr_seq** (not the unused `sDPPlGameCornerPrizeMap` table from pret’s `scrcmd_dppl_prizes.c`). Each prize block embeds an item id and a coin cost. Submenus: **6 TMs + Cancel**, **4 held items + Cancel**, **3 Pokémon + Cancel**.

| Corner | Pokémon prizes (menu order) |
| ------ | ----------------------------- |
| Goldenrod | Tyrogue, Smeargle, Rotom |
| Celadon | Castform, Eevee, Porygon |

| Corner | Map | scr_seq member | Text bank |
| ------ | --- | -------------- | --------- |
| **Goldenrod** prize clerks | `T25SP0101` | **910** (`2_910`) | **603** (`data/text/603.txt`) — TM menu lines **15–20** (indices 14–19) |
| **Celadon** prize clerks | `T07R0501` (prize building beside the Game Corner) | **804** (`2_804`) | **509** (`data/text/509.txt`) — TM menu lines **24–29** |

**Not** the Voltorb Flip floor (`T07SP0101` → scr_seq **806**).

### TM lists

| Corner | TMs (menu order) |
| ------ | ---------------- |
| Goldenrod | TM43 Secret Power, TM44 Rest, TM46 Thief, TM64 Explosion, TM83 Natural Gift, TM90 Substitute |
| Celadon | TM41 Torment, TM49 Snatch, TM58 Endure, TM67 Recycle, TM82 Sleep Talk |

| Corner | Held items (menu order) |
| ------ | ----------------------- |
| Goldenrod | Quick Claw, Metronome, Wide Lens, Bright Powder |
| Celadon | Focus Band, Zoom Lens, Scope Lens, Amulet Coin |

**Coin costs:** All Game Corner TMs cost 100 Coins. Both cities display held items at 300/400/500/750 and Pokémon at 250/500/750. The patcher sorts complete menu entries with their return values, keeping the original purchase branches in place. Both version-exclusive slots map to Tyrogue, leaving Smeargle on the 500-Coin Dratini branch. Update both the balance checks and deductions in `tools/patch_scr_seq_game_corner.py` and the matching text labels when adjusting prices.

### Files

| File | Role |
| ---- | ---- |
| `tools/patch_scr_seq_game_corner.py` | Item-id, coin-cost, species-variable, and prize-level `u16` patches in `2_910` / `2_804` after vanilla extract |
| `scripts/build/verify_game_corner_patch.py` | Patched item ids, costs, species, level 10 prize commands, PC delivery branches, menu order and protected Goldenrod jumps |
| `data/text/603.txt`, `data/text/509.txt` | Prize menu labels (TMs, held items, Pokémon) |

**Build:** wired in `narcs.mk` after gym scr_seq patches.

**Verify in-game:** Coin Case → Goldenrod Game Corner → right-hand clerk → TM, held-item, and Pokémon submenus; Celadon prize clerk beside the Game Corner → same lists (different corner).

### Pokémon prize levels and script safety

**Bill’s Goldenrod house.** Header **665** runs script 4 of member **892** on entry to reproduce the Ecruteak Center state. It clears hide flag **574** and sets **0x410D** to 1 for the family. Gift flag **149** stays independent of the rooftop Eevee. The full-party branch uses command 41 and skips the party nickname screen. Command 41 calls GiveMonWithStorage and returns 0 for failure, 1 for party delivery or 2 for PC delivery.

**Celadon Condominiums.** The Sound Designer gives GB Sounds on first contact. The rooftop Poké Ball at (15, 1) beside the east railing gives a level 10 Eevee and sets flag 1348 only after command 41 confirms party or PC delivery. The Spell Tag story checks the scaled clock through command 40. Flags 1346 and 1347 record the Erika/Jasmine and Falkner/Janine conversations independently of phone contacts. Each requires both participants’ badges and leaves the first leader available for photos.

**Prize delivery:** Both clerks store the species in variable **0x4002**. The patcher bypasses the six-member rejection and replaces vanilla GiveMon at **2744** (910) and **2359** (804) with a jump to command **42**. GiveMonWithStorage returns 0 for failure without charge, 1 for party or 2 for PC. Both successes enter the original deduction logic. Offsets precede the Goldenrod seller script table expansion.

**Celadon false party-full fix (formerly KB-15; user-tested Nov 16, 2026):** the coin-cost patch at **2209** mistook bytes **05 0D** for price **3333**. Those bytes are actually the conditional-branch condition **5** and the first byte of relative jump **13**, immediately after the party-count comparison against six. Writing **50** corrupted the branch that skips the full-party message. Remove this cost entry; the real 3333-Coin comparison and deduction operands are at **2284** and **2402**. A species patch at **2359** also mistook the GiveMon opcode **137** for Porygon and replaced the command with **351**; remove that entry too. Castform is selected by the species-variable assignment at **2189**.

**Goldenrod control-flow cleanup:** remove species entries at **2621**, **2657**, **2693**, and **2814**. Their vanilla values **23 / 23 / 23 / 27** are relative jump offsets, not species operands. Goldenrod purchases appeared fine in the user's initial test; these were additional confirmed bytecode errors, not the confirmed source of the Celadon symptom.

**Guard against recurrence:** a matching numeric value alone does not prove an offset is an item, price, or species operand. `validate_pokemon_flow` checks the storage branches, menu entries and the four protected Goldenrod jumps. The patcher and build verifier both call it. Verification passed on the rebuilt scripts; the user confirmed the playable fix and level change. Existing saves work; reload the rebuilt `test.nds` in DeSmuME.

**Coin income:** Voltorb Flip, Pay Day, Amulet Coin and the two exchange clerks. Field command **43** handles sales of 50 or 500 Coins at ¥10 each, checking available Coins and wallet space before updating either balance.

**Changing TMs later:** edit replacement tables in `patch_scr_seq_game_corner.py`, update menu strings in the text banks (keep `{CURSOR_X …}` padding if renaming), rebuild.

---

## Overlay 129 — engine code budget

### Overlay architecture and inspecting actual memory use

Vanilla HGSS supplies overlay IDs **0–128**. This build adds **129–155**. Overlay **129** is the resident extension and the default destination for root `src/` custom code. Overlay **130** extends battle and **131** extends field execution. The loader switches between the two extensions as the game changes context. `src/overlay.c` defines linked-overlay loading and cleanup.

Most individual services reuse **0x023C0400–0x023C2400**. A resident wrapper loads the service, calls it, and unloads only overlays it owns. Audit nested calls and keep persistent state and callbacks resident. An overlapping load can be rejected while the caller is still running. Overlays **134**, **142**, **146**, and **147** use other regions. See [Evolution-service overlay relocation](#evolution-service-overlay-relocation) for an example of handling alternate placements and load ownership.

Overlay **139** (`BattleFormChangeCheck`) starts at **0x023C1900** so overlay **136** can call it while 136 is still active in the low slot. Its wrapper continues to unload and restore vanilla overlay **6**. Both extension overlays **130 and 131** start at **0x023C2400** and share the same allocation up to **0x023D3000**. Overlay **129** starts there and occupies **52 KiB** through **0x023E0000**, including the 96-byte Trainer AI prefix and the fixed Dream Ball reservation at **0x023DFF00**. The older size measurements below describe earlier layouts.

**December 7 packed baseline.** Overlay **129** contains **36,872 B** of linked payload and has **16,024 B** free before Dream Ball, a gain of **12 KiB** from the rebase. Overlay **130** uses **67,004 B** and has **1,604 B** free. Overlay **131** uses **51,636 B** and has **16,972 B** free. Overlay **136** ends at **0x023C17A0**, leaving **352 B** below 139. Overlay **139** ends at **0x023C2210**. Overlay **138** is the longest service and ends at **0x023C22AC**, leaving **340 B** before the extensions. The linker limits 136 to its range below 139, and the packer checks the service ranges against the extension start.

**Workers 153–155.** All three start at **0x023C0400** and load around synchronous calls. **153** handles held-item activation, status recovery, and Fling. **154** prepares KO and capture EXP and awards Pickup and Honey Gather items. It unloads before the vanilla EXP task runs, and EXP continuation state stays in 130. **155** handles Research Society reward availability and redemption. Its typed resident imports preserve Thumb mode on calls such as `GiveMonWithStorage`. Overlay 154's `PickupAbility_Roll` call uses `LONG_CALL` for the same reason.

**Rebase verification.** `python scripts/dev/verify_resident_layout.py` checks the packed ranges, Trainer AI branches, boot-load thunk, and fixed Dream Ball reservation. Field pointer, evolution, Bug-Catching Contest, Apricorn, and Lapras checks passed on the packed ROM. An ARM probe also called 139 through the resident battle wrapper with the 136 payload in RAM and verified that 136 was preserved. The user completed basic in-game battle and UI smoke tests. Broader playtesting is pending. Restart the ROM and load the in-game save when testing a layout change.

Actual ranges are available from the ROM overlay table: **used end = RAM start + initialized code/data size + BSS size**, with end addresses exclusive. These sizes are decompressed RAM footprints, not compressed file sizes, linker capacity or runtime heap usage. `python scripts/dev/dump_overlay_memory.py` exports all entries to `build/overlay_memory_ranges.txt`. `python scripts/dev/build_overlay_viewer.py` generates `build/overlay-memory-viewer.html`, a local browser viewer with address windows, zoom/pan, ID/name filters, code/data versus BSS, descriptions and CSV export. It can also read another local `.nds` directly. Labels and unresolved source hints live in `scripts/dev/overlay_descriptions.json`; unverified vanilla purposes are explicitly unresolved.

Expansion-only measurement before the overlay-152 relocation (see updated sizes below): **129** occupies **0x023D6000–0x023DDCE9** (**31,977 bytes**, **8,983 bytes free** in its **40 KiB** window ending at **0x023E0000**). It previously started at **0x023D8000**, with only **791 bytes free**. The lower **8 KiB** was reclaimed from unused battle/field capacity; no other overlay's initialized data or BSS intersects the expanded resident window among all **152** ARM9 entries. **130** remains at **0x023C4000–0x023D5D38** (**73,016 bytes**), with a new **72 KiB** linker capacity and **712 bytes free**. **131** remains at **0x023C8000–0x023D2886** (**43,142 bytes**), with a new **56 KiB** linker capacity and **14,202 bytes free**. Both linkers now reject growth past **0x023D6000**.

Expansion implementation: `src/linker.ld`, `src/battle/linker.ld`, `src/field/linker.ld`, trainer-AI prefix assembly, field pointer patchers and budget verifiers use the new boundary. The 96-byte prefix is retained; the custom code starts at **0x023D6060**. `make.py` derives the overlay-table load address from the resident linker and all generated imports/hooks are relinked. Root and suboverlay linker scripts are explicit Make dependencies so address/limit changes cannot leave stale binaries. `python scripts/dev/verify_resident_layout.py` checks packed bytes, every ARM9/ARM7 overlay's code/data+BSS against the resident window, battle/field limits, trainer-AI branches into the relocated prefix, and the compiled boot-load thunk followed by resident code execution. Loader filesystem behavior is adapted in that test; it is not a complete emulator boot. Field pointer, evolution, encounter, Bug-Catching Contest, Center hub, actual ARM Apricorn transaction, Abra and Fly regression checks passed. User smoke test passed on Nov 18 after rebuilding: the expanded layout appears to work normally. For future relocations, restart the ROM and load the in-game save, not a pre-relocation emulator save state; smoke-test field/battle/menu transitions and NPC services alongside automated checks.

**Future boundary changes.** Measure both 130 and 131 against the proposed boundary and budget room for battle growth. Check service and ARM9/ARM7 overlay ranges, including BSS. Update the linkers, Trainer AI prefix, field pointer patcher, verifier, and ROM packer together. Keep the Dream Ball reservation at its fixed RAM address, regenerate imports and hooks, rebuild, and repeat the automated and in-game checks.

**Field pickups (overlay 131):** Script command **8** keeps its resident entry in 129 and calls `FieldPickup_FieldRun` through a packed Thumb address while 131 is loaded. Overlay 131 owns ground and hidden pickup weights, fixed-reward exceptions, reward selection, and the bag check and grant. The resident caller passes the shared reward pools, which also feed battle Pickup while the field overlay is absent. If 131 is unavailable, the script receives a failure result. The split saves **364 B** in 129, leaving **6,570 B** before Dream Ball, and grows 131 by **456 B** to **51,428 B**.

**Battle cleanup already applied.** Configure Mega Evolution, Primal Reversion, Z-Moves, Dynamax, and Terastallization in `include/config.h`. The Mega and Primal switches saved **1,200 B** in overlay 130. Disabling the other three mechanics saved another **1,420 B** in 130. Shared form mapping and reversion still serve ordinary alternate forms. Some Mega menu and script support still compiles.

**December 1 battle size audit:** Packed overlay **130** starts at **0x023C4000**, uses **73,540 B**, and ends at **0x023D5F44**, leaving **188 B** below overlay 129. Its largest input objects are battle-script commands (**23,568 B**), shared battle calculators (**20,352 B**), battler state and presentation (**6,825 B**), damage calculations (**4,972 B**), input (**3,996 B**), held items (**3,928 B**), and abilities (**3,740 B**). Named function symbols total **67,274 B**, compared with **4,683 B** of named data. Script commands and the two calculator objects together account for **48,892 B**. For a larger reclaim, audit infrequent, synchronous script handlers for a worker overlay before moving hot damage, Speed, and accuracy paths.

**Mechanic audit (compiled footprints):** Mega/Primal has a prior **1,072 B** removal probe in `mega.c`, another **1,488 B** of dedicated UI symbols outside that file, and **552 B** across the Pursuit and Primal weather handlers before preserving script and ordinary weather behavior. Z-Moves have **142 B** in the list and classifier. Dynamax/Max Moves have **124 B** in named lists and classifiers. Tera has a **60 B** dedicated script command and guards inside seven shared move handlers (**604 B** for those whole handlers), plus branches in core type/STAB/damage logic. The four shared form helpers in 130 occupy **928 B** and are also used by retained forms. Most species-specific Gen V+ form checks live in a separate battle worker, so removing those checks does not reduce 130. Totem behavior is a separate candidate with **444 B** of named symbols in 130. The named footprints do not establish net linked savings.


Overlay gaps are not proof of free RAM. The broad **0x02280000–0x023C0000** gap is absent from the overlay table, but dynamic heap allocations and other memory users are not shown there; the current heap-3 size at ARM9 **0x020F62BC** is **0x110000 bytes**. Its precise runtime bounds have not been traced. Above 129, **0x023E0000** is also the SDK's initial ARM9 main-arena upper bound; absence of overlays between there and **0x02400000** does not establish reclaimable space. Heap/system/ARM7 reservations need a separate audit before using either apparent gap.

HG-Engine packs most **custom C/asm** into **overlay 129** (vanilla slot **129**, file `base/overlay/overlay_0129.bin`). This fork also uses the **field overlay** (`src/field/`, overlay **131** in `src/field/linker.ld`) for large **read-only tables**. The two share overlapping **ARM9 load addresses** — growing one without a plan can break the other.

### Wild encounter generation service (overlay 152)

Runtime wild generation now uses **overlay 152**, linked at **0x023C0400** with capacity **0x3C00** (15 KiB), through `include/encounter_overlay.h`. `src/encounter/` contains ecology species selection, distance-based caps, level/stage evolution/devolution and gender corrections, held-item rolls, final species/form/OT/ability/moves setup, normal wild creation and the Bug-Catching Contest implementation. The former root implementation files are breadcrumbs; their public entry points now live in `src/encounter_dispatch.c`. Older recipes naming these implementations in 129 describe the pre-relocation layout; ARM9/overlay hooks still target resident wrappers, never unloaded worker addresses.

Every resident wrapper synchronously opens the service, calls a typed API-table member, and unloads only an instance it loaded. Nested calls borrow a loaded 152 and leave it resident for their owner. The table begins with an ABI magic followed by Thumb function pointers; its load address is **data**, not an executable entry. Failed loads do not evict other occupants of the shared region; whole-mon generation returns failure before creating a placeholder. Trainer/Frontier held-item calls return before loading the service. Cache preparation and the final generation may be separate short loads. No callback, task or persistent pointer into 152 is retained after return; the field-to-battle transition remains in native/resident code and begins after the generation call returns. Keep any future asynchronous work outside this service lifetime.

**Gym Leader hints:** Script commands **11–25** keep their existing IDs and variable protocol. The resident script dispatcher opens 152, invokes its typed Gym hint entry and closes only an instance it owns. Overlay 152 owns the candidate lists, research/fossil/Game Corner routing, encounter lookup, and badge hints. Wild-location requests can still refresh the persistent ecology state through the resident routine before searching. A failed worker load reports no hint. The relocation saves **1,328 B** in the link for 129, bringing its headroom before the fixed Dream Ball reservation to **4,938 B**. Overlay 152 grows from **6,198 B** to **7,352 B**. Run `python scripts/dev/verify_encounter_overlay.py` to exercise the compiled dispatcher and hint routes with native adapters.

Persistent state stays outside 152: field-table address bindings and compatibility-view/session storage are in resident code/heap, cap/location debug state uses the resident tail, and large encounter/evolution/held-item tables remain in 131. Mom's ecology world generation still runs in 131 and is unchanged. Safari Zone, roamers and scripted encounters retain their previous coverage; this relocation adds no new encounter methods. The native encounter hooks and seven-argument ABIs, RNG ordering and Pokémon algorithms are preserved.

`overlays.mk` gives 152 its own import build. `scripts/build/gen_overlay_imports.py` reads the actual resident and worker ELF symbol tables, emits only needed imports with proper function/object metadata, and excludes worker definitions. This preserves Thumb state for direct BL/compiler-helper calls and exact addresses for data such as `gEcologyCompatView`; plain numeric linker aliases or treating every text-section symbol as a function can corrupt these. Worker functions receive private `Encounter_` names through `include/encounter_overlay_aliases.h`, so `make.py` cannot resolve existing hooks to transient worker implementations. The generic C compile recipe defers `CFLAGS` expansion until target execution so the worker's pointer-table mode and private aliases apply. Normal automatic packing adds the new overlay-table entry and file.

Measured relocation: 152 uses **3,988 bytes**; 129 decreases from **31,977 to 29,057 bytes**, recovering **2,920 bytes net** and leaving **11,903 bytes free** in its expanded 40 KiB window. Run `python scripts/dev/verify_encounter_overlay.py` for packed API/imports, actual ARM ecology/level/stage/held-item/finalization execution with deterministic native adapters, all seven methods, seven-argument entry points, lead preservation, contest Repel rejection, allocation failure, borrowed ownership, conflicting-load preservation and poisoned-code-after-unload checks. Existing field pointer, stage distribution, contest roster/hooks, resident layout, encounter-hook, evolution, Center, Abra and Fly checks also apply. The user reported the rebuilt ROM working in an in-game smoke test on **Nov 18, 2026**, after the relocation. Individual methods were not separately logged as manually verified. For future changes, reload the ROM from an in-game save and use grass, Surf, fishing rods, Rock Smash/Headbutt, catching, consecutive encounters and contest entry/judging as the regression checklist. Automated adapters do not replace this field-to-battle transition smoke test. No new save format is introduced.

**Commit outcome:** runtime encounter-generation relocation is implemented, rebuilt and user smoke-tested. Keep Mom's world-generation path separate from this service. Future encounter-only additions can live in 152 while they remain synchronous and fit its shared region; retain resident entry wrappers, the typed-import build, ownership checks and permanent storage for any state that survives a call. Do not keep 152 loaded across battle startup or load another overlapping service from a still-running worker.

### Memory map (ARM9)

| Overlay | Linker | Load origin | Size (linker) | What links here |
|---------|--------|-------------|---------------|-----------------|
| **129** | `src/linker.ld` | `0x023D6000 + 0x60` | `0xA000 − 0x60` (**40 KiB** total window) | All `src/*.c` + `asm/*.s` → `build/linked.o` → `build/output.bin` |
| **Field (131)** | `src/field/linker.ld` | `0x023C8000` | `0xE000` (**56 KiB**) | All `src/field/*.c` → `build/field_linked.o` (evo tables, wild cap matrix, …) |

Field capacity spans `0x023C8000`–`0x023D6000`; battle capacity spans `0x023C4000`–`0x023D6000`. Resident overlay **129** occupies `0x023D6000`–`0x023E0000`. Do not extend either contextual overlay into the resident window; linker limits and packed-ROM checks enforce this boundary.

### Hard limit

- **129 code blob:** `build/output.bin` must stay within **40,864 bytes** (`0xA000 - 0x60`, matching `LENGTH` in `src/linker.ld`). The complete overlay has a **40 KiB** window, including the **96-byte** prefix before the custom blob.
- **Check after `make`:** `wc -c build/output.bin` (PowerShell: `(Get-Item build/output.bin).Length`). Re-check whenever you add root `src/*.c` logic, big `.rodata`, or new asm in `asm/`. The **Nov 16, 2026** cleanup build uses **29,649 bytes**, leaving **3,023 bytes**; remeasure after subsequent changes.
- **Pack into ROM:** `scripts/build/make.py` writes `output.bin` into `overlay_0129.bin` at **`OFFSET_START_IN_129 = 0x60`** (matches the `+ 0x60` in `src/linker.ld`). Do not change one without the other.

### Where to put new data

| Need | Prefer |
|------|--------|
| Large static tables (arrays, generated cap/evo data) | **`src/field/`** — link into field overlay rodata |
| Runtime access from overlay 129 | **`u32 SomeTableFieldAddr`** in root `src/` + **`scripts/build/patch_level_up_evo_addrs.py`** patches the pointer into `build/output.bin` after link (symbols in field ELF, slot in overlay ELF) |
| Small constants / hot path code | Root **`src/`** / **`asm/`** if budget allows |
| Cross-battle scratch | See the [resident scratch layout](#resident-scratch) in overlay 129. |

**Working examples (data pointers only):** `LevelUpEvoTablesFieldAddr`, `SyntheticEvoEdgesFieldAddr`, `WildLevelCapsFieldAddr` in `src/wild_level_caps.c` → tables in `src/field/level_up_evo_tables.c`, `synthetic_evo_edges_data.c`, `wild_level_caps_data.c`. Wild berry hold: **`WildSpeciesHeldCommonFieldAddr`** / **`WildSpeciesHeldRareFieldAddr`** in `src/wild_berry_hold.c` → `src/field/wild_species_held_items.c`.

**129 budget (Oct 2026):** With ecology PoC + berry hold in 129, measure **`wc -c build/output.bin`** (~**31 KiB** / 32 KiB). **`src/fishing_rod.c`** uses a **heap** family table (not a static array in 129 BSS) — required for link after ecology landed.

**Anti-patterns:**

- Linking multi-kilobyte `.rodata` into root `src/` (bloats `output.bin` fast).
- Reserving field space with a linker hole that pushes field content into **`0x023D6000+`** (clobbered 129 in past experiments).
- Hooks that assume field overlay layout without using patched pointers (129 reloads; field addresses move per build).
- **Calling field overlay functions from 129** via a patched function pointer ([KB-11](#kb-11--undefined-instruction-from-overlay-129--field-code-calls)).
- **`armips/asm/syntheticoverlay.s`** experiments (async overlay **129** load / skipping the hooked prologue) — caused early boot **`0x02000F64`** ARM/Thumb faults on test builds; keep vanilla load unless actively debugging boot.

**Failed approach (home warps):** mid/tail hook on `Field_InitMapEvents` inside overlay 129 — overlap / wrong thunk; abandoned ([failed approaches](#failed-approaches-save-future-dev-time)).

### Hooks and symbols

- **`hooks` / `armhooks`:** `make.py` resolves symbols from `build/linked.o` and each `build/<subdir>_linked.o` (field first in the list) when inserting branches into ARM9 or overlay files.
- **129-only logic** often lives in `asm/other_hook.s` (e.g. wild encounter species hook) calling into `src/wild_level_caps.c` (`-DOVERLAY129` on that translation unit only).

### November 2026 space cleanup

**Measured full builds, Nov 16, 2026:** `build/output.bin` went from **31,541** to **30,057 bytes** after unused-mechanic cleanup, shared location resolution, and battle-table relocation (**1,484 bytes recovered**). The bag/summary refactors then reduced it to **29,649 bytes** (**408 more bytes**, **1,892 bytes total recovered**). Remaining custom-blob capacity is **3,023 bytes**. These are linked binary sizes, not source-line counts; isolated probe savings need not add exactly because of compiler decisions and alignment.

**Unused helpers commented out:** `BufferItemNameGiveItem` (`src/message.c`), `GetGenesectType`, `ChangePartyPokemonToFormSwapMove`, `GenerateShinyPIDKeepSubstructuresIntact` (`src/pokemon.c`), `QMul64_RoundDown` (`src/qmath64.c`), and `EcologyGetGenDebugStage` (`src/ecology_script.c`). Their definitions are retained for reference, excluded from compilation; header declarations alone allocate no code. Inspection included C/asm references, `hooks`, `routinepointers`, and ELF references: absence of a C caller alone does not make a ROM hook unused.

**Unused later-species mechanics commented out:** Genesect held-item/form handling (including its branch in `src/individual/BattleFormChangeCheck.c`); Deerling/Sawsbuck seasonal helpers and their callers; Kyurem/Zacian/Zamazenta move-remapping helper and callers; Reveal Glass, DNA Splicers, Nectar, and fusion-specific party-menu handling. Relevant files are `src/pokemon.c`, `src/item.c`, and `src/individual/PartyMenu_HandleUseItemOnMon.c`. The seasonal function bodies/callers are commented out independently of the `IMPLEMENT_SEASONS` toggle. This is a targeted cleanup, not a blanket removal of every post-Gen-4 feature.

**Preserve shared Gen-4 and item behavior:** Arceus plates, Giratina forms, Shaymin/Gracidea and nighttime reversion, Rotom Catalog, Ability Capsule/Patch, and mints retain their handling. `partyMenuSignal` still supports ability/mint messages; do not remove it as supposedly fusion-only. `PokeListProc_End_Extend` remains as a forwarding shim to vanilla `PokeListProc_End` for the existing routine-pointer target, with its fusion party-count adjustment commented out. Save-layout fields for stored fusion mons remain allocated; do not shrink the save structure as part of this code cleanup.

**Item-use index stability:** `sNewItemFieldUseFuncs` in `src/item.c` keeps six slots in this order: disabled Reveal Glass (`NULL`), disabled DNA Splicers (`NULL`), Ability Capsule, Mint, disabled Nectar (`NULL`), Rotom Catalog. Keep the disabled slots as `{ NULL, NULL, NULL }`; deleting rows shifts the indices encoded in item data. The NULL placeholders themselves save no array space: removing the referenced handler bodies provides the saving. The seven disabled handler definitions are grouped under `// Unused: retained for reference; commented out to save space in overlay 129.` and an explicit preservation note. Do not delete that note or those retained functions.

**Bottle Caps (overlay 149):** The party-item worker opens the regular stat picker or Gold Bottle Cap preview, applies the chosen IV change, and closes the menu on confirm or cancel. Resident 129 stores the menu actions and result callbacks and loads 149 only around each worker call. The shared overlay address can be reused between menu frames. The link moved **1,268 B** out of 129, leaving **6,206 B** before Dream Ball, and brought 149 from **1,652 B** to **2,910 B**. Run `python scripts/dev/verify_bottle_caps_arm.py` to exercise the packed worker and resident callbacks with native adapters.

**Shared map resolution:** `src/encounter_location.c` / `include/encounter_location.h` now provide `EncounterResolveFieldSystem` and `EncounterResolveMapId` to ecology encounters and wild level caps. The former prefers `gFieldSysPtr`, then `sPersistFieldSysPtr`; the latter first reads the current position from `SaveBlock2_get()` local-field save data, then tries the resolved field system's local-field save data, then its `location`. Missing data returns `FALSE`. The old implementations matched before consolidation, and their fallback order is preserved; this matters when field-system pointers are unavailable during battle.

**Battle move-effect table relocation:** the unchanged **432-byte** `move_effect_to_subscripts` array moved from `src/moves.c` (overlay **129**) to `src/battle/move_effect_table.c` (overlay **130**). Its sole consumer is `remap_move_effect_to_subscript_table` in `asm/battle/battle_hooks.s`, also in **130**. The table maps battle move-effect IDs to battle subscripts (status, stat changes, recoil, draining, etc.). Field moves, lead-ability encounter modifiers, fishing bite rates, and wild held-item rolls do not consume this table. In particular, Compound Eyes/item rolls remain in `src/wild_berry_hold.c` on **129**; do not move that runtime logic to unloaded field code (KB-11).

**Bag refactor:** `src/bag.c` uses the small `sPocketOffsets` table with existing `sPocketCounts` for `Bag_GetItemPocket`, `CreateBagView`, and `Bag_GetPocketSlotN`, replacing three repeated switches. Pocket IDs, `BAG_DATA` layout, capacities, and invalid-pocket behavior are preserved. `Bag_TakeItem` resolves the pocket once and delegates removal/compaction to existing `Pocket_TakeItem`, avoiding duplicate logic and a second pocket lookup. The offset entries are byte offsets into the bag, not absolute pointers.

**Summary/nature refactor:** `src/summary.c` prints the five non-HP stat values in a loop, preserving Attack, Defense, Sp. Attack, Sp. Defense, Speed display order. `NatureStatEffect` replaces the **150-byte** nature-effect table: `nature / 5` selects the boosted stat, `nature % 5` the reduced stat, with equal selections cancelling for neutral natures. `windowToStat` maps summary order to nature order (Attack, Defense, Speed, Sp. Attack, Sp. Defense); HP always returns zero. This helper also feeds `ModifyStatByNature`, so preserve equivalence for actual stat calculations as well as summary colors/signs. Mint-aware nature lookup remains unchanged.

**Verification and its limits:** both stages completed Docker `make test.nds -j24` and updated `test.nds`. Offline checks confirmed that the relocated table's **432 compiled bytes** match its source entries, all six patched field addresses match their ELF targets, and packed overlays match the corresponding generated engine/battle binaries. Temporary host C differential checks compared old/new bag pocket addresses, capacities, bounds, view entries, **192 item-removal cases**, and **all 150 nature/stat effects**. Those checks used simulated bags and mocked game calls; they did **not** execute the ROM or validate the UI in DeSmuME. No emulator playtest was performed during this cleanup.

**Playtest coverage:** after reloading the rebuilt ROM, check several consecutive wild/trainer battles with switching and representative move effects (Sleep Powder, Toxic, Swords Dance, Take Down, Giga Drain, Protect, Leech Seed); grass/Surf/fishing/Headbutt/Rock Smash/BCC species and levels across maps and after save reload; bag pockets, item use/removal and compaction; summary raw/EV/IV values, nature colors/signs and mints; Ability Capsule/Patch, Rotom Catalog, Arceus plates, Griseous Orb, and Gracidea/nighttime Shaymin reversion. The lead-ability and held-item systems were not intentionally changed.

**Investigation-only candidates still unimplemented:** local buffers instead of heap allocations in `GetMoveData` and party-menu context creation, byte-sized fishing-family flags, further encounter/learn-move cleanup, and debug-only helper guards. Scratch compile/link probes do not constitute production changes or ROM playtests. Preserve readability and measure the linked blob: caching a repeatedly read value can increase code size even when it reduces runtime work.

### Future systems requiring an overlay 129 budget review

Before implementing any of the following, review the overlay split and measure current `build/output.bin` size. The last measured cleanup build (Nov 16, 2026) leaves **3,023 bytes** out of the **32,672-byte** custom-code allocation; this is shared headroom for all new features, not a separate allowance per system. The estimates below describe likely pressure on overlay 129, not measured byte requirements.

- **[Archive-2 — Unlimited learned moves](DESIGN-ARCHIVE.md#archive-2-unlimited-learned-moves): large potential impact.** Shared Pokémon accessors, move learning, save format, and box storage cross field/battle boundaries. Plan data representation, save compatibility, and overlay residency before implementation; do not assume the full system fits in 129.
- **[Future-8 — Dynamic battle rosters](DESIGN-FUTURE.md#future-8-dynamic-battle-rosters): large potential impact.** Collection access, Pokémon transfers, and shared party assumptions span multiple execution contexts. Plan resident adapters separately from battle roster tracking, AI, and battle UI. Assess RAM and save-storage requirements as well as code size.
- **[World-6 — Unown collection quest](DESIGN-WORLD.md#world-6-unown-collection-quest): moderate potential impact.** Encounter/form selection, collection progress, and collection-dependent stat calculation may extend shared 129 code. Keep location/form lists and other large tables in external data or verified field rodata; battle ability/damage and capture logic should use their appropriate overlays.
- **[Wilds-3 — Encounter stage probabilities and context](DESIGN-WILDS.md#wilds-3-encounter-stage-evolution--devolution): small-to-moderate potential impact.** Wild stage adjustment executes in 129 while trainer generation executes in field code. Extend the shared rules carefully, keep probability tables outside 129, and avoid duplicating large stage-selection implementations.

**Implementation guidance:** keep 129 additions limited to logic that must be available across the required contexts; use field, battle, individual, or explicitly managed overlays for the rest. Do not enlarge the linker window into another overlay's load region, or call unloaded field code from encounter hooks (see [KB-11](#kb-11--undefined-instruction-from-overlay-129--field-code-calls)). Check both code and data residency, measure linked-size changes incrementally, and finish ROM-affecting work with the full playable-ROM build. A successful link or size check does not replace in-game testing.

### Related docs

- Wild distance caps pipeline (uses this split): [below](#wild-level-caps-distance-based--verified-poc).
- Upstream `CONFIG.md` overlay notes are stale; treat this section as canonical for this fork.

---

## Wild level caps (distance-based) — verified PoC

**Status: verified in-game Sep 2026** — distance level rolls ([Wilds-2 level distribution](DESIGN-WILDS.md#level-distribution)), level-up **and synthetic** stage adjust (e.g. Mareep → Flaaffy, Golbat → Crobat @ 30, trade/stone lines from TSV). Sprite, stats, moves, battle name, and caught mon match the final species. Design: [Wilds-1](DESIGN-WILDS.md#wilds-1-starting-city-distance-based-wild-level-caps), [Wilds-3](DESIGN-WILDS.md#wilds-3-encounter-stage-evolution--devolution).

**Toggle:** `IMPLEMENT_WILD_DISTANCE_LEVEL_CAPS` in `include/config.h` (on by default). Comment out to restore vanilla wild levels.

### Formula and table

Build-time cap per `(starting city, encounter area id)`:

```
levelCap = min(60, 55 × max(0, route_distance − 1) / (max_route_distance − 1) + 5)
```

- **Graph data:** `scripts/dev/Route Levels/connections.txt`, `starting_cities.txt`
- **Distances:** `scripts/dev/Route Levels/calculate_location_distances.py` → `location_distances.txt` stores all shortest paths. Only the `MaxDistance` row excludes Routes 23, 26, 27 and 28, Victory Road, Mt. Silver and Cerulean Cave. Clamp distance caps to 60 before applying overrides. Routes 26 and 27 retain a floor of 58.
- **Enc area → graph node:** `scripts/dev/Route Levels/encounter_area_graph.tsv` (`ENCDATA_*` index → location name)
- **Post-process:** `scripts/dev/Route Levels/cap_postprocess.tsv` — `fixed` (exact endgame cap) or `floor` (`max(distance, min)`) per graph location name
- **ROM table:** `scripts/build/gen_wild_level_caps.py` → `src/field/wild_level_caps_data.c` + `include/constants/generated/wild_level_caps.h` (Makefile rule in `narcs.mk`)

Runtime lookup: field-overlay `sWildLevelCaps` via patched `WildLevelCapsFieldAddr` — `[startCityIndex][encBank]` where `encBank = MapHeader_GetWildEncounterBank(mapId)`.

**Start city var:** Mom menu sets `VAR_PLAYER_START_CITY` (**0x4031**) to menu index **0–17**; `ResolveStartCityIndex` uses it directly as the Wilds-1 table row (`src/wild_level_caps.c`). Index ↔ city names: [Designated home doors](#home--bidirectional-door--interior-swap) table below.

**Example (Saffron start):** Route 37 → **23**, Violet → **23**, Route 31 → **29**, Dark Cave → **35**, Route 30 → **35**. **Example (Pallet start):** Route 1 → **5** (distance 0–1 both cap at starter floor).

### Runtime pipeline

| Stage | Where | What |
|-------|--------|------|
| Persist FieldSystem | `StoreFieldSysPtr` hook @ `0x0203E028` | Writes `gFieldSysPtr` → resident scratch `sPersistFieldSysPtr` @ `0x023DFF60` |
| Cache cap (field) | `WildEncSingle` / `WildWaterEncSingle` in `src/pokemon.c` | `CacheWildLevelCapFromFieldSystem(fsys)` while FieldSystem is valid |
| Apply level (battle) | `modify_species_encounter_data` → **`WildEncounterFinalize`** (`src/wild_encounter_finalize.c`, overlay 129) | Ecology species (scratch method) → form → **`ApplyWildDistanceLevelCapToMon`** → ability → moveset; tail-calls vanilla stub `0x02247B4C` last |
| Stage adjust | `include/encounter_species_stage.h` | `AdjustEncounterSpeciesForLevel` walks prevos (level-up + synthetic), then forward to the stage matching level (`data/synthetic_evolution_thresholds.tsv` → `sSyntheticEvoEdgesData` in field overlay). Overlay 129: patched `LevelUpEvoTablesFieldAddr` + `SyntheticEvoEdgesFieldAddr` |
| Species display | `ApplyWildSpeciesStageForLevel` in `src/wild_level_caps.c` | After `SetMonData(MON_DATA_SPECIES, …)`, call `SetMonData(MON_DATA_SPECIES_NAME, NULL)` — same as `PokeParaSet` — or battle/caught UI keeps the encounter-table name while sprite/stats use the new species |
| Level write | `src/wild_level_caps.c` | Roll level → adjust species → set exp + `MON_DATA_LEVEL` → `RecalcPartyPokemonStats` |
| Held item (if `IMPLEMENT_WILD_BERRY_HOLD`) | `TryApplyWildEncounterHeldItem` → `WildMonApplyHeldItemForEncounter` in **`src/wild_berry_hold.c`** (129) | Species tables via patched pointers — not a cross-overlay **code** call ([KB-11](#kb-11--undefined-instruction-from-overlay-129--field-code-calls)) |

**Map ID:** read from `SaveBlock2` → `LocalFieldData.currentPosition.mapId` (not `fsys->location`, which is often `MAP_EVERYWHERE` during encounters).

**Not hooked:** Safari Zone (`data/SafariEncounters.c`), `modify_species_encounter_data_rare` (roamers), scripted `wild_battle`. Bug Catching Contest is now hooked; see [National Park and contest](#national-park-and-bug-catching-contest-shared-pool).

**Stage adjust:** `AdjustEncounterSpeciesForLevel(species, level, entropy, context, allowBabies)` resolves the family root, then selects forward stages. Plain level-up tables come from `data/Evolutions.c`; `data/synthetic_evolution_thresholds.tsv` classifies fixed, natural-item, trainer-item, and friendship edges. `data/encounter_babies.txt` supplies the ordinary-encounter exclusions. Wild callers carry the actual baby-roll flag through `RollWildLevel` and `ApplyWildEncounterLevelAndStage`, including Bug-Catching Contest generated entries. Trainer context is selected by class, so Leader and Elite Four/Champion rematches keep elite rates while ordinary rematches do not. Branch and probability entropy are derived separately per source species from one slot/encounter seed; a failed roll is not retried during the stage walk. See [Wilds-3](DESIGN-WILDS.md#wilds-3-encounter-stage-evolution--devolution) for curves, exceptions, and move-known levels. Existing gender corrections remain in `include/encounter_species_gender.h`.

### Resident scratch

| Symbol | Address | Size |
|--------|---------|------|
| `sPersistFieldSysPtr` | `0x023DFF60` | 4 |
| `sWildLevelCapDebug` | `0x023DFF70` | 32 |
| `sWildCapCache` | `0x023DFF90` | 8 |
| `gEcologyActiveMethod` | `0x023DFFA4` | 1 |
| `gAbraTravelMapArgs` | `0x023DFFA8` | 4 |

Overlay 129 loads once at startup. The packer zero-fills the reserved tail and `armips/asm/dream_ball.s` limits the graphics patch to the first 96 bytes there. Keep `rom.ld` and the Abra selector literal in `armips/asm/abra_map_text.s` aligned. Run `scripts/dev/verify_resident_layout.py` after edits.

Stage tables live in **contiguous field overlay rodata** (`sLevelUpEvoTablesData`, `sSyntheticEvoEdgesData`). Do not pin them with a linker hole — that bloated the field overlay past `0x023D8000` and clobbered overlay 129.

**Build-time patch:** `scripts/build/patch_level_up_evo_addrs.py` runs after `field_linked.o` + `linked.o` exist; patches overlay 129 **`LevelUpEvoTablesFieldAddr`**, **`SyntheticEvoEdgesFieldAddr`**, **`WildLevelCapsFieldAddr`**, and (when `IMPLEMENT_WILD_BERRY_HOLD`) **`WildSpeciesHeldCommonFieldAddr`** / **`WildSpeciesHeldRareFieldAddr`** in `build/output.bin` (also from `scripts/build/make.py`). Table source: **`src/field/wild_level_caps_data.c`** (generated). If **`WildLevelCapsFieldAddr`** is **0**, cap lookup fails closed to min level. If evo pointers are **0**, wild stage adjust is skipped (`ApplyWildSpeciesStageForLevel` guard in `src/wild_level_caps.c`).

The scratch block survives field, menu and battle transitions while overlay 129 stays resident. Reloading 129 would clear it.

**Overlay 129 size:** `build/output.bin` must fit between the Trainer AI prefix and Dream Ball reservation. See [Overlay 129 — engine code budget](#overlay-129--engine-code-budget) for the current addresses and field pointer patching.

### Debug toggles (turn off for normal play)

| Define | File | Effect |
|--------|------|--------|
| `DEBUG_WILD_LEVEL_CAP_LEVELS` | `include/debug.h` | Level = diagnostic code (4–9 fail) or exact table cap on success. **KB-10 pass:** level **5** (`encBank == NA`) on grass/fish/surf — [KB-10](#kb-10--surf-wild-encounters-wrong-species) |
| `DEBUG_WILD_LEVEL_CAP_EXACT` | `include/config.h` | Level = cap exactly (no random roll) |
| `DEBUG_WILD_LEVEL_CAPS` | `include/debug.h` | melonDS `debug_printf` on cache/apply |
| `DEBUG_ECOLOGY_GEN_LEVELS` | `include/debug.h` | Wild level = ecology gen stage **11–21**, **22–27** if `EcologyGenerateWorld` bails ([Wilds-6](#per-save-wild-ecology-shuffle-wilds-6)); normal rolled level ⇒ cap hook not running |

Production: wild/ecology debug toggles **off**; `RollWildLevel(cap)` — adult band **`[⌊0.9×cap⌋−2, cap]`** always; if `cap ≥ 10`, **15%** uniform **2–7** else adult band (never level 1). See [Wilds-2 level distribution](DESIGN-WILDS.md#level-distribution).

### Editing caps

1. Edit graph / distances / encounter mapping under `scripts/dev/Route Levels/`; endgame and HM floors in `cap_postprocess.tsv`.
2. Re-run `python3 scripts/build/gen_wild_level_caps.py` (or full `make` — `narcs.mk` regenerates the table).
3. Rebuild `test.nds`.

**C array gotcha:** `sWildLevelCaps[18][143]` must use **one `{ ... }` brace pair per city row**. Extra top-level `{ ... },` every N values become separate rows in C; columns past the first chunk zero-fill → cap **0** / diagnostic level **8**.

### Scripts layout (this feature)

All tracked — nothing belongs in `scripts/local/`:

| Path | Bucket | Role |
|------|--------|------|
| `scripts/build/gen_wild_level_caps.py` | build | Cap table → `src/field/wild_level_caps_data.c` (`narcs.mk`) |
| `scripts/build/gen_level_up_evo_tables.py` | build | Stage tables → `src/field/level_up_evo_tables.c` + `include/constants/generated/level_up_evo_tables.h` |
| `scripts/build/patch_level_up_evo_addrs.py` | build | Patch `LevelUpEvoTablesFieldAddr`, `SyntheticEvoEdgesFieldAddr`, `WildLevelCapsFieldAddr` in `build/output.bin` (`Makefile`, `make.py`) |
| `scripts/build/gen_synthetic_evo_edges.py` | build | TSV → `src/field/synthetic_evo_edges_data.c` + generated header (`narcs.mk`) |
| `data/synthetic_evolution_thresholds.tsv` | data | Authoring source for synthetic stage edges (`from`, `to`, `method`, `min_level`, `branch`, `requirement`) |
| `include/species_stage_for_level.h` | include | `AdjustSpeciesForLevel` (level-up forward bands only; used internally) |
| `include/synthetic_evo_apply.h` | include | `PickSyntheticEvolutionStep` (inline; reads `gSyntheticEvoEdgesPtr`) |
| `include/encounter_species_stage.h` | include | `AdjustEncounterSpeciesForLevel` — unified prevo walk + forward stage (wild + trainer) |
| `scripts/dev/verify_encounter_stage.py` | dev | Offline sanity check for trade/stone devolve cases (Alakazam, Vileplume, …) |
| `scripts/dev/Route Levels/calculate_location_distances.py` | dev | Regenerate `location_distances.txt` after graph edits |
| `scripts/dev/Route Levels/*.txt`, `encounter_area_graph.tsv`, `cap_postprocess.tsv` | dev | Source graph inputs |

**Not in `scripts/local/`:** wild-cap and synthetic-stage tooling is all under `data/`, `scripts/build/`, and `scripts/dev/Route Levels/`. Session throwaways stay gitignored per § Scripts layout.

**Generated (rebuilt every `make`):** `include/constants/generated/wild_level_caps.h`, `level_up_evo_tables.h`, `synthetic_evo_edges.h`. `.c` outputs may be committed for convenience (`src/field/wild_level_caps_data.c`, `level_up_evo_tables.c`, `synthetic_evo_edges_data.c`). `wild_level_caps.o` uses `-DOVERLAY129` for patched field pointers.

### Editing synthetic stage edges

1. Edit `data/synthetic_evolution_thresholds.tsv`: `method` is `fixed`, `natural_item`, `trainer_item`, or `friendship`; `min_level` is required for fixed edges and retains old baby thresholds for baby-roll compatibility. Item and friendship edges otherwise leave it empty. `branch` is empty or `random` (uniform among permitted outcomes, including more than two). `requirement` labels the move/item for author review. Ordinary encounter baby exclusions live in `data/encounter_babies.txt`.
2. Run `python3 scripts/dev/verify_encounter_stage.py` inside Docker/Linux. It compiles the actual shared C and checks method curves, baby-roll handling, class tiers, branch outcomes, move-learnset alignment, and multi-stage probabilities.
3. Full `make` (or `python3 scripts/build/gen_synthetic_evo_edges.py`) regenerates field rodata.
4. Rebuild `test.nds` — confirm both patch lines in the build log.

---

## National Park and Bug-Catching Contest shared pool

**Status:** built and host-verified; needs in-game verification on a new save. Design: [Wilds-6 § National Park](DESIGN-WILDS.md#national-park-and-bug-catching-contest).

- `data/ecology/ecology_locations.tsv` contains one **National Park Bug Catching Contest** group for encounter banks **23 and 24**, preserving Headbutt as a separate bucket. `gen_ecology_compatibility.py` pins the 17 `BCC` families into its land bucket and overrides ordinary land habitat restrictions only there. Other areas keep eight land slots. Required placement skips partners already placed in that bucket, so Volbeat/Illumise do not consume duplicate slots.
- `src/ecology_encounter.c` samples the same saved assignment for both maps, retaining time eligibility and selecting uniformly among currently eligible slots. All 17 park families occupy one slot each, so rarity does not affect their encounter odds. Filtered eligible-slot indexing is applied once.
- Overlay **2**, **0x02247ED8**: replace the seven-argument contest internal generator with `BugContest_GenerateEcologyEncounter` in overlay 129. It caches the cap, builds an independent wild mon through the shared ecology finalizer, checks Repel against the final level, guarantees one perfect IV, and adds the mon to the enemy party. Vanilla Repel helper **0x02248290** stays in overlay 2.
- Overlay **24**, **0x02259DF0**: BugContest_InitEcologyEntries keeps the five vanilla NPC identities. Each NPC rolls five actual temporary Pokémon from the park pool and level distribution, with random nature/IVs, zero EVs, and one guaranteed perfect IV. ApplyWildEncounterLevelAndStage shares the player encounter stage, experience, gender, and stat recalculation path. The highest six-stat total and its final species are retained. One allocated buffer is reused and freed; retail contest size **0xC0** and contestant offset **0x70** remain unchanged.
- Overlay **24**, **0x02259E60**: BugContest_JudgeEcologyMon returns zero for no catch, otherwise the same ContestStatTotal used for NPCs: maximum HP plus the five other stats. No explicit rarity, IV, level, or current-HP terms remain. Text bank **246** explains the total-stat rule and removes the old low-HP judging advice.
- Overlay **24**, **0x022599FA**: BugContest_AssignPrize_hook replaces only the prize-selection tail of vanilla judging, preserving ranking and placement. BugContest_AssignPrize selects one item from the placement pool in DESIGN-WORLD and writes the existing prize field. Vanilla announcements, quantity-one delivery, and bag-full pending-prize storage use that same selection. The hook returns through the native saved-register frame; verify_bug_contest_ecology.py checks both the patched target and stack-frame compatibility.
- `bytereplacement` raises the contest limit from **20** to **240 game minutes** at overlay **1**, **0x021E7A7E** (expiration comparison), **0x02202A9A** (remaining-time comparison), and **0x02202A9E** (remaining-time subtraction). The remaining-time formatter at **0x02202AB0** allows three digits so **240** displays correctly. The receptionist's introduction in text bank **246** says **4 hours**; remaining-time messages still show minutes. No clock hooks or speed settings change.
- `scripts/build/make.py` includes overlay **24** in `OVERLAYS_TO_DECOMPRESS`; its retail file is compressed, so hooks must be applied after decompression.
- The consolation pool in `src/encounter/bug_contest_ecology.c` awards one of Grip Claw, Sticky Barb, or Shed Shell. The Goldenrod Department Store 2F lower counter and Celadon Department Store 4F inventories in `src/field/mart.c` omit all three.
- `scripts/build/patch_bug_contest_daily.py` patches scr_seq **151** (shared registration), **242** (Route 35 gate), and **245** (Route 36 gate) in place. Both gates use the contest NPC configuration every day. Registration uses a local Tuesday selector for valid vanilla opponent identities; the real calendar and **FLAG_DAILY_DID_BUG_CONTEST** remain unchanged. Text bank **246** describes daily availability and retains the compressed `{TRNAME}` NPC-name markers. Verify with `python3 scripts/build/patch_bug_contest_daily.py build/a012 --verify`.

Verify after a full build and `make -C tools/source/ecologygen`: `python3 scripts/dev/verify_bug_contest_ecology.py`. This checks eight assignment seeds, all three time periods, original hook signatures, hooks in **test.nds**, and equal park caps for all 18 starting cities. Also run `verify_encount_overlay2.py` and `verify_overlay129_field_addrs.py`.

Playtest normal grass and contest battles from near/far starts, including babies, evolved catches, Repel, catch replacement, no catch, timeout/balls exhausted, judging, prizes, party restoration, and full-party PC delivery.

## Per-save wild ecology shuffle (Wilds-6)

**Design:** [Wilds-6](DESIGN-WILDS.md#wilds-6-per-save-wild-ecology-shuffle). Gym hints use this save data. See [Battle-3 § Pokémon hints](DESIGN-BATTLES.md#pokémon-hints). This section is the **implementation recipe** for authoring, prebuild compat, offline assignment tests, and the in-ROM PoC.

**Status (Nov 2026):** **Compat + Mom gen + encounter hooks + flash persistence shipped** — Mom gen freeze fixed ([KB-14](#kb-14--mom-ecology-gen-freeze-overlay-131-compat-pointer)). World generated on **`SCRIPT_NEW_CMD_ECOLOGY_GENERATE`**; seed = trainer ID; **`EcologyWorldSave`** in **`SAVE_MISC`**. **`SetEncountData_Ecology`** @ **`7B64`** rolls species for **grass, Surf, rods, Headbutt, Rock Smash** ([KB-12](#kb-12--wild-ecology-encounter-hooks-setencountdata)). Placeholder species **Wooloo** (level 5) until **`WildEncounterFinalizeForEncount`** runs. **Still open:** swarms/Safari/special policy, real mon creation (drop placeholder **`PokeParaSet`**). Lead-overwrite bug fixed ([KB-13 / KB-17](#kb-13--kb-17--wild-encounter-overwrote-the-party-lead-fixed)). **Cave land time:** **`ECOLOGY_GROUP_FLAG_CAVE_IGNORE_LAND_TIME`** (Cave habitat only; encounter roll in **`ecology_encounter.c`**). **Pairing** + **Required on Route** + baseline ladder: [ecology.md](ecology.md).

**Goal:** Assign shuffleable **families** to placement **groups** and methods; persist per save; hooks read assignment instead of static NARC species. **Next:** swarms, category rules for gifts/statics/legendaries, gen rules for new eco-fam columns.

### Ecology ROM integration (in-ROM PoC)

Toggle: **`IMPLEMENT_ECOLOGY_GENERATION`** in `include/config.h`.

| Step | Where |
|------|--------|
| Compat blob | **`build/ecology/ecology_compat.bin`** → code addon **`CODE_ADDON_ECOLOGY_COMPAT` (19)** in NARC `a/0/2/8` member **`9_19`** (`data/codetables.mk`, `make move_narc`) |
| Runtime load | **`EcologyCompatLoadFromFilesystem`** → heap bind in `src/ecology_load.c` |
| Generation | **`EcologyGenerateWorld`** in `src/field/ecology_generate.c` (overlay **131**, Mom via **`EcologyGenerateWorldFieldAddr`**) |
| Session + flash | **`EcologySaveWriteGeneration`** → session; **`EcologySaveWriteFlash`** → **`SAVE_MISC_DATA.ecologyWorldSave`** (`src/ecology_save.c`) |
| Session trigger | Mom **`SCRIPT_NEW_CMD_ECOLOGY_GENERATE`** → **`EcologyRunNewGameGeneration`** (`src/ecology_script.c`) |
| Reload | **`EcologySaveGetMutable`** copies valid flash blob into session when heap copy invalid |
| Species override | **`src/ecology_encounter.c`** + `asm/other_hook.s` |
| **131 code call from 129** | **Wild encounter hot path:** do **not** call **131** functions from **129** ([KB-11](#kb-11--undefined-instruction-from-overlay-129--field-code-calls)). **Mom gen:** **129** calls **`EcologyGenerateWorld`** in **131** via patched **`EcologyGenerateWorldFieldAddr`** — compat must flow through the **`view`** argument ([KB-14](#kb-14--mom-ecology-gen-freeze-overlay-131-compat-pointer)). **Encounter override** stays **`src/ecology_encounter.c`** on **129**. |

**Do not** link full compat CSR into field overlay **131** or root `src/` rodata (~38 KiB+) — use the NARC blob only. **`EcologyGenerateWorld`** + large field tables live in **`src/field/`** (overlay **131**); **`ecology_load.c` / `ecology_script.c`** stay on **129**. Host **ecologygen** links **`src/field/ecology_generate.c`** + **eco-host-csr** under **`tools/source/ecologygen/`**.

**Overlay pitfalls (Oct 2026 detours — avoid repeating):** **`PrizeMoney`** / **`src/battle/trainermoney.c`** belongs in **battle overlay 130** (overlay **12** repoints via **`GetSymbols()`**); do **not** put the table in **field 131** (unloaded in battle). Do not duplicate **`EncounterSlot_*`** in **129** without a **`GetSymbols()`** plan; **129** ROM is tight (~tens of bytes margin).

### Ecology file shorthand

| Shorthand | Path | Role |
|-----------|------|------|
| **eco-fam** | `data/ecology/ecology_families.tsv` | Author families (habitat columns, rarity, demand, Avoid Tag, …) |
| **eco-loc** | `data/ecology/ecology_locations.tsv` | Author groups (ENCDATA symbols, Water, Habitat, Types, method presence) |
| **gen-compat** | `scripts/build/gen_ecology_compatibility.py` | TSV → ROM CSR + human dumps |
| **dump-fam** | `data/ecology/ecology_compat_by_family.tsv` | Audit: where each family *may* appear (split by `type_match`) |
| **dump-grp** | `data/ecology/ecology_compat_by_group.tsv` | Audit: who *may* appear per group / method / `type_match` |
| **compat-h** | `include/constants/generated/ecology_compat.h` | C structs, counts, `ECOLOGY_TYPED_LAND_SLOTS_PER_TYPE` |
| **eco-bin** | `build/ecology/ecology_compat.bin` | Runtime compat blob (packed header + CSR; shipped as **9_19**) |
| **eco-host-csr** | `tools/source/ecologygen/ecology_compat_data.c` | Host **ecologygen** tables (not linked into field overlay) |
| **eco-strings** | `tools/source/ecologygen/ecology_strings_data.c` | Group/family names (host **ecologygen** + debug) |
| **gen-core** | `src/field/ecology_generate.c` (ROM + host **ecologygen**), `include/ecology/ecology_generate.h` | Per-seed assignment ([ecology.md](ecology.md)) |
| **ecologygen** | `tools/ecologygen` (build: `tools/source/ecologygen/`) | Host CLI over **eco-host-csr** |
| **run-eco** | `scripts/dev/run_ecology_generate.py` | Regen compat (optional), build **ecologygen**, write **assign** |
| **assign** | `build/ecology/ecology_assignment.tsv` | One deterministic test world (not committed) |

**Pipeline:** **eco-fam + eco-loc** → **gen-compat** → **eco-bin** + **dump-*** + **eco-host-csr** / **compat-h** → **assign** (via **run-eco** or in-game Mom when PoC on).

### Workflow (agents)

1. Edit **eco-fam** / **eco-loc**.
2. **`make ecology-compat`** — runs **gen-compat** + `scripts/dev/verify_ecology_compatibility.py`, then repacks ROM (see `Makefile`; heavier than a table-only regen). Normal **`make test.nds`** runs **gen-compat** when TSV inputs change (via **eco-bin** dependency).
3. For assignment experiments only:  
   `python scripts/dev/run_ecology_generate.py --seed 0xDEADBEEF`  
   On Windows (no native `gcc`), **run-eco** builds **ecologygen** inside Docker automatically.
4. Commit: **eco-fam**, **eco-loc**, **dump-fam**, **dump-grp**, **eco-host-csr**, **eco-strings**, **compat-h** (+ **gen-compat** / **gen-core** when logic changes). **assign**, **eco-bin**, and **ecologygen** binary stay gitignored unless you intentionally refresh committed host tables after TSV edits.

### Ecology compat (prebuild) rules

**gen-compat** builds edges `(family, group, method)` stored in **eco-csr** (land list + per-method buckets). Families with `Special` or `Encounter Methods` = 0 are excluded from shuffle.

| Check | Source | Notes |
|--------|--------|--------|
| Habitat | eco-fam Field/Mountain/Forest/Cave/Ruins/Tower vs eco-loc `Habitat` | Land only |
| Wet/Dry | eco-fam `Wet/Dry` vs eco-loc `Water` | Land / headbutt / rock smash. **Water** column is comma-separated: `Dry`, `Fresh`, `Salt`, `Cave` (salt = sea). Surf/rod ignore `Dry` for water-type rules. |
| Required Tag | eco-fam `Required Tag` must appear in eco-loc `Types` | Inclusion when tag set |
| **Avoid Tag** | eco-fam `Avoid Tag` (comma types) ∩ eco-loc `Types` | **Hard exclude** entire group for that family |
| Land time | eco-fam `Nocturnal` vs group period mask | Intersection must be non-empty for land |
| Fishing / Surfing | eco-fam vs method | Surf vs Fish vs Both |
| Water type (family) | Salt/Fresh/Cave… vs non-Dry water tokens on group | Surf / rods |
| **Type overlap** | Type1, Type2, Type (Vibe) vs eco-loc `Types` | Sets edge flag **`ECOLOGY_EDGE_TYPE_MATCH`** — **not** a hard filter (except themed land fill; see below) |

National Park's normal and contest encounter banks share one group; the authored `Bug Catching Contest = BCC` families supply its 17 required land entries. See [National Park and contest](#national-park-and-bug-catching-contest-shared-pool).

**Version:** `ECOLOGY_COMPAT_VERSION` = first 4 bytes of SHA256(**eco-fam** + **eco-loc**).

### Slot budgets (shuffle targets)

Derived in **gen-compat** from eco-loc columns (presence = `> 0`, not the numeric value):

| Method | Slots when present |
|--------|-------------------|
| Land | **8** total (shared across time — not 24×3); National Park exception: **17** |
| Surf | **3** |
| Old Rod | **2** |
| Good Rod | **1** |
| Super Rod | **1** |
| Headbutt | **3** |
| Rock Smash | **2** |

**Morning / Day / Night** on eco-loc: which **periods exist** (`landPeriodMask`), not slot counts. Runtime (future) rolls only slots whose **`land_time`** mask matches the current period.

**Fishing:** The generator stores two Old Rod slots, one Good Rod slot and one Super Rod slot separately. At encounter time, the Good Rod draws from the first three slots and the Super Rod draws from all four. Lead ability preferences apply across the combined pool.

### Ecology assignment (gen-core)

**Entry:** `EcologyGenerateWorld(…)` in **`src/field/ecology_generate.c`** (overlay **131**). Deterministic LGC (`1664525` / `1013904223`). Phases: required routes → unplaced → route baseline ladder → fill — see [ecology.md](ecology.md).

### Mom gen — overlay 131 vs host ecologygen

**Call chain:** Mom **`SCRIPT_NEW_CMD_ECOLOGY_GENERATE`** → **`EcologyRunNewGameGeneration`** (**129**, `src/ecology_script.c`) → load/bind **eco-bin** → heap scratch → **`EcologyGenerateWorldFieldAddr`** → **`EcologyGenerateWorld`** (**131**).

**Debug stages** (`DEBUG_ECOLOGY_GEN_LEVELS` in `include/debug.h`): **11–21** on Mom path; **22–27** = early exit inside **`EcologyGenerateWorld`** (e.g. **23** = null **`view`** / **`gEcologyCompatView`** at gen entry). Wild-level channel is useless if Mom never returns.

**Size checks (after `make`):**

```bash
wc -c build/output.bin build/output_field.bin   # 129 ~30 KiB / 32 KiB cap; 131 ~40 KiB / 96 KiB cap
```

**Host timing (Docker, seed `0xC0FFEE`, ~1150 slots):** full **`tools/ecologygen`** run **~30–45 ms** (includes TSV write). That is **not** a profile of ARM **131** execution.

**Clean rebuild when ecology feels stale** (compat version, **`9_19`**, or after **`git`** revert):

1. Remove stale host objects: **`tools/ecologygen`**, **`tools/source/ecologygen/*.o`**, **`src/field/ecology_generate.o`**, **`src/ecology_layout.o`** if present.
2. **`make clean`** (drops **`build/`**, **`base/`**, **`include/constants/generated/`**).
3. **`python3 scripts/build/gen_ecology_compatibility.py`** + **`verify_ecology_compatibility.py`** (or **`make ecology-compat`**).
4. **`make -C tools/source/ecologygen clean && make`** — keep host **`.o`** files **inside** **`tools/source/ecologygen/`** only (see pitfall below).
5. **`make test.nds -j24`** (default **`make`** does **not** pack **`test.nds`** — need explicit target).

**Pitfall — `make test.nds` / `make.py`:** Default **`%.o: %.c`** for **`tools/source/ecologygen`** can compile **`../../../src/field/ecology_generate.c`** → **`src/field/ecology_generate.o`**. **`make.py`** treats any **`src/*`** entry without **`.c`** in the name as an overlay (e.g. **`ecology_layout.o`**) and fails looking for **`build/ecology_layout.o_linked.o`**. **Fix:** host Makefile should emit **`host_ecology_generate.o`** under **`tools/source/ecologygen/`** only; delete stray **`src/*.o`** before **`make test.nds`**.

**New save after compat bump:** **`ECOLOGY_COMPAT_VERSION`** in flash must match **eco-bin** shipped in **`9_19`**; regen compat → rebuild ROM → **new save** for Mom gen.

**Fill rarity weights** (Normal / Common / Rare only; Very Rare excluded from fill): **3 / 9 / 1** (no extra weight on `type_match`).

**Rod rarity gates** (assignment only; compat lists may still list other rarities):

| Rod | Allowed rarities |
|-----|------------------|
| Old | Common only |
| Good | Common + Normal |
| Super | All tiers |

**Land time on assign:** Each land slot gets effective mask = family nocturnal mask ∩ group period mask. **assign** column **`land_time`**: blank = all periods at that location; else `Morning`, `Night`, `Morning, Night`, etc.

### Typed locations (land theme slots)

When eco-loc **`Types`** is non-empty, **gen-compat** stores `sEcologyGroupLocationTypeCount[group]`.

**Land fill:**

1. Target themed slots = **`ECOLOGY_TYPED_LAND_SLOTS_PER_TYPE` (3) × type count**, capped by land capacity (8).
2. Until target met: pick only **`type_match`** land compat entries (rarity weights only).
3. Remaining land slots: pick from **non–type_match** pool only.
4. If themed pool cannot satisfy target, fall back to general pool for unfilled themed slots (see audit).

**Demand phase** can still place **type_match** families on themed routes **before** fill, so **assign** may show **more** than 2 themed families on single-type routes (e.g. three Fire lines on Cinnabar). Hard cap including demand is not implemented yet.

**Untyped locations:** all land compat eligible; rarity-weighted fill only.

**Phases 2–3 edge pick:** per placement attempt, **50%** try **`type_match`** edges first (then others), **50%** the reverse — see [ecology.md](ecology.md).

### Typed land pool shortfalls (audit)

Compare **dump-grp** Land `type_match=1` family count vs **2 × |Types|** for groups **with land**. Insufficient themed compat (Oct 2026 data):

- **0 themed families:** Route 10 (Electric), Route 4/9/24 (Water).
- **1 themed family (need 2):** Route 37, Route 38 (Ghost — only Drifloon).

Many **cities** carry a `Types` tag but **no land** slots (surf/headbutt only); land theme guarantee does not apply there.

Re-run audit after eco-fam edits:  
`python scripts/local/_typed_pool_audit.py` (session helper; move to `scripts/dev/` if promoted).

**Still open (Wilds-6):** swarms policy. Runtime reads **eco-bin** NARC only — not field-overlay CSR ([Overlay 129 budget](#overlay-129-32-kib-engine-overlay)).

### SAVE_MISC flash (`EcologyWorldSave`)

Embedded **`struct EcologyWorldSave`** in **`SAVE_MISC_DATA`** (`include/save.h`). Hook **`Sav2_Misc_sizeof`** only — do **not** hook **`SaveData_InitSubstructs`**.

| Piece | Detail |
|-------|--------|
| Magic | **`ECO1`** (`ECOLOGY_SAVE_MAGIC`) |
| Payload | **`u8 familyIds[1012]`**, sparse **`(familyId, landTimeMask)`** for families with ROM land-time (max **96**) |
| Write | **`EcologySaveWriteFlash`** after Mom gen |
| Load | **`EcologySaveGetMutable`** hydrates session from flash when needed |
| Compat TSV version | **`compatVersion` field** written at gen; **not** used to invalidate saves after TSV regen — keep frozen assignment until new game |
| Verify in-game | **`DEBUG_ECOLOGY_GEN_LEVELS`**: wild level **28** when flash valid after Mom + save + reload |
| Verify in `.dsv` | **`python scripts/dev/probe_ecology_in_dsv.py`** `<path/to/test.dsv>` |

**Size note:** Misc chunk grew from header-only era; total **`Sav2_Misc_sizeof`** ~**0xB70** with compact blob (well under Phase-A probe cliff ~**0x12A0**).

### Scripts (Wilds-6)

| Path | Bucket | Role |
|------|--------|------|
| `scripts/build/gen_ecology_compatibility.py` | build | **gen-compat** |
| `scripts/dev/verify_ecology_compatibility.py` | dev | Sanity + regen via **make ecology-compat** |
| `scripts/dev/run_ecology_generate.py` | dev | **run-eco** |
| `scripts/dev/verify_encount_overlay2.py` | dev | Post-**`make test.nds`** — **`7B64` / `7B42`** vs **`hooks`** + **`linked.o`** ([KB-12](#kb-12--wild-ecology-encounter-hooks-setencountdata)) |
| `scripts/dev/probe_ecology_in_dsv.py` | dev | Scan DeSmuME **`.dsv`** for **ECO1** / assignment summary |
| `scripts/dev/verify_save_misc_size.py` | dev | Print **`Sav2_Misc_sizeof`** from **`build/save.o`** |
| `tools/source/ecologygen/` | tools | Host **ecologygen** (`-DECOLOGY_STANDALONE`) |

See also [`scripts/README.md`](../scripts/README.md) ecology bullets.

---

## Randomized field pickups

See [Items-1 § Ground and hidden items](DESIGN-ITEMS.md#ground-and-hidden-items) for the pool and bundle rules. Edit weights and item tables in [`src/field_pickups.c`](../src/field_pickups.c). The picker derives a stable reward from the 32-bit trainer ID and existing collection flag. Spawns that share a flag also share a reward.

[`patch_field_pickups.py`](../scripts/build/patch_field_pickups.py) runs at the end of the script NARC build. It redirects the capacity and grant commands in members **141** (ground balls), **145** (hidden items), and **938** (Lake of Rage's three local pickups) to new script command **8**. Original item initializers, flag writes, and success and failure branches stay in place. The capacity check selects the reward and the grant uses the same item and count. Apricorn rewards use the same Bag capacity check and grant as other rewards.

Mt. Moon's recurring Moon Stone stays in the original script in member **010**. [`count_field_items.py`](../scripts/dev/count_field_items.py) inventories original item definitions and coordinates, which serve as the baseline for locating pickup spots in a randomized build.

## World placement (DSPRE)

Use **DSPRE’s map matrix** to estimate where something lives, then patch the **correct zone_event member** with the **correct coordinate system**.

**Matrix tile → world origin (recon only)**

- Each matrix cell is **32×32** world tiles.
- Cell `(col, row)` → world range:
  - **x:** `col × 32` … `(col + 1) × 32 − 1`
  - **z:** `row × 32` … `(row + 1) × 32 − 1`
- Example: matrix **(8, 7)** → x **256–287**, z **224–255** (z **256** is already the next row down — cell **(8, 8)**).

**Within-cell offset → world (for scanning `build/a032_vanilla`)**

- DSPRE map-editor coords are **local to that map cell**.
- **World x** = `col × 32 + local_x`
- **World z** = `row × 32 + local_z`
- Example: door at local **(16, 25)** in cell **(8, 7)** → world **(272, 249)**.

**Header vs NARC members:** [Field map IDs](#field-map-ids-dont-mix-them-up). Johto outdoors use **world `(x, z)`** in zone_event (local coords on interiors / small maps). Matrix seams → patch **two** `eventsBank` members (Mahogany **084** + **043**, Route 24/25, …).

**Recon commands**

```bash
# Which world-scale members cover a tile?
python3 scripts/dev/find_zone_event_member.py --world 273 248

# Inspect pret eventsBank member (Olivine = 74, not 77)
python3 scripts/dev/find_zone_event_member.py --member 74 --near 279 247
python3 scripts/dev/inspect_zone_event.py build/a032_vanilla/2_074

# Find which msg bank has a landmark string (needs base/root/a/0/2/7 extract)
python3 scripts/dev/find_msg_text.py "Olivine City" --bank 604
```

**Script types:** `type=0` + map `scriptId` for scr_seq slots; `type=1` is for 3000+ common scripts on outdoor matrix NPCs.

---

## Shared Pokémon Center hub (World-5)

**Portable PC** — `src/portable_pc.c` replaces the idle overworld party prompt with the left-aligned **PC (X)** button (text bank 300, entry 263). It uses the native Move Pokémon app (overlay 14, mode 2), then reopens the party screen with the updated lineup. Selected-Pokémon prompts use the native text path. The launch and return handlers live in resident overlay 129.

`SHARED_POKEMON_CENTER` in `include/config.h` routes the 24 ordinary Centers into Route 32 1F (`MAP_R32PC0101`, header 169), preserving its basement (170) and nurse/PC services. **Indigo Plateau is excluded**: its outdoor entrance, League lobby, scripts, and Elite Four access retain their existing behavior. No exterior warp tables are rewritten.

`src/center_hub.c` fully replaces vanilla `sub_02052F94` at ARM9 **0x02052F94**, resolving the destination before map events load while retaining vanilla previous-position, warp-anchor, and dynamic-warp bookkeeping. The shared front door resolves to the originating Center's original outdoor map/warp. Returning from the shared basement or Union Room preserves the origin. Mom’s front door no longer uses the shared dynamic warp. Avoid the previously failed mid-function `Field_InitMapEvents` approach.

`SAVE_MISC_DATA.centerHubOrigin` occupies the three former padding bytes at **0x2DD–0x2DF**: magic `CH` and a stable 1-based Center ID. The save chunk size and following field offsets do not change. Never reorder `gCenterHubDoors`; append future destinations. Older/invalid records fall back to Route 32. Loading a save inside the hub preserves both player position and origin; a save made in another legacy Center stays there until the player next enters a Center. Runtime reload/flash behavior still needs emulator playtesting.

The second hook, ARM9 **0x0203BB20** (`MapHeader_GetSpawnIdForDeathWarp`), uses the origin's original interior for blackout lookup, retaining the vanilla spawn table and each location's enabled/disabled blackout policy. Fly unlocks remain attached to the unchanged outdoor maps.

Validation: Docker `make test.nds -j24`, then `.venv/bin/python scripts/dev/verify_center_hub.py` inside Docker; run `python scripts/dev/verify_r32_outdoor_rod_guru.py` for the fisherman. Routing host tests: `gcc -w -DCENTER_HUB_HOST_TEST -Iinclude src/center_hub.c scripts/dev/test_center_hub.c -o build/test_center_hub && build/test_center_hub` inside Docker. In-game: enter from two different cities, exit to each original door, save inside/restart/exit, visit the basement and return, and verify Indigo's entrance remains normal.

### Hub Abra travel

The Psychic handler (object **7**, sprite **351**, local **(10, 19)**) and Abra (object **8**, follower tag **2563**, local **(11, 19)**) stand to the right of the entrance, both initially facing north. `scripts/build/patch_center_abra.py` appends slots **6/7** (scriptIds **7/8**) to member **233** after crafting; previous script bodies, relative branches, and warp indices are preserved. Text bank **381**, messages **32–37**. Fare is **$400**, checked before the map and again before departure. Cancellation, invalid/unvisited selections, insufficient money, and allocation failure never charge.

`src/abra_travel.c`, custom command **208/subcommand 6**, uses mode **0** to launch native Fly picker **0x0203EAB0**, mode **1** to consume/free its **0x2C-byte PokegearArgs** result in script environment field **20**, and mode **2** to validate/pay/start Teleport. The native callback waits for application exit without freeing arguments prematurely. Read/free the result before `RestoreOverworld` (command 150); restore/fade in the Center, then open/close the departure message before starting Teleport. Avoid the ordinary Town Map callback that frees args before selection can be read.

The picker retains saved Fly visit flags and uses the originating Center's exterior and special-spawn matrix coordinates for its marker/cursor. Transient `args.x/z` use the **neutral Indigo coordinate (28, 6)** solely for `Pokegear_GetCurrentRegion`, allowing both Johto and Kanto within this picker; `matrixX/Y` stay at the actual source. No overlay-101 hook, ordinary Fly change, real player-location change, Indigo map change, or visit-flag writes are needed. Before charging, validate the result against the vanilla Fly-enabled spawn table and flag **0x9B0 + entry flag**.

Native Teleport departure steps **0x0224C71C**, **0x0224C75C**, **0x0224C7D4** operate on the original **0x30-byte** effect environment. Start at step **2** to omit the party Pokémon cut-in: the static Abra provides the service, with no party move or badge requirement. After cleanup, **0x02053B04** starts arrival kind **2** (Teleport), using Fly's exact outdoor destination and special-spawn data. Last blackout spawn and saved Center origin are not repurposed. Towns without a Center use their ordinary Fly landing spot.

Before native step **2**, the service waits for purchase SE **1603** using native `IsSEPlaying` **0x02006184** so Teleport's SE **1613** does not interrupt it. Departure movement **0x02253820** accelerates (pause commands decrease from **2** to **1**, then no pauses); arrival movement **0x02253884** decelerates (pauses increase from **1** through **5**). The ARM verifier also checks those sequences in the packed ROM; animations themselves remain vanilla.

NPC idle facing: zone-event movement types **14/15/16/17** force **up/down/left/right** on their first update, overriding `facingDirection`. Both Abra service objects use **14**. Type **0** has no direction override (the vanilla Apricorn giver uses this with direction **3**, right). Do not use type **15** as a generic stand-still setting when another direction is intended; this also explains earlier fisherman-facing issues. Native movement table **0x020FD1F4**, initialization **0x02061690–0x020616B4**, update **0x0206166C**.

Validation: Docker `make test.nds -j24`; `python scripts/dev/verify_center_abra.py` checks compiled script flow/window/application transitions; `python scripts/dev/verify_abra_travel_arm.py` executes compiled ARM code with deterministic engine adapters (requires `unicorn`; session-local install supported). Tests cover argument layout, wait/free ordering, source marker, both-region context, all native landing entries, visited-only acceptance, cancellation, exact/insufficient funds, allocation failure, revalidation, charging, native animation API wiring, and unchanged blackout/origin bytes. These do not render GUI/effects: playtest selection/cancellation, both regions, Teleport departure/arrival, wallet, NPC tiles, and existing services in DeSmuME. Reload and re-enter the Center to refresh NPCs on an existing save.

### Hub researchers

**Design:** [World-7. Pokémon Research Society](DESIGN-WORLD.md#world-7-pokémon-research-society). Open release work is listed under [World](TODO.md#world-design-worldmd), [Items](TODO.md#items-design-itemsmd), and [Postgame](TODO.md#postgame) in the release TODO.

All three researchers begin with the Society greeting and a role introduction. The left researcher's **Unown**, **Plates**, and **Pokédex** lists use the most recent confirmed report. Command **208/subcommand 30** reads the three reported counts and missing-letter clue from persistent variables **0x4168–0x416B**. It returns the counts in **0x8000–0x8002** and the two contextual clue message IDs in **0x8003–0x8004**. Text bank **381** stores the clues in letter order (**216–242**) and in implemented Plate location order (**243–252**), with a fallback at the end of each range.

The middle researcher asks for confirmation before scanning Plates or running command **27**. On acceptance, the command saves the report and returns its three deltas in **0x8007–0x8009**. The totals reveal denominators separately at **24 Unown**, **14 Plates**, and **450 Pokédex species**. Successful token delivery plays the item fanfare. The right researcher only lists tiers for which the player holds a matching token. TM10 is exclusive to wild Unown.

The three former Union Room/link attendants at the top of shared Center 1F are now lab-coated researchers (sprite **338**, `SPRITE_GSASSISTANTM`). Objects **0/1/2** remain at local **(2,4)/(6,4)/(11,4)** and use scripts **9/10/11**.

`scripts/build/patch_center_researchers.py` appends the three researcher scripts and the fossil fanatic script to member **233**, preserving the eight earlier script bodies and their internal branches. Its zone event **163** patch assigns the researcher scripts and adds the fossil fanatic.

**Plate registration.** On a confirmed report, the middle researcher scans the Bag for all 17 typed Plates. Registration uses persistent event flags **2895–2911**, in item order **298–313** (Flame through Iron), then **644** (Pixie). Keep this mapping stable for existing saves. To register a held Plate, move it to the Bag before speaking to the researcher.

**Research progress.** Custom command **208/subcommand 27** reads existing save flags, caught Unown forms, and caught species in the 502-entry release roster from [Wilds-5](DESIGN-WILDS.md#wilds-5-pokémon-generations--content-scope). It outputs the Plate, Unown, and Dex counts, then the progress percentage and the Dex denominator in **0x8000–0x8004**. The displayed percentage is `2 × plates + forms + floor(38 × caught / 502)`. The totals message ID is returned in **0x800B**.

**Research tokens.** Tiers 1–5 use item IDs **2687–2691** in the Items pocket, with zero sale price, the prevent-toss attribute, and the existing S.S. Ticket icon. Command **27** grants pending tokens against a trial Bag copy, then records the highest issued milestone in persistent var **0x416E** with its high bit set. An older unmarked value is converted on the next successful delivery, with prior Rare Candy claims deducted. The grant count and retry status return in **0x8005/0x8006**. Keep the tier chain in its original order for save compatibility.

**Research redemption.** `src/research_rewards.c` holds the Tier 1–4 catalog. Command **29** checks eligibility for the literal reward ID while building the menu. Command **28** reads the selected ID from a script variable and spends one token of its tier only when delivery succeeds. Item and bundle claims and one-time Egg claims use two-bit fields in **0x416C–0x416D**. Rare Candy still uses **0x416F** so existing claims count toward the limit. Item bundles are applied to a trial Bag. Direct Pokémon and Eggs go to the first available PC slot when the party is full. Reward IDs match the menu in `scr_seq_center_unown.s` and the labels in text bank **381**. The Society's scrolling lists use highlight value **255** to preserve the open prompt.

The rewards researcher opens a scrolling local-text list for each tier, using the same list commands as Mom. On a successful exchange, command **28** returns up to five item/quantity pairs in **0x8000–0x8009**, or the gifted species in **0x8000**. The receipt count and kind are in **0x800A–0x800B**. The script names what was delivered and plays the matching item, Pokémon, or Egg fanfare.

**Dialogue and Bag limits.** The field message command uses an eight-bit text index even when the index comes from a script variable. Reuse retired lines or select another bank before adding a dialogue ID above **255**. In the scrolling lists, highlight value **254** replaces the prompt with a blank description. Use **255** when the question should stay visible. The Bag allocates **18 characters** per label, including the terminator. Keep the display names and related name forms in banks **222–224** and **829** in sync with **PRS Token T1–T5**.

**When adding Plate or Tier 5 content.** Register new Plate locations in the advice clue list in `src/script_new_cmds.c` and text bank **381** once their pickups are live. Tier 5 tokens already use the existing milestone sequence and Bag item. Keep the existing reward IDs and saved claim slots stable when adding new redemption options.

**Verification.** Packed-ROM checks exercised the report snapshot, all 50 token milestones, conversion of old token balances into Bag stacks, the 34 Tier 1–4 menu routes, reward receipts, and Egg fallback into the native PC slot copier. The full-PC case preserved the token and claim. The final prompt visibility and Egg delivery message and fanfare still need a DeSmuME playtest.

### Hub Nurse Joy rest service

The shared Center's existing Nurse Joy (zone-event 163, object 3, scriptId 1) now offers free rest instead of healing. `scripts/build/patch_center_rest.py` runs after Abra, repoints only slot **0** of script member **233** to `scr_seq_center_rest.s`, and appends the new body. At this patch stage the eight-entry table and other script pointers are preserved, and all existing payload bytes and NPC/event data stay at their original offsets; the subsequent researcher append expands the table and adjusts pointers uniformly. Indigo Plateau and other maps' Nurse scripts are untouched. Text bank **381**, messages **38–45**. Menu choices target **04:00 / 10:00 / 20:00**, matching the native morning/day/night boundaries; Cancel and B close without a fade or clock call. Rest closes the message, fades black, changes time, waits 30 frames, fades in and shows a completion message. No healing, payment, saved offset or new save fields are involved.

`src/game_clock.c` adds resident `sGameClockOffsetSeconds`, initialized to zero by loading overlay 129 on a fresh boot. All three accelerated RTC hooks apply `(scaled seconds + offset) % 86400`; the real async calendar remains unchanged. `GameClock_RestUntilHour` adds the forward difference to the requested hour and bounds the offset to one game day. Frozen scenes and an unavailable/locked RTC refuse the request without changing the offset. Existing frozen/fallback behavior is preserved. Script command **208/subcommand 7** resolves its hour argument through `GetScriptVar` and returns success in **0x800C**; the rest script supplies hour via **0x8000**. The usual clock consumers, including overworld lighting through `TimeToSec`, see the new time through their existing reads; the fade/pause gives field frames time to update. This does not implement virtual dates, daily-event advancement, or the remaining saved-RTC consumers listed in the clock section. Normal game saves do not retain the offset; emulator save states retain RAM and therefore do.

Validation: Docker `make test.nds -j24`; `python scripts/dev/verify_center_rest.py` executes all three installed packed ARM9 clock hooks with the compiled rest function, covering cumulative rests, midnight wraparound, continued 48× progression, unchanged real RTC/date buffers, invalid/frozen guards and fresh-boot reset. It also checks the actual compiled Nurse menu, all choices, Cancel/B, message-window lifecycle, blackout-only clock updates and fade-back on failure. Existing Center service checks cover preserved neighbors; hub verification covers Indigo exclusion. Playtest Nurse dialogue/menu, clock and lighting after rest/exit, ecology encounter period, and normal-save restart reset. Awaiting the first in-game rest-service smoke test.

### Hub Apricorn crafting

Overlay placement: `src/apricorn_craft.c` is a small resident dispatcher in 129; the transaction and colour table live in `src/field/apricorn_craft.c` in 131. `patch_level_up_evo_addrs.py` patches `ApricornCraftFieldAddr` to the Thumb entry `ApricornCraft_FieldRun` after linking both overlays and rejects entries at or above 129's origin. The dispatcher requires 131 already loaded; it never tries to load it over active code. Both quote and commit finish synchronously during field-script execution, before the script's fade/pause. `python scripts/dev/verify_apricorn_overlay.py` verifies packed placement, absence of the transaction implementation from 129, non-overlap, and the actual compiled dispatcher's loaded/unloaded/null guards and argument forwarding.

Measured Nov 18 relocation build: complete overlay 129 decreased from **32,301 to 31,977 bytes**, recovering **324 bytes net** and leaving **791 bytes free** in its 32 KiB window. The custom blob is **31,881 bytes**, excluding its 96-byte prefix. Host transaction tests, compiled dispatcher guards, packed placement, existing field pointer checks, Center scripts, Abra and cross-region Fly checks passed; the relocated NPC exchange still needs an in-game smoke test.

Relocation crash fix: the first packed version entered an imported Thumb Bag helper through an ARM linker trampoline (`PC=0x023D8744`). Generated linker assignments retain odd addresses but lack Thumb function metadata for direct BL relocation. The field implementation now uses explicit `LONG_CALL` aliases for quantity lookup, division and copy; existing add/remove imports already use indirect calls. Do not reintroduce implicit struct-copy, zero-loop-to-memset, or division helper calls here without checking their linked instruction-set transitions. `verify_apricorn_overlay.py` now executes the real packed field transaction and resident memcpy/division helpers, asserts Thumb state at imported helper entries, and covers quote, successful exchange, insufficient funds and capacity failure. Its original dispatcher-only test did not cover this failure. The `rom_gen.ld` Makefile rule depends on the resident ELF rather than `output.bin`, removing the field-link/address-patch dependency cycle.

The remaining vanilla gift giver in Route 32 1F (zone_event **163**, object **6**, local **(13, 17)**, facing left with movement **16** and initial direction **2**) now uses scriptId **6**, replacing the vanilla Lure Ball gift even on saves that already claimed it. `scripts/build/patch_center_apricorn.py` runs after the relearner patch, appends script slot **5** in member **233**, and preserves all original code and warp indices. The crafter moved 12 tiles right and one up from (1,18) to block the basement stair approach; the basement is reserved as his implied work area. Messages **25–31** are appended to bank **381**.

`src/field/apricorn_craft.c` (overlay 131) counts the eight craftable Apricorn stacks in the Bag. It exchanges them immediately at **one ball per Apricorn** using the Items-6 recipes. White Apricorns stay in the Bag. The fee is **100 × ceil(total / 10)** across all colours combined, with no fee for zero Apricorns. The confirmation quote prints fee hundreds followed by `00`, avoiding 16-bit script-var truncation for large fees.

Custom command **208/subcommand 5** takes mode **0** to quote or **1** to recheck and commit. It outputs total in **0x8000**, fee hundreds in **0x8001**, and status in **0x800C** (0 success, 1 empty, 2 insufficient money, 3 insufficient ball space, 4 temporary allocation failure). It simulates every removal/addition on a temporary Bag copy, checks the 999-per-ball stack limit, and only then commits the Bag and deducts money. The standard purchase sound plays only after a successful commit. No new save fields are needed.

Validation: compile/run `gcc -w -DAPRICORN_CRAFT_HOST_TEST -Iinclude src/field/apricorn_craft.c scripts/dev/test_apricorn_craft.c -o build/test_apricorn_craft && build/test_apricorn_craft` inside Docker. After building `test.nds`, run `python scripts/dev/verify_center_apricorn.py`, `python scripts/dev/verify_center_relearner.py`, and `python scripts/dev/verify_r32_outdoor_rod_guru.py`. The transaction test covers rounding, mixed colours, cancellation safety, exact/insufficient funds, a full ball pocket, stack overflow, rollback after a later colour fails, and fees above 65535 dollars. In-game testing should check the quote, colour outputs, inventory/money, and an already-claimed vanilla-gift save.

After a successful confirmation/exchange, the script closes the quote window, fades to black, waits **30 frames**, and fades back before the purchase sound and **“All done!”**. This is presentation only; it does not advance the accelerated clock or calendar. Declines and failed exchanges do not run the fade.

**Workbench recon (v2):** Kurt's house uses matrix **127** → land_data member **239**. Its event member **158** contains three character objects and no furniture object. The land member contains a **528-byte placed-prop block (11 × 48-byte records)** before its BMD model, with model IDs **1, 56, 143, 142, 71, 139**. This is a promising route for transplanting furniture, but the workbench's exact prop/model and its compatibility with the Center's area model resources still need visual identification; no furniture was changed for the first service version.

### Hub Move Relearner

The Move Relearner stands at local **(5, 19)** facing north in Route 32 1F (zone_event **163**, object **4**, sprite **332**, scriptId **5**). `scripts/build/patch_center_relearner.py` runs after the fisherman relocation and appends slot **4** to script member **233**, preserving the original bytecode and relative branches. Dialogue is appended at messages **17–24** in bank **381**. The Blackthorn service retains its existing behavior.

`armips/scr_seq/scr_seq_center_relearner.s` uses the existing party picker, eligibility command **466**, relearner application **467**, and result command **469**. Cost is **$300**, checked before opening the party picker and deducted only when the relearner returns success (**0**). Declining, cancelling either screen, selecting an Egg, having no eligible moves, or lacking money never charges the player. Existing expanded-learnset support in `armips/asm/levelup.s` remains in use.

After Docker `make test.nds -j24`, run `python scripts/dev/verify_center_relearner.py` to check event/script preservation and exercise the compiled bytecode's success/cancellation/payment paths. In-game testing still needs to verify party and move-selection screens, the taught move, and the money balance. Leave and re-enter the Center when loading an existing save inside it to refresh NPCs.

**Party-selection freeze:** the first hub script called `CloseMsg` again after returning from the party picker without creating another message window. Native `ScrCmd_CloseMsg` at **0x02041168** unconditionally clears/removes the window; it does not guard against a second close. Match the original Blackthorn sequence: print **message 24** after the eligibility check, then close it and fade to the move-learning screen. The bytecode verifier now tracks message-window state and rejects the old sequence before rebuilding. The existing ARM learnset patch also has a duplicate-filter issue observed in an isolated probe; that is separate from this window-lifecycle fix and was not changed here.

### Hub fossil restoration

**Design:** [World-5](DESIGN-WORLD.md#world-5-shared-pokémon-center-hub). The fossil fanatic uses Schoolboy sprite **146** at local **(3, 15)** in Route 32 Center 1F. `scripts/build/patch_center_researchers.py` appends object **9** to zone_event **163** and script ID **12** to member **233**. The script body is `armips/scr_seq/scr_seq_center_fossils.s` and uses bank **381**, messages **53–76**.

**Transaction.** New script command **26** scans the Bag for the seven Gen 1–4 fossils and restores the selected one at level **20** for **$500**. It removes the fossil from a temporary Bag copy before trying delivery, then commits the Bag and fee only if the Pokémon reaches the party or PC. A full party falls back to the first available PC slot, starting with the current box. Successful delivery updates the Pokédex in either case. Declining the offer displays a separate line and leaves the transaction untouched.

**Rock Smash order.** The packed field code tries the map's wild encounter first and calls the item check only if no battle starts. The item check has **80%** base odds, and the shared pool in `src/field/rock_smash_item.c` has **7 fossil slots out of 40**. With a 20% encounter rate and no modifiers, the chance of a fossil is **11.2% per rock**.

**Verification.** `python scripts/dev/verify_center_relearner.py` checks the fossil NPC and compiled script slot alongside the existing Center checks. The $500 offer and decline branch were verified in the packed ROM. In-game verification should cover canceling, exact funds, and delivery with a full party. The revised Gym Leader line pointing to the Center fanatic or Pewter Museum is in source and awaits the next ROM build.

## Fishing Rod guru NPCs

**Design:** [Wilds-4](DESIGN-WILDS.md#wilds-4-fishing-rod-progression).

**Ship status (Nov 2026):** Eight outdoor map entries and two fishing houses use shared rod progression. Build hooks in `narcs.mk`, text in `data/text/*.txt`, `scripts/build/check_rod_guru_text.py`. **Route 32** guru **obj 19** @ world **(466, 419)** beside the Center entrance (shared rod progression, no Yes/No); the interior fisherman is removed. Tier logic is global (`src/fishing_rod.c`, flags 117/189, Super = `hasitem`).

**Goal:** One shared fisherman script gives Old → Good → Super Rod based on Pokédex caught Water-type evolutionary families (any catch source). Dialogue is region-agnostic for reuse across gurus.

**Inventory (all guru sites):**

| Location | zone_event | scr_seq | msg | Patch prefix |
|----------|------------|---------|-----|--------------|
| Route 44 | `2_043` | `2_257` | 404 | `r44_rod_guru` |
| Route 34 | `2_035` | `2_237` | 384 | `r34_rod_guru` |
| Olivine fishing house | `2_216` | `2_918` | 610 | `r12_rod_guru` |
| Viridian | `2_047` | `2_741` | 452 | `viridian_rod_guru` |
| Vermilion | `2_051` | `2_776` | 483 | `vermilion_rod_guru` |
| Route 12 fishing house | `2_485` | `2_200` | 349 | `r12_rod_guru` |
| Fuchsia | `2_053` | `2_807` | 512 | `fuchsia_rod_guru` |
| Route 24 | `2_025` | `2_215` | 362 | `r24_rod_guru` |
| Route 25 | `2_026` | `2_216` | 363 | `r25_rod_guru` (mirror — same tile as R24) |
| Route 32 outdoors | `2_033` | `2_232` (scriptId 11) | 380 (messages 20–24) | `scripts/build/patch_r32_outdoor_rod_guru.py` |

**Guru coordinates:** Outdoor coordinates are world `(x, z)`; Route 32 Pokémon Center uses interior local coordinates.

- Route 44: world **(568, 183)**.
- Olivine fishing house: keep the original fisherman at **(5, 5)** and the exterior tile **(273, 248)** clear. The build copies the Route 12 fishing house script to member **918** in place of the Good Rod giveaway.
- Route 34 (Day-Care): world **(358, 409)**.
- Route 32 Pokémon Center: local **(4, 15)** (classic Fishing Brother spot).
- Route 24 / 25 border: world **(1320, 65)**; duplicate on zone_event **025** and **026** at the map seam.
- Viridian City: world **(1023, 264)**.
- Vermilion City: world **(1298, 304)**.
- Fuchsia City: world **(1230, 430)**.
- Route 12 fishing house: local **(5, 5)**. `scr_seq_r12_rod_guru.s` replaces the original Super Rod giveaway on script 1. Keep the exterior doorway at **(1429, 319)** clear.

**Matrix seam rule:** If a guru vanishes when crossing a route/city header boundary, duplicate the **same world `(x, z)`** on **both** adjacent `eventsBank` members and append the guru script to **both** `scriptsBank` members (different msg banks). Documented example: Route 24/25 below.

**Progression:** `FISHING_ROD_GOOD_FAMILIES` (default **5**) and `FISHING_ROD_SUPER_FAMILIES` (default **15**) in `include/config.h` / `armips/include/config.s`. Super Rod ownership is `hasitem(ITEM_SUPER_ROD)` — no save flag.

**C:** `src/fishing_rod.c` counts families via union-find on evolution data + dex caught flags. Script hooks: `Script_RunNewCmd` cases **1** (count) and **2** (remaining until next tier) in `src/script_new_cmds.c`.

**Flags:** `FLAG_GOT_OLD_ROD` (117), `FLAG_GOT_GOOD_ROD` (189).

**Item grants:** Use `giveitem_no_check` (wraps `std_give_item_verbose`) — same flashy obtain UI + fanfare as Mom’s Pass/Ticket grants. Do **not** use bare `giveitem` (silent, no fanfare). **`npc_msg` does not wait for A** — before each grant use `wait_button_or_walk_away` + `closemsg`, then `giveitem_no_check` (obtain UI waits for A on its own). **After** the grant, `closemsg` again (Mom script 0 line 116) — otherwise the “put in pocket” line sticks and the touch menu stays locked. Still **no Yes/No** before the grant (unlike vanilla fisherman).

**Text buffers:** Progress line uses `{STRVAR_1 52, 0, 0}` + script `TextNumber 0, var`. Do **not** use STRVAR type **50** (shows “GOLD” / points UI) or **51** (item names — “Good Rod” when buffer stale).

**Preserving map scripts.** Use `append_preserving_layout` in `tools/append_scr_seq_script.py` to grow the entry table and move the complete script body together. Entries can point backwards or share code. Slicing from one entry to the next broke signs, photography and story events on Route 12, Route 34, Olivine, Vermilion and Fuchsia. Route 44 appends the guru first and ferry second. After all patches, `python3 -m scripts.build.verify_rod_guru_layouts build/a012` checks the original entry offsets and the start of the guru script against the vanilla banks for the eight appended scripts. It checks the Olivine outdoor entry table, the unchanged Route 12 exterior and identical indoor scripts. Both houses have doorway checks.

**Recipe (appended gurus):** shared `scr_seq_*_rod_guru.s` → `tools/patch_scr_seq_<prefix>_rod_guru.py` on the inventory **scr_seq** member; `tools/patch_zone_event_*_rod_guru.py` on **zone_event**; append guru lines to the inventory **msg** bank. **`type=0`** + map `scriptId` for talk NPCs; **`type=1`** + 3000-range script for vanilla bridge fishermen (not your guru). After `make`: `python3 scripts/build/verify_<prefix>_rod_guru_scr_seq.py build/a012/2_<NNN>` and matching `scripts/dev/verify_*_zone_event.py` — see [`scripts/README.md`](../scripts/README.md) rod-guru list.

**Reference — Route 44 (outdoor matrix):** header **46**, zone_event **043**, scr_seq **257** (not **260** = Route 47), msg **404**; guru obj **15** @ **(568, 183)**, slot **3** / scriptId **4**, lines **2–6**. **Olivine:** header **77** → events **074**, scr_seq **911**, msg **604** (member **077** is Ecruteak Gym).

**Wrong-ID traps (once):** pret `046_R44` ≠ walkable R44 (**043**); Ice Path junction **046/090**; scr_seq **260** = R47. **ID recon:** pret `map_headers.h`, `find_msg_text.py`, in-game coords, [Field map IDs](#field-map-ids-dont-mix-them-up).

**Route 24 / 25 seam:** guru @ world **(1320, 65)** — duplicate object + scr_seq append on **both** **025**/**215**/**362** and **026**/**216**/**363** (see inventory table).

**Route 32:** for World-5, the guru now stands outside at world **(466, 419)** beside the Center door **(468, 419)**. The build patch removes interior objects 4/5, appends outdoor script 11 while preserving the original route bytecode and relative branches, and uses outdoor text bank 380. The hub relearner subsequently occupies interior object 4 with a new script; the original scripts in member 233 remain intact. Verify after building with `python scripts/dev/verify_r32_outdoor_rod_guru.py`; check placement and conversation in-game.

**Gym-area story skip (Radio Tower / Elm phone coord):** vanilla **coord script 2** at world **(272, 239)** (west of the gym) when **`VAR_UNK_4078`** is 0 — not the rival hide flag (**470**). Mom intro sets **4078 → 1** (`openworld_story_skip_flags.inc`); **`tools/patch_scr_seq_olivine_gym_story.py`** disables the Gym coordinate and Rocket frame scripts separately in scr_seq **911** slots **1** and **2**; **`tools/patch_zone_event_olivine_gym_story.py`** removes the coord from **074**.



## Elemental stone early-evolution proof of concept

`include/stone_level_evolution.h` supplies the shared rule: Fire/Water/Leaf/Thunder/Ice/Dusk Stone or Metal Coat must match either evolved type (Fire/Water/Grass/Electric/Ice/Ghost/Steel respectively). The evolution method must be plain `EVO_LEVEL`, and the requirement is `max(1, ceil(normalLevel * 0.90) - 3)`. Only the target species/form’s personal types are checked; a type lost on evolution does not qualify. Nosepass additionally has a native Metal Coat item entry alongside Thunder Stone in `data/Evolutions.c`. Early item evolution unconditionally excludes targets Metang and Metagross, preserving both Beldum-family level evolutions. The generic acceleration rule adds no evolution entries or saved modifiers; Nosepass’s explicit Metal Coat option is a separate native item entry. Existing explicit item methods take priority in `src/individual/GetMonEvolutionInternal.c`. Both item-check and item-use contexts resolve through this path; `CanUseItemOnMonInParty` explicitly routes matching level-up cases through the item-use resolver before the existing bag-consumption gate.

`GetStoneLevelEvolutionRequirement` in `src/pokemon.c` dispatches to the evolution overlay, whose internal reader reads the full evolution NARC record, including its trailing terminator, for the shared threshold. `PartyMenu_PrintEvoStoneCompatString` replaces ARM9 `0x0207DC20` via `hooks`; its original caller remains in place. The resident hook forwards to the evolution overlay for rendering; the renderer calls its local requirement reader directly, avoiding nested overlay loads. Below-level compatible Pokémon display `LVnn` in the existing compatibility window. Native ABLE/UNABLE strings and palette are retained. The hook address and call signature were checked against ARM9 disassembly and pret’s `party_context_menu.c`.

Verification: Docker/Linux `python3 scripts/dev/verify_stone_level_evolution.py` compiles the actual requirement reader, item-resolution branch, and menu-label function against the current evolution data. Tests cover all seven items, target types, hybrid rounded thresholds, immediate targets, native stone methods, wrong types/items, final forms, move-known exclusions, eggs, and LV35/ABLE/UNABLE output. In-game menu rendering and evolution animation still require playtesting. Design: [Items-3](DESIGN-ITEMS.md#items-3-evolution-methods-trade--stones).


## Eevee supplementary player evolution methods

`data/eevee_extra_evolutions.h` authors eight supplementary methods: mossy rock, icy rock, Route 10 magnetic field, Dawn/Sun → Espeon, Dusk/Moon → Umbreon, and Shiny → Sylveon. `include/eevee_evolutions.h` merges them into a temporary **16-entry** Eevee buffer in `GetMonEvolutionInternal`; all resolver loops use the per-species count. `MAX_EVOS_PER_POKE` remains **9**, and `data/Evolutions.c` plus all evolution NARC records keep their original size. Other readers, including early-stone hints, fishing family checks, and Eviolite checks, continue reading the original records. The same shared resolver source supplies field and battle evolution overlays.

The merge preserves Eevee’s first six native entries (five stones and Fairy-move friendship), inserts the eight supplementary methods, then retains daytime/nighttime friendship. The ninth native slot is empty and excluded from Eevee’s active count. Consequently Fairy-move friendship wins over location, and all three location methods win over ordinary friendship. Explicit item choices work at any level; no level-only path is added. Encounter-stage TSV rules are separate and unchanged.

Verification: `python3 scripts/dev/verify_stone_level_evolution.py` in Docker/Linux checks all ten Eevee item choices, both friendship outcomes, all four mossy/icy maps, Route 10, Fairy-move priority, the 16-versus-9 entry counts, and absence of a level-only fallback, alongside existing early-item regressions. Included in the successful Nov 17 playable-ROM build; new methods still need in-game confirmation.

## Evolution-service overlay relocation

The field and battle evolution overlays (133 and 134) expose a three-pointer `EvolutionOverlayApi` table at the start of their load regions, **0x023C0400** and **0x021FBE60**. Both linker scripts place `.evolution_api` first. The entries resolve evolution targets, read early-item level requirements, and render the party compatibility label. **The load address is now data, not a Thumb function entry: do not call `base | 1`.** Resident wrappers in `src/pokemon.c` and `src/party_menu.c` call through the table defined in `include/evolution_overlay.h`.

`OpenEvolutionOverlay` reuses an already-loaded evolution overlay without taking ownership. Otherwise it selects the alternate overlay when the battle extension or item-use overlay is loaded, preserving the existing shared-address protection. `CloseEvolutionOverlay` unloads only overlays owned by that call. The relocated renderer calls its local requirement reader directly. Unrelated item checks return before loading an evolution overlay. No field-overlay code calls or additional overlay IDs are introduced.

**Measured Nov 17 full build:** overlay 129 decreased from **30,629 to 30,273 bytes**, recovering **356 bytes** and leaving **2,399 bytes free**. Each evolution overlay uses **2,824 bytes**, within its existing region. The relocated readers and renderer live in those overlays, with only dispatch and item filtering remaining in 129.

Docker/Linux checks: `python3 scripts/dev/verify_stone_level_evolution.py` covers behavior and the actual resident dispatchers with mocked load ownership. After a full ROM build, `python3 scripts/dev/verify_evolution_overlay.py` checks both linked API tables, Thumb function pointers, region bounds, absence of the relocated implementations from overlay 129, and exact packed-ROM contents for overlays 129, 133, and 134. Menu responsiveness, early item use, ordinary level-up evolution, and nested item-use overlay loading still need in-game confirmation after the relocation.
