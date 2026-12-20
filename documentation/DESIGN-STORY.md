# Pokémon Wandering Heart — Story & Cleanup

> Open-world intro and script policy (what vanilla must not do).
>
> **Index:** [`DESIGN.md`](DESIGN.md)

## Sections

| Section | Status |
| ------- | ------ |
| [Story-1. Starting City and Home](#story-1-starting-city-and-home) | IMPLEMENTED |
| [Story-2. Starter Pokémon and Intro Flow](#story-2-starter-pokémon-and-intro-flow) | IMPLEMENTED |
| [Story-3. Story and Script Policy](#story-3-story-and-script-policy) | PARTIALLY IMPLEMENTED |

---

# Story-1. Starting City and Home

**Status: IMPLEMENTED**

During Professor Oak’s introduction, the player chooses one of **18 starting cities** across Johto and Kanto. The chosen city determines where the player lives and is the starting point for [wild Pokémon level caps](DESIGN-WILDS.md#wilds-1-starting-city-distance-based-wild-level-caps).

## How the home doors work

Each eligible city has a designated home building. Its front door leads to Mom’s house if the player chooses that city, and Mom’s front door leads back outside to the same spot. The player first uses this exit when leaving the house after the opening cutscene.

- **Starting in New Bark Town.** Mom’s house keeps its original front door in New Bark Town.
- **Starting anywhere else.** The chosen city’s designated building becomes the entrance to Mom’s house. The interior that originally belonged to that building is now accessible through the original New Bark player-house door. Leaving that interior puts the player back outside the New Bark door.

The designated buildings in all other cities keep their original entrances and interiors. The New Bark house sign shows the player’s name only when they start there. Otherwise it reads “A Trainer’s Home.”

---

# Story-2. Starter Pokémon and Intro Flow

**Status: IMPLEMENTED**

After choosing a hometown, pick **one Grass, one Fire and one Water starter** from four choices per type. Review the hometown and all three partners together and change any choice before confirming.

Long-term options (any non-legendary, curated pools, location-specific starters) remain in [Future-*](DESIGN-FUTURE.md).

## Intro flow

1. **Professor Oak** — choose gender and name, then select and confirm a hometown and three partners.
2. **Bedroom** — wake up at home and walk downstairs.
3. **Mom** — receive the three level 5 partners, bag, Pass, Pokédex, shoes and other supplies.
4. **Exit** — walk out the front door to the chosen city ([Story-1 § How the home doors work](#how-the-home-doors-work)).

---

# Story-3. Story and Script Policy

**Status: PARTIALLY IMPLEMENTED**

Vanilla HeartGold and SoulSilver cast the player as the **sole protagonist** of a fixed script: the world waits on Elm’s errand, a named rival, Team Rocket set pieces, and badge order implied by roadblocks and fetch quests. [Index-2 — Game Identity](DESIGN.md#index-2-game-identity) reframes the romhack as a **trainer’s road trip** — you are **one of many travelers**, not the center of a plot the whole region revolves around. That only works if the map and NPCs stop assuming **New Bark → linear opening → prescribed Gym route**.

So we **remove or rewrite** a large share of vanilla story scripting: not to tell a different novel, but to **get out of the player’s way** — any [starting city](DESIGN-STORY.md#story-1-starting-city-and-home), **any-order Gyms**, travel and services without errand gates, and League progression when *you* are ready. What we strip is listed under the **remove** headings below; what we keep is under [What stays](#what-stays). Open implementation and cleanup rows live in **TODO.md** (document map).

Open-world intro replaces the vanilla opening: [Story-1](DESIGN-STORY.md#story-1-starting-city-and-home), [Story-2](DESIGN-STORY.md#story-2-starter-pokémon-and-intro-flow). Prefer disabling a script branch or removing an object over deleting assets.

## What stays

**League arc (reordered, not removed):** collect **16 badges** from Johto and Kanto Gyms in **any order** ([Battle-3](DESIGN-BATTLES.md#battle-3-gyms)), then **Elite Four and Champion** behind the usual endgame gates ([World-2](DESIGN-WORLD.md#world-2-routes-and-content-gating)). No linear rival or fetch chain is required to reach Gyms or the League.

**Postgame legendaries:** Keep the original postgame legendary and mythical quests unless a specific change is agreed upon. Defeating Red unlocks Mr. Pokémon’s Orb event directly. Professor Oak still gives the Jade Orb for Rayquaza once the player meets the requirements.

**Dex and species scope:** **Completing the Pokédex** remains a **primary goal**. Release scope is **every Gen I–IV species obtainable**, plus evolutions of those that were added in later-generation, as well as the Volcarona line ([Wilds-5](DESIGN-WILDS.md#wilds-5-pokémon-generations--content-scope)); **additional legendary** stories may be added to fill that goal. Broader generations stay [Future-14](DESIGN-FUTURE.md#future-14-other-potential-changes).

## Bill’s Eevee

Bill is home in Goldenrod from the start. His one-time level 5 Eevee gift is independent of the level 10 Eevee on the Celadon Condominiums roof. Both gifts go to the PC if the party is full. If the PC is also full, the player can return for the gift.

## Pallet Town and Viridian City

Oak welcomes Trainers from either region, evaluates the Pokédex and offers photos. He no longer gives a Kanto starter or Rock Climb. The [14th Gym badge](DESIGN-WORLD.md#badge--field-abilities) grants Rock Climb, and becoming Champion opens the [route to Mt. Silver](DESIGN-WORLD.md#world-2-routes-and-content-gating). Neither requires Oak’s permission.

The sign outside Red’s house reads “A Trainer’s Home” so it also fits a Pallet start. Daisy grooms one Pokémon per day at any hour. After seven groomings, talk to her again on a day she has groomed a Pokémon to get Blue’s phone number. Blue is available in Viridian Gym from the start, and his challenge assumes no previous meeting on Cinnabar Island or victories in Johto.

After earning the Hive Badge, Trainers can meet Bugsy in Viridian Forest any day. He explains that Eevee can evolve into Leafeon there just as it can in Ilex Forest. Bugsy remains available in Azalea Gym.

## Route Cut on travel routes — remove

Players should reach cities and gyms without Cut on main through-routes when HMs come from Gym Leaders ([World-3](DESIGN-WORLD.md#world-3-hms-and-field-moves)). Gym-adjacent Cut trees (Surge, Erika) and selected travel paths (Ilex Forest main path, Route 35) are removed. Optional side areas still use Cut.

## Team Rocket — remove

Rocket grunts, hideouts, Radio Tower arc, and related roadblocks must not gate travel, Gyms, or items. Mahogany post-clear on load is the reference pattern; extend to Goldenrod basement, Radio Tower, and remaining grunts until release-complete.

## Silver — flexible encounter order

Silver always uses his own name. The New Bark theft and naming sequence and the Rocket storyline battles are removed. At the Cherrygrove entrance to Route 29, Silver challenges Trainers arriving from either direction. A loss allows a retry, and a win ends the encounter without starting any New Bark events.

The Cherrygrove, Azalea and Burned Tower battles can happen in any order. Silver joins the player as a partner in Dragon’s Den after the player becomes Champion. Kanto keeps the Mt. Moon battle, with three additional battles planned. Celebi’s time-travel sequence on Route 22 and in Tohjo Falls remains a separate event.

## Safari Zone — open from the start

The Safari Zone should be open from the start. Remove Baoba’s Route 39 introduction, Safari Zone interactions, and Pokégear registration and calls. Safari Zone access and features should be available without his quests or callbacks.

## Gyms — access and story policy

**Rules (all Leaders):**

1. **City-local events only** — pre/post-battle flavour OK if it stays in the Gym town; cut anything that sends the player elsewhere and expects a return.
2. **No story-gated Gym approach** — no Cut/Surf/Strength/Whirlpool (or Rocket/badge-count) blocking the Gym door or Leader; HMs are granted by Gym Leaders per badge order ([World-3](DESIGN-WORLD.md#world-3-hms-and-field-moves), [Battle-3](DESIGN-BATTLES.md#first-defeat-rewards)). HM/Flash/dungeon gating ([World-3](DESIGN-WORLD.md#world-3-hms-and-field-moves)) and endgame badge guards ([World-2](DESIGN-WORLD.md#world-2-routes-and-content-gating)) still apply outside Gyms. Wild **levels** use [Wilds-1](DESIGN-WILDS.md#wilds-1-starting-city-distance-based-wild-level-caps), not badge guard tiles.
3. **Internal Gym puzzles** — trash cans, maze, etc. stay unless they hard-require an HM.


---
