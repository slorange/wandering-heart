# Pokémon Wandering Heart — World & Travel

> Transportation, route gating, HMs, field moves, living trainers, services, and accelerated time.
>
> **Index:** `[DESIGN.md](DESIGN.md)` · **Wilds:** `[DESIGN-WILDS.md](DESIGN-WILDS.md)` · **Story:** `[DESIGN-STORY.md](DESIGN-STORY.md)`

## Sections

| Section | Status |
| ------- | ------ |
| [World-0. Open-World Principles](#world-0-open-world-principles) | DECIDED |
| [World-1. World Transportation](#world-1-world-transportation) | IMPLEMENTED |
| [World-2. Routes and Content Gating](#world-2-routes-and-content-gating) | IMPLEMENTED |
| [World-3. HMs and Field Moves](#world-3-hms-and-field-moves) | IMPLEMENTED |
| [World-4. Accelerated day/night cycle](#world-4-accelerated-daynight-cycle) | IMPLEMENTED |
| [World-5. Shared Pokémon Center Hub](#world-5-shared-pokémon-center-hub) | IMPLEMENTED |
| [World-6. Unown collection quest](#world-6-unown-collection-quest) | IMPLEMENTED |
| [World-7. Pokémon Research Society](#world-7-pokémon-research-society) | PARTIALLY IMPLEMENTED |
| [World-8. Day Care, Breeding & EV Training](#world-8-day-care-breeding--ev-training) | IMPLEMENTED |
| [World-9. Living trainers](#world-9-living-trainers) | PROTOTYPED |

---

# World-0. Open-World Principles

**Status: DECIDED**

> **Travel is open. Content can still be dangerous or gated.**

The player should generally be able to **travel between cities regardless of badge count** — trains, ships, and local paid bypasses instead of story errands blocking the map ([World-1](DESIGN-WORLD.md#world-1-world-transportation), [Story-3](DESIGN-STORY.md#story-3-story-and-script-policy)).

That does **not** mean that every route, dungeon, grass patch, encounter, or optional area must be immediately appropriate for a new trainer. Dungeons stay behind **HM and badge-order field unlocks** ([World-3](DESIGN-WORLD.md#world-3-hms-and-field-moves)); a handful of **badge guards** protect endgame corridors such as the League approach ([World-2](DESIGN-WORLD.md#world-2-routes-and-content-gating)). Where geography would force everyone through a high-tier gauntlet, **paid ferries and lifts** offer a way around without closing the region entirely.

Because the player may **start in any of eighteen cities** ([Story-1](DESIGN-STORY.md#story-1-starting-city-and-home)), the world must not behave as if every chosen hometown were late-game: wild levels scale with **distance from that start**, not with badges on the grass ([Wilds-1](DESIGN-WILDS.md#wilds-1-starting-city-distance-based-wild-level-caps), [Wilds-2](DESIGN-WILDS.md#wilds-2-wild-pokémon-level-range)), and HM-gated areas can enforce **minimum** caps so a nearby start city does not under-level Whirlpool or Waterfall content. Trainer battles scale with **badges earned**, not with map position ([Battle-2](DESIGN-BATTLES.md#battle-2-badge-level-caps)), while the player’s own level cap keeps early parties from outleveling the curve. All **sixteen Gyms** remain viable in **any order**; only Victory Road / League and postgame peaks expect the full badge set ([Battle-3](DESIGN-BATTLES.md#battle-3-gyms)).

Progression favors **exploration and a large roster**, not route attrition: fights are tuned as **single encounters** with recovery afterward ([Battle-1](DESIGN-BATTLES.md#recovery)), trainer battles aim for **symmetry** with the player ([Battle-1](DESIGN-BATTLES.md#items)), and renewable **TMs, stones, and evolution items** in shops reduce one-shot scavenger hunts ([Items-2](DESIGN-ITEMS.md#items-2-tms), [Items-3](DESIGN-ITEMS.md#items-3-evolution-methods-trade--stones), [Items-4](DESIGN-ITEMS.md#items-4-shops)). Fishing rod tiers and a separate **Water-type catch** track add optional progression off the badge ladder ([Wilds-4](DESIGN-WILDS.md#wilds-4-fishing-rod-progression)).

---

# World-1. World Transportation

**Status: IMPLEMENTED**

Most traditional story roadblocks should be removed ([Story-3](DESIGN-STORY.md#story-3-story-and-script-policy)).

Transportation systems should allow broad world traversal from early in the game.

These include:

- Goldenrod/Saffron Train
- Olivine/Vermilion **S.S. Aqua**
- local paid route/cave bypasses
- Pokémon Center Abra transportation before Fly HM unlock

## Paid ferry NPCs

**Route 42** Ecruteak ↔ Mahogany water skip.

**Route 40 (Olivine) ↔ Cianwood** — Route 40 Surf gate removed.

**Route 31 ↔ Route 45 (Dark Cave)**

**Route 46 → Route 45 (mountain lift)**

**Blackthorn ↔ Route 44 (Ice Path bypass)**

**Pallet Town, Cinnabar Island, Seafoam Islands, and Fuchsia** with a 3-destination menu to any of the other stops.

## SS Aqua (Olivine ↔ Vermilion)

Mom gives the Trainer the S.S. Ticket. The ship sails both ways every day. Passengers can leave without completing the sailor battle or the granddaughter’s hide-and-seek game. The grandfather gives one Ability Patch for finding her, and the search carries over between voyages. The captain shares a hint about Plates scattered across both regions and gives no items.

## Abra fast travel

Pokémon Centers may contain an Abra transportation service ([World-5](#world-5-shared-pokémon-center-hub) — shared hub desk).

---

# World-2. Routes and Content Gating

**Status: IMPLEMENTED**

Before [Wilds-1](DESIGN-WILDS.md#wilds-1-starting-city-distance-based-wild-level-caps), the plan was to gate large parts of the map with badge checks, HMs, guards, and ferries so every city stayed reachable while wild areas stayed “appropriate” for progression. **That model is retired.** Cities stay open via [World-1](DESIGN-WORLD.md#world-1-world-transportation) (ferries, trains, Aqua, etc.); wild difficulty is distance-based ([Wilds-1](DESIGN-WILDS.md#wilds-1-starting-city-distance-based-wild-level-caps)), not badge-guarded grass. HM milestone locks for dungeons and routes remain in [World-3](DESIGN-WORLD.md#world-3-hms-and-field-moves).

**Pokémon League Reception Gate** — guards check the exit you’re taking. You can always enter the junction from any direction.

- **East to Route 22** — open at all times.
- **South to Route 26** — requires **12 Gym Badges**, matching the [Waterfall unlock](#badge--field-abilities).
- **North to Victory Road** — requires **all 16 Gym Badges** to continue toward Route 23 and the Pokémon League.
- **West to Route 28 and Mt. Silver** — open only to **Pokémon League Champions**. Earning all 16 badges alone is insufficient.

If you don’t qualify, the guard explains the requirement and moves you back one step. Once you qualify, you can walk through without interruption or talk to the guard for confirmation.

**Cerulean Cave** opens to Pokémon League Champions under the same rule as Mt. Silver. Defeating Blue alone does not grant access.

After earning the Boulder Badge, Trainers can meet Brock in Diglett’s Cave at any time. He offers a Thunder Fang Rhyhorn for Bonsly once. Declining the trade or having already traded lets Trainers take a photo with him. Brock remains available at Pewter Gym.

**Route 2** connects Viridian City to Vermilion City through Diglett’s Cave before the second badge. The northern shortcut to Pewter City still requires Cut. Until then, Trainers travel through Viridian Forest.

**Routes 5 and 6** connect through the Underground Path beneath Saffron from the start. Uncle Rage gives TM64 Explosion once for talking to him. The east–west Underground Path between Routes 7 and 8 remains sealed.

**Route 27** can be explored from either direction. Surf lets Trainers reach the western shore from New Bark Town. Waterfall is required to cross Tohjo Falls. The guide explains the regional border when approached and lets passing Trainers continue uninterrupted.

The Route 29 ↔ Route 46 gatehouse is open in both directions from the start.

---

# World-3. HMs and Field Moves

**Status: IMPLEMENTED**

Field abilities unlock by **badges earned** (any Gym order): when badge count hits a row below, the defeating Gym Leader grants that unlock with badge + TM ([Battle-3](DESIGN-BATTLES.md#first-defeat-rewards)). Vanilla HM fetch quests and tutors are removed ([Story-3](DESIGN-STORY.md#story-3-story-and-script-policy)).


## Badge → field abilities

| Badges | Unlock | Notes |
| ------ | ------ | ----- |
| 1 | **Flash TM** | Sold in the general shop. Cave entry depends on whether a Pokémon knows Flash. |
| 2 | **Cut** (HM01) |  |
| 3 | **Rock Smash** (HM06) |  |
| 4 | **Headbutt** | Sold as a TM in the general shop. |
| 5 | **Fly** (HM02) |  |
| 6 | **Surf** (HM03) |  |
| 7 | **Strength** (HM04) |  |
| 10 | **Whirlpool** (HM05) |  |
| 12 | **Waterfall** (HM07) | Opens the crossing through Tohjo Falls and the south exit of the Pokémon League Reception Gate. |
| 14 | **Rock Climb** (HM08) | Whichever Leader awards the 14th badge gives HM08. No call from Professor Oak or visit to Pallet Town is required. |

Badge counts not in the table get Badge + TM only

**Unchanged vanilla** (learn move, party menu — not badge-gated): Sweet Scent, Dig, Teleport.

## Flash and Headbutt

TM05 has been changed from Roar to Headbutt. Badge **1** puts Flash in the general shop. Badge **4** puts Headbutt there. The Leader who crosses that count mentions the shop instead of handing over an HM.

Walking into Dark Cave or Rock Tunnel requires a Pokémon that knows Flash. The game checks the party first, then the PC in box and slot order. If it finds a user, that Pokémon automatically uses Flash after entry and the cave stays lit between its floors or sections. Otherwise, the player sees “This cave is too dark to enter”. Entry has no badge or TM requirement.

---

# World-4. Accelerated day/night cycle

**Status: IMPLEMENTED** 

HGSS's real-world clock is replaced by an accelerated in-game clock. 30 real minutes = one in-game day.

Applies to:
- Overworld tint, Pokégear clock, ecology land period, evolutions. 
Does not apply to: 
- Bug Catching Contest timer, Calendar date, Daily rollovers

**Pokémon Center rest:** Nurse Joy can advance the time of day for the current session ([World-5](#world-5-shared-pokémon-center-hub)). Restarting the game restores the real-clock-based schedule; the calendar date stays unchanged.

---

# World-5. Shared Pokémon Center Hub

**Status: IMPLEMENTED**

## Design Goal

Pokémon Centers are **optional convenience hubs** with the same services across Johto and Kanto.

[Post-battle healing](DESIGN-BATTLES.md#recovery) and the Portable PC cover routine healing and storage on the road, so Centers offer services such as fast travel, move relearning, and fossil restoration.

**Portable PC** — Tap **PC (X)** or press **X** on the overworld Pokémon screen to deposit, withdraw, or organize Pokémon.

## Services

| Service | Description | Status |
| ------- | ----------- | ------ |
| **Abra fast travel** | Pay $400 to choose a visited destination on the travel map, then Teleport to its usual Fly landing spot. | Implemented |
| **Move Relearner** | Relearn moves for $300 per successfully learned move. | Implemented |
| **Rest / pass time** | Nurse Joy offers free rest until morning (4:00 AM), daytime (10:00 AM), or night (8:00 PM), replacing her healing interaction. The time shift lasts for the current session and resets on a fresh game start; the calendar date stays unchanged. | Implemented |
| **Apricorn crafting** | Instantly exchange eligible Apricorns in the Bag for specialty balls, one per Apricorn, for $100 per ten Apricorns rounded up. The eight recipes follow [Items-6](DESIGN-ITEMS.md#items-6-apricorn-economy--poké-ball-rebalance). | Implemented |
| **Fossil restoration** | A fossil enthusiast revives any of the seven Gen 1–4 fossils for $500. The restored Pokémon is level 20 and goes straight to the PC if the party is full. If both the party and PC are full, the player keeps the fossil and the fee. | Implemented |

[World-7](#world-7-pokémon-research-society) covers the hub's Research Society, which records discoveries and redeems research tokens.

Other services may be added as future systems develop. Keep location-specific shops and rewards in the world when they provide a meaningful reason to explore.

## Shared Interior

Outdoor Pokémon Center entrances lead to a shared interior, tracking the originating Center so the exit returns to the correct outdoor door. The return destination persists when the player saves and restarts inside the Center. Indigo Plateau remains separate, preserving its unique layout and League access.

Individual Centers’ NPCs do not carry over into the shared interior. The actual Pokemon Center used is the Route 32 one, and all vanilla npcs have been removed.

---

# World-6. Unown collection quest

**Status: IMPLEMENTED**

Collect all **28 Unown forms** across Johto and Kanto on a fresh run. Each **unique form caught** and registered in the Pokédex **permanently** improves **all Unown** and increases **Hidden Power's base power for every Pokémon**. Wild encounters provide all 28 forms.

## Progression

Unown's base stats and Hidden Power's base power scale linearly from 0 unique forms caught to 28.

| Track | At 0 forms | At 28 forms |
| ----- | ---------- | ----------- |
| **BST** (HP / Atk / Def / Sp. Atk / Sp. Def / Speed) | 66 / 44 / 44 / 66 / 44 / 44 (**308** total) | 150 / 100 / 100 / 150 / 100 / 100 (**700** total) |
| **Hidden Power (all Pokémon)** | **60** BP (not IV-dependent) | **100** BP |

Unown's base catch rate falls geometrically from **255** on the first new form to **3** on the 28th. With `n` unique forms already caught, the base catch rate is `round(255 × (3 / 255)^(min(n, 27) / 27))`. Each new form divides the unrounded rate by about **1.18**. Integer rounding can give adjacent stages the same rate. Duplicate catches leave the rate unchanged, and the rate stays at **3** after completion.

- **Hidden Power type** stays **IV-dependent** until the player sets it with an Arceus Plate ([World-7](#hidden-power)). The plate is not consumed.
- **Typelessness (Unown only):** Unown has no type weaknesses, resistances, immunities, or STAB, even when its ability is suppressed.
- **Ability (Unown only):** **Runic Power** multiplies ordinary move damage by **1.33×**. Ability suppression disables the damage bonus. Fixed-damage moves keep their stated damage.
- **EV yield:** **1 HP** and **1 Sp. Atk**.
- **Wild held item:** Wild Unown have a **50%** chance to hold **TM10 (Hidden Power)**. This is the only way to obtain TM10.

## Moveset

| Level | Moves |
| ----- | ----- |
| 1 | Ancient Power, Ominous Wind, Silver Wind, Hidden Power |
| 15 | Teleport |
| 30 | Safeguard |
| 45 | Recover |
| 60 | Perish Song |

The level up set is meant to make it harder to catch Unown as the level increases. Unown cannot learn any TMs. 

## Encounter locations

Each location’s **theme word** lists the **unique letter forms** that can appear there. Letters may overlap between locations.

| Location | Theme / available forms | Location | Theme  | Location | Theme  |
| -------- | ------------------------ | -------- | -------- | -------- | -------- |
| Ruins of Alph | RUINS + ALPH + UNOWN | Bell Tower | BELL | Rock Tunnel | ROCK |
| Dark Cave | DARK | Mt. Mortar | MORTAR | Diglett's Cave | DIG |
| Union Cave | UNION | Lake of Rage | RAGE | Seafoam Islands | FROST |
| Slowpoke Well | SLOW | Ice Path | ICE | Victory Road | VICTORY |
| Ilex Forest | ILEX | Dragon's Den | DRAGON | Tohjo Falls | TOHJO |
| Sprout Tower | GROW | Whirl Islands | WHIRL | Cinnabar Island | MAGMA |
| Burned Tower | BURN | Mt. Moon | MOON |

### Endgame and exclusive forms

- **!** roams **Johto** and **?** roams **Kanto** once all four Ruins of Alph picture puzzles are solved. After the final drop and landing, a Pokégear sound plays and a one-time message announces both roamers. Their distinct icons show their current routes on the Pokégear map. The Research Society's roaming Unown hint unlocks at the same milestone. Both are level 45 and subject to the normal catch level cap.
- **Roamer escape** — Sleep and freeze prevent all roamers from fleeing. A flee attempt advances the sleep countdown or rolls for thawing. A roamer can flee on the same turn it wakes or thaws if it can escape normally.
- **Q** is exclusive to **Mt. Silver** and **Z** to **Cerulean Cave**.
- **V** and **Y** — **Victory Road only** ([World-2](#world-2-routes-and-content-gating) **16-badge** gate).

### Wild encounter rules

- At each designated location, **5%** of eligible wild encounters are **Unown** instead of the normal slot species. An **Unown in the lead slot** raises that chance to **50%**.
- When Unown is selected, pick **uniformly** among that location’s allowed forms; otherwise use normal encounter tables.
- Applies to **grass**, **cave**, **Surf**, **Rock Smash**, and **Headbutt**. Does **not** apply to **Fishing**.
- The encounter rooms inside the **Ruins of Alph** have a **100% Unown** rate with the letters RUINS + ALPH + UNOWN. The outside area uses the usual 5% or 50% rate with the same letters.

### Other notes

- **Caught indicator:** Show the wild **Poké Ball icon** for Unown **only when that exact form** was caught before — not when any Unown was caught.
- **Repeat Ball:** Its catch bonus applies to Unown only if the player has already caught that exact form.
- Caught Unown forms count toward [Society progress](#progress-tracking). See [planned completion rewards](#planned-completion-rewards) for the collection bonus.

---

# World-7. Pokémon Research Society

**Status: PARTIALLY IMPLEMENTED**

The Pokémon Research Society has representatives in every [Pokémon Center hub](#world-5-shared-pokémon-center-hub). The left researcher explains the Society and offers advice. The middle researcher asks the player to hand in discoveries, reports progress, and issues research tokens. The right researcher trades tokens for rewards.

Advice unlocks as the player hands in discoveries. The Society tracks Arceus Plates, [Unown forms](#world-6-unown-collection-quest), and Pokédex entries. Its rewards include items and Pokémon unavailable through regular ecology, including additional starters and, eventually, legendary or mythical Pokémon.

The Route 2 aide directs new Trainers to the Pokémon Research Society at any Pokémon Center. After the first reported Pokédex entry, Unown form or Plate, the aide gives one Bottle Cap. Even a report worth less than 1% qualifies. If the Bag is full, the Trainer can return for the gift.

## Plate research

The full plan distributes **17 Plates** across Johto and Kanto, including the Pixie Plate. The researcher registers Plates in the Bag and the player keeps them. Some locations are reserved for the postgame so the final reward requires becoming Champion.

- **Meadow** — Sprout Tower
- **Insect** — Lapras’s former spot in Union Cave
- **Pixie** — the Route 34 Trainer trio
- **Iron** — Olivine Lighthouse
- **Fist** — Kiyo in Mt. Mortar
- **Splash** — Red Gyarados at the Lake of Rage
- **Icicle** — Ice Path 1F, where Waterfall used to be
- **Draco** — the elder in Dragon’s Den
- **Dread** — the man in Dark Cave
- **Earth** — Hidden room behind Tohjo Falls
- **Stone** — Rock Climb gated in Rock Tunnel
- **Zap** — Power Plant Manager after Zapdos is caught/defeated
- **Spooky** — Mr. Fuji if lead mon has 220 friendship
- **Mind** — Copycat quest
- **Toxic** — Cycling Road Biker Challenge
- **Flame** — Blaine on Cinnabar Island after earning the Volcano Badge
- **Sky** — Outside Mt. Silver

### Held Item Buff

Held typed Plates have been buffed from a **1.20×** multiplier like other type boosting items, to **1.35×**.

### Hidden Power

Using a Plate on a Pokémon sets its Hidden Power to the Plate's type. The player keeps the Plate.

## Progress tracking

The three research tracks contribute to a shared progress total. Plates account for **34%**, Unown forms for **28%**, and caught Pokédex entries for **38%**. The Pokédex track includes all **510 species** in [Wilds-5](DESIGN-WILDS.md#wilds-5-pokémon-generations--content-scope). Each plate adds **2 percentage points**, each Unown form adds **1 percentage point**, and roughly **13 Pokédex entries** add **1 percentage point**. The Society displays the three counts and rounds the overall percentage down to a whole number.

Players earn one research token at each 2% milestone. The tier sequence from 2% to 100% is `1, 1, 1, 2, 1, 1, 2, 1, 2, 1, 2, 1, 3, 2, 1, 3, 2, 1, 3, 4, 3, 1, 2, 2, 5, 3, 2, 4, 1, 3, 2, 3, 4, 2, 5, 3, 5, 4, 5, 3, 5, 4, 5, 3, 5, 4, 5, 4, 4, 4`. In total this awards 12 Tier 1, 11 Tier 2, 10 Tier 3, 9 Tier 4, and 8 Tier 5 tokens. The middle researcher issues unclaimed tokens when the player checks in. Each tier stacks in the Bag, and players cannot sell, toss, or give away tokens.

## Tiered Rewards

Players redeem tokens for Pokémon or items. Tiers 1–4 are available, and Tier 5 rewards are planned. The researcher shows available tiers for which the player holds a token. Already-caught Pokémon are hidden, and items can only be claimed the listed number of times.

| Tier | Pokémon rewards |
| ---- | --------------- |
| 1 | Kecleon, Delibird, Spinda, Chatot, 3x apricorn bundle, 3x rare candies, 2x evo item bundle |
| 2 | 12 starter Pokémon, evo item bundle, bottle cap bundle |
| 3 | Togepi, Wynaut, Riolu, Lapras, Munchlax, Spiritomb, evo item bundle, bottle cap bundle, mint bundle, Ability Capsule |
| 4 | Ability Patch x3, Gold Bottle cap x3, mint bundle x3 |
| 5 | Six Mythical Pokémon opportunities, Masterball x2 |

Togepi, Wynaut, Riolu, and Munchlax are awarded as Eggs. The other Pokémon in tiers 1–4 are awarded at level 10. Pokémon and Eggs go to the PC if the party is full. Each Egg reward can be claimed once.

Each Apricorn bundle contains five Apricorns in each of four distinct random colors. Each Rare Candy claim gives five candies, up to three claims. Each evolution bundle grants four independent draws from the evolution stones and dedicated evolution items used by the release roster. Fire, Water, Leaf, and Thunder Stones have twice the weight of each other item. Each Bottle Cap bundle gives three Bottle Caps. Each mint bundle gives an Adamant Mint, a Modest Mint, and three other distinct random mints.

### Planned Tier 5 rewards

Tier 5 generally gives players a clue about a sighting or an encounter. Manaphy is awarded as an Egg.

- **Mew** — Nugget Bridge or outside the S.S. Aqua
- **Deoxys** — the Route 3 meteorites
- **Manaphy** — Egg reward
- **Celebi** — GS Ball reward
- **Shaymin** — Erika's Gym
- **Jirachi** — Olivine Lighthouse

## Planned completion rewards

Registering every plate earns the **Azure Flute**. Bringing it to the Ruins of Alph brings us to the Sinjoh Ruins for an Arceus encounter.

The rewards for completing the Unown collection and the Pokédex are undecided.

---

# World-8. Day Care, Breeding & EV Training

Egg production, IV training, and EV training progress during gameplay.

## Johto Day Care

### Breeding

- Preserve vanilla breeding eligibility and classify each pair as compatible or incompatible. All compatible pairs produce eggs at the same rate regardless of species or original Trainer.
- Randomize egg production, averaging one egg every six minutes of gameplay (five per in-game day).
- Store up to five uncollected eggs. Production pauses while storage is full.
- Uncollected eggs stay in storage when the player swaps or withdraws either parent. The player can take the whole batch or permanently leave it with the Day Care Man to rehome.
- When collecting Eggs, fill open party slots first and send the rest to the PC. If there is insufficient space for the full batch, the Eggs stay with the Day Care Man.
- Remove incense requirements. Pokémon always produce their baby forms where applicable.
- Preserve Everstone Nature inheritance.
- Each Egg hatch cycle takes 64 steps.
- Calculate each offspring IV independently using `max(random(0, 31), floor((parentA_IV + parentB_IV) / 2))`.

### IV training

- Replace passive EXP gain with IV training. Select a Pokémon from the party or the PC when depositing. Withdrawn Pokémon go to the party if it has room, or to the PC.
- Each Pokémon gains 12 IV points per in-game day, one point at a time. Each point goes to a randomly selected stat below 31. The same stat can be selected multiple times.
- Charge a ₽300 base fee plus ₽300 per IV point gained, payable upon withdrawal.
- Training and billing stop for each Pokémon when all six IVs reach 31.
- The player receives a Pokégear call when training brings all Pokémon currently deposited to perfect IVs.

## Route 5 Pokémon Training Camp

The girl runs EV training in the former Day Care house on Route 5.

- Accept up to five Pokémon from the party simultaneously. Withdrawn Pokémon go to the party if it has room, or to the PC.
- Select one of the six stats for all enrolled Pokémon to train.
- Each Pokémon gains one EV in the selected stat every 25 seconds of gameplay, or 72 per in-game day.
- Charge ₽50 per EV gained, payable upon withdrawal.
- Pokémon remain enrolled until withdrawn.
- Respect the 252 per-stat and 510 total EV caps.
- Automatically remove EVs from randomly selected other stats with EVs when needed to make room. Protect the highest off-target stat. Ties protect the first stat in the training program menu.
- Training and billing stop for each Pokémon when its selected stat reaches 252 EVs.
- The player receives a Pokégear call when training brings all Pokémon currently enrolled to 252 EVs in the selected stat.

## EV removal

- Existing EV-reducing berries adjust individual stats.
- The older woman in the Route 5 house offers EV Clean Slate. Choose a party Pokémon and confirm to reset all six EVs for free. She tells you if it already has zero EVs and can reset more Pokémon in the same visit.

## Time progression

- Breeding and training follow the existing in-game clock, which runs at one in-game day per 30 minutes of gameplay.
- IV and EV points accrue throughout gameplay as training time accumulates, without waiting for a day rollover.
- Sleeping and time spent offline do not advance breeding, IV training, or EV training.
- Pokégear notifications are limited to the Daycare IV training and Pokémon Training Camp completion calls. Each service calls once per training cycle.
- If a Pokémon already meets the training goal at enrollment, the facility worker tells the player immediately in person. Enrollment itself never triggers a completion call.

---

# World-9. Living trainers

**Status: Prototyped** — on Routes 29–33 and 46, and in New Bark Town, Cherrygrove City, Violet City and Azalea Town.

Living trainers should make Johto and Kanto feel populated by people on journeys of their own. They replace most ordinary fixed opponents on **routes** and visit **cities**. Deferred changes are in [Future-10](DESIGN-FUTURE.md#future-10-living-trainers--interactions).

## People

Each trainer has a random appearance, Badge count, Pokémon that follows them. It is never Legendary, Mythical or Unown.

A map’s trainers stay the same while the player is there, through menus and battles, and for about three minutes after leaving. After that, new people take their place. Trainers running through are only passing and are gone once out of sight. The Pokémon that trainers meet come from the save’s [generated ecology](DESIGN-WILDS.md#wilds-6-per-save-wild-ecology-shuffle), so they see what the player can see there.

## Activities

Each map uses the activities it has room for.

| Activity | Behaviour | Status |
| -------- | --------- | ------ |
| **Passing through** | Run from one way out of the map to another and avoid grass where possible. Runners continue onto the next map if it has living trainers. They also use gatehouses and caves, such as Dark Cave. Where ledges make a route one-way, such as Route 46, they only go down. In cities they also use the doors of Pokémon Centers, Marts and Gyms, but not of houses. One runner in six is a cyclist, who is faster and has no Pokémon following. There is at most one at a time. | Implemented |
| **Searching the grass** | Run back and forth in the grass and sometimes battle a wild Pokémon. | Implemented |
| **Battling each other** | Two trainers stand with their Pokémon between them, for example on a town square. | Implemented |
| **Headbutting trees** | Their Pokémon rams a tree. Every second hit brings down a wild Pokémon to battle. | Implemented |
| **Fishing** | Stand at the water beside their Pokémon until something bites, then battle it. Trainers with more Badges have a better rod. | Implemented |
| **Offering a trade** | Stand still with their Pokémon and an exclamation mark. | Implemented |
| **Surfing** | Travel across water on a Pokémon. | Planned |

## Talking and battles

Every trainer has something to say and can be talked to from a few tiles away. Those with as many Badges as the player have an exclamation mark over their head and offer a battle, which the player can decline. Matching counts are more common than others. Trainers already in a battle keep their mark but say they are busy. Each trainer can be beaten once.

## Trades

Each map usually has one or two traders. They offer 1–6 Pokémon and want any one of 1–6 others in return. The player chooses one from the first list and can give any member of a wanted family, at any stage, from the party or the PC. Every family is equally likely, except those with Legendary or Mythical Pokémon or Unown.

The player receives the first stage of the chosen family, at the level of the Pokémon they gave. It has random IVs and the trainer’s name as its original Trainer. The player keeps the item that their Pokémon held. The new Pokémon takes the place of the old one, in the party or in its Box. Eggs and Pokémon that hold Mail cannot be traded. A trader’s lists stay the same for as long as the trainer does, and each trader makes one trade.

## Rollout rules

Add maps **in small groups** and review the fixed opponents there. Expect to remove most ordinary ones. Check for quest, dialogue and progression dependencies before removing anyone, and preserve non-battle NPCs.

- **Keep** every existing Gym trainer. In the city, living trainers enter and exit gyms, but inside the gym, no living trainers.
- **Keep** the 11 Bikers on Route 17 and Charles on Route 18 as permanent opponents for the [Cycling Road Biker Challenge](#plate-research). Their parties still use the Biker class’s Poison and Steel pool. Preserve each rider’s defeat record so earlier wins count.
- **Review individually** before deciding whether to keep the existing trainers on Route 25 and in Sprout Tower.
