# Pokémon Wandering Heart — Future & Addon Systems

Deferred systems and wishlist items. **Sections are not listed in intended implementation order**
>
> **Index:** [`DESIGN.md`](DESIGN.md)
>

## Sections

| Section |
| ------- |
| [Future-1. Pokémon balance](#future-1-pokémon-balance) |
| [Future-4. Map editing — world connectivity wishlist](#future-4-map-editing--world-connectivity-wishlist) |
| [Future-7. Trainer party improvements](#future-7-trainer-party-improvements) |
| [Future-8. Dynamic battle rosters](#future-8-dynamic-battle-rosters) |
| [Future-10. Living trainers & interactions](#future-10-living-trainers--interactions) |
| [Future-12. Legendary and Mythical Pokémon](#future-12-legendary-and-mythical-pokémon) |
| [Future-13. Website](#future-13-website) |
| [Future-14. Other potential changes](#future-14-other-potential-changes) |
| [Priority](#priority) |

---

# Future-1. Pokémon balance

Aim to give each Pokémon a niche or a stretch of the game where it shines. A single-stage Pokémon can be a great early catch because it starts strong, then fall behind as other Pokémon evolve. A specialist might earn a party slot for one tough Gym. Neither needs to stay competitive through the League.

Some Pokémon are memorable because of a gimmick or a joke. Keep that identity intact, even if it leaves them weak in most battles.

## Stats and abilities

Compare Pokémon that compete for the same role at the [badge level caps](DESIGN-BATTLES.md#battle-2-badge-level-caps) where each is meant to shine. Prioritize Pokémon that struggle even in their intended role. A physical attacker with no good physical moves may need a better learnset. A slow support Pokémon that rarely survives long enough to act may need more bulk or a different ability.

Adjust individual stats, base stat totals and abilities where needed. Preserve distinctive strengths and weaknesses. Check that a species can fulfil its basic role with a regular ability before counting on a hidden ability.

## Moves and learnsets

- **Type coverage** — Give every type viable early-, mid- and late-game attacks. Check physical and special options separately, especially for types where most attacks favour one category.
- **Move balance** — Review weak 20-power attacks for a power increase or a useful secondary effect. Account for multi-hit moves, priority and Technician before increasing damage. Consider whether Grass or Bug better suits Cut and which Pokémon would gain or lose a same-type attack bonus.
- **Level-up moves** — Give attackers a reliable same-type move that suits their better attacking stat while they’re meant to shine. Check what a newly caught Pokémon actually knows at several levels, including immediately after evolution.
- **Coverage and utility** — Give families a few ways to handle difficult matchups through coverage, status or support moves. Check whether players can access those options from different starting cities without relying on a particular Gym reward.

## Evolution timing

Review how long each stage stays useful between [badge level caps](DESIGN-BATTLES.md#battle-2-badge-level-caps). Start with Ponyta, which normally evolves into Rapidash at level 40. Compare an earlier level against the existing [Fire Stone shortcut](DESIGN-ITEMS.md#items-3-evolution-methods-trade--stones) at level 33. Consider whether Ponyta needs an earlier evolution or a better move during the wait. On the flipside, Magikarp may need a higher evolution level. Prefer buffs over nerfs but 540 BST at level 20 (15 with waterstone) is crazy.

## Encounter rarity and trainer battles

Match [encounter rarity](DESIGN-WILDS.md#wilds-6-per-save-wild-ecology-shuffle) roughly to the strength of the stage players can catch. A common weak first stage can reward long-term investment even when its final evolution is powerful. Check whether another starting city lets players catch that final stage unusually early.

Review the same changes on [generated trainer and Gym teams](DESIGN-BATTLES.md#battle-5-generated-trainer--gym-parties). In particular, check whether an earlier evolution or stronger move gives a common opponent an advantage that few early teams can answer.

---

# Future-4. Map editing — world connectivity wishlist

Deferred until reliable HGSS map/geometry editing is possible.

## Local map fixes

- Replace the Route 42 ferry NPC with a physical bridge.
- Remove the Route 4 one-way ledge currently handled by the "ledge bump" NPC.
- Add a small island in Union Cave B2F at Lapras’s former spot so the plate sits on dry land.

## Johto underground network

Expand caves into a connected underground travel network.

- **Union Cave** — Slowpoke Well; Dark Cave; Ruins of Alph (underground).
- **Dark Cave** — Union Cave; Mt. Mortar; Mt. Silver; Ice Path; Tohjo Falls.
- **Mt. Mortar** — Ice Path.

Johto caves should function as a secondary transportation network, not isolated one-off dungeons. Preserve dungeon identity — not one indistinguishable tunnel system.

## New connections

- Water route: Route 40 / Whirl Islands ↔ Goldenrod Harbor.
- Route: Olivine ↔ National Park.
- Viridian City ↔ Route 16.
- South of Mt. Moon: Route 3 ↔ Route 4; branch south toward Celadon City.
- Water route: Route 27 ↔ Route 21.

## Design goal

Multiple legitimate paths through the world: surface roads, water routes, interconnected caves, and fast travel between discovered cities. The underground network rewards exploration without being required for basic city/Gym access.

---

# Future-7. Trainer party improvements

Build on [Battle-5](DESIGN-BATTLES.md#battle-5-generated-trainer--gym-parties).

## Roster curation

- Create a usable Sketched moveset for Smeargle before adding it to the eligible pool.
- Consider curated lists for other trainer classes as needed.
- Mitigate shared team weaknesses. Distinguish 2× and 4× weaknesses so Brock doesn't end up with 4× Grass weaknesses.

## Moveset and stat tuning

- Go through [Data-6 § Trainer damaging moves](DESIGN-DATA.md#trainer-damaging-moves) and set modifiers where needed.
- Score physical and special moves using the Pokémon’s offensive stats and evaluate actual matchup coverage. Evaluate Body Press using Defense.
- Compare damage and status when filling later slots. Proposed status scores are **S = 150, A = 100, B = 60, C = 30**. Revisit damage-plus-utility scoring after playtesting the current bonuses.
- Review special move scores against what the battle AI can use. Check HP-dependent and retaliatory damage for Super Fang, Endeavor, Final Gambit, Counter, Mirror Coat, Metal Burst, and Comeuppance. Review variable power for Crush Grip, Electro Ball, Flail, Reversal, Fling, Frustration, Natural Gift, Present, Return, and Spit Up. Review conditional damage and usage costs for Assurance, Avalanche, Brine, Facade, Fury Cutter, Hex, Payback, Power Trip, Revenge, Stored Power, Venoshock, and Weather Ball. Consider Fling, Natural Gift, Beltch.
- Choose natures that fit the physical or special set and EV spread. Consider more focused Gym Leader EV spreads at higher badge counts.
- Rank abilities into tiers and use those tiers to tune selection odds. Proposed hidden ability rates are **20% for ordinary trainers** and **30% for Gym trainers**. The earlier proposal also specified **10% in the wild**.
- Consider whether to tune PP, form, gender, friendship, ball, and shininess.

## Held-item scoring and conditions

Give each held item a score and explicit eligibility conditions. Keep badge gates as minimum unlocks and evaluate every unlocked item that fits the Pokémon. Use the score to favor stronger or better-fitting items. An early unlock can remain a strong choice when it suits the species, moveset, ability, or role. Decide score values, how much randomness to retain, and how to resolve ties during the tuning pass.

Defer Power Herb, White Herb, Flame Orb, Toxic Orb, Black Sludge, Big Root, Light Clay, weather rocks, Grip Claw, Iron Ball, Lagging Tail, Shed Shell, Lansat Berry, Wide Lens, Zoom Lens, and Choice items until the synergy pass.

## Synergy

- Evaluate combinations such as Swift Swim with Drizzle, Guts with Flame Orb, and recoil attacks with Rock Head or Magic Guard. Avoid combinations such as Choice Band with Swords Dance.
- Pair Sleep Talk with Rest and Dream Eater with a sleep-inducing move when the AI can use the combination.
- Allow distinct entry hazards together, favor complementary hazards, and consider placing hazard setters in the lead.
- Pair Sleep Talk with Rest and Dream Eater with a sleep-inducing move when the AI can use the combination. Keep both moves excluded from normal selection until the pairing rules are in place.
- Revisit Protect and Substitute once the selector can recognize sets that benefit from them. Both start at B tier because their value depends on the rest of the set.
- Score recoil attacks for the holder’s actual ability. Account for Rock Head or Magic Guard where the ability prevents the relevant recoil. Also revisit damage scoring for Technician with eligible low-power moves, Skill Link with variable-hit moves, and Contrary with moves that normally lower the user’s stats.
- Evaluate weather across the team, such as a Drizzle setter supporting a teammate with Swift Swim. Evaluate weather rocks alongside the setter and the teammates that benefit from that weather.
- Evaluate status orbs alongside the abilities and moves that can take advantage of them, such as Flame Orb with Guts. Consider Sticky Barb with Trick or Switcheroo only after checking whether the trainer AI can use the swap.
- Score Choice items against the full moveset. Avoid combinations that interfere with the set’s purpose, such as Choice Band with Swords Dance.
- Give Power Herb and White Herb explicit conditions tied to the moves that benefit from them. Review Wide Lens and Zoom Lens against the set’s actual accuracy needs and check whether the AI can take advantage of Zoom Lens.
- Revisit Acrobatics once moves and items can be chosen together. Its current score assumes a held item, so any bonus should depend on whether the set is expected to use it without one.
- Check each proposed combination against battle AI move selection and usage. Keep speculative bonuses deferred until the AI can actually use the interaction.

---

# Future-8. Dynamic battle rosters

[Battle-6](DESIGN-BATTLES.md#battle-6-in-battle-pc-and-six-slot-rosters) covers the implemented six-slot player roster and PC access. The remaining work concerns battle-specific roster sizes, defeat rules, EXP, and opponent benches.

## Battle-specific roster sizes and defeat

Set the number of Pokémon each side can commit for a trainer battle, such as four per side in a 4v4. Reevaluate how roster slots are counted and how wipeouts end the battle at smaller limits. Decide whether an eligible boxed Pokémon should be offered when the last usable battle-party Pokémon faints and a roster slot is still available. The current game can end the battle in that situation, including after a solo party member faints.

Consider allowing each side to commit at most one Pokémon of a given species per battle.

Extend battle PC access and roster tracking to Double Battles, including when both active Pokémon need replacements.

Use the vanilla PC hand cursor and each box’s selected wallpaper artwork in the battle box picker.

## EXP recipients with smaller rosters

At each EXP award, cap the number of recipients at the roster size. Give priority to eligible Pokémon that have entered the battle, then fill remaining places from eligible field Pokémon that have yet to enter, in field-party order. Skip fainted or level-capped Pokémon and continue down the list until the places are filled or the list is exhausted.

## Opponent benches and counter-picking

Give opponents a collection larger than their committed roster and have the AI choose when to commit a new Pokémon. Both sides begin with limited information about the other side's collection. Revealing a counter spends a roster slot.

---

# Future-10. Living trainers & interactions

**Deferred.** [Battle-5](DESIGN-BATTLES.md#battle-5-generated-trainer--gym-parties) generates parties for the existing trainer encounters. Renewable TMs come from the sources in [Items-2](DESIGN-ITEMS.md#items-2-tms) and [Items-4](DESIGN-ITEMS.md#items-4-shops).

## Living trainers

Ordinary Pokémon trainers should not primarily exist as static NPCs permanently staring at a single tile waiting for the player.

Keep the 11 Bikers on Route 17 and Charles on Route 18 as permanent opponents for the [Cycling Road Biker Challenge](DESIGN-WORLD.md#plate-research). Their parties still use the Biker class’s Poison and Steel pool. Preserve each rider’s defeat record so earlier wins count.

Trainers are intended to create the illusion of a population travelling through Johto and Kanto on Pokémon journeys of their own.

They can:

- move around cities;
- travel between locations;
- appear on routes;
- walk through grass;
- have different levels of progression;
- interact with the player in multiple ways;
- appear to be battling each other.

Each trainer has or represents a badge progression level. Trainer progression distributions may be influenced by location. The player should generally battle trainers whose progression is reasonably comparable to their own.

### Simulation requirements

The game does NOT necessarily need to permanently simulate hundreds of individual NPCs throughout the entire world.

A technically simpler system may generate or populate trainers when maps load while maintaining the **illusion** of a persistent travelling trainer population.

The experiential goal matters more than literally simulating every trainer off-screen.

## Trainer interactions

Living trainers are not exclusively battle dispensers.

- A trainer may ask for a species location. If the player has encountered the requested Pokémon, they can provide a location from **generated ecology** ([Wilds-6](DESIGN-WILDS.md#wilds-6-per-save-wild-ecology-shuffle)). Rewards: items, money, encounter info, TMs, etc.
- Trainers may tell the player where undiscovered species can be found (ecology data). Gym Leaders offer [Pokémon hints](DESIGN-BATTLES.md#pokémon-hints) after the first Gym clear and after rematch wins.
- Some trainers request trades or buy/sell items (sink for duplicates; source for rare TMs / held gear).
- Some trainers provide renewable access to otherwise rare TMs ([Items-2](DESIGN-ITEMS.md#items-2-tms)) — alternative to putting everything in static marts.
- Information about nearby undefeated Gyms or scaled teams; additional lightweight interactions TBD.

## Technical investigation

- map spawning; movement; persistence; generated identities; badge counts; generated collections; map transitions; save-state requirements;
- ecology-linked location requests; reward economy; trade and item-exchange UI; TM distribution hooks.

---

# Future-12. Legendary and Mythical Pokémon

Legendary and Mythical Pokémon are found through fixed encounters, roaming, and special events. Some encounters keep their vanilla locations, while others give players a reason to revisit landmarks in Johto and Kanto. The [Pokémon Research Society](DESIGN-WORLD.md#world-7-pokémon-research-society) helps players find several Mythical Pokémon.

## Johto and Kanto landmarks

Articuno in the Seafoam Islands and Zapdos outside the Power Plant both become available at 10 badges. Moltres moves from Mt. Silver to Cinnabar Island, which also hosts Regirock and Heatran. Regice joins Articuno in the Seafoam Islands, and Registeel joins Zapdos outside the Power Plant. Cerulean Cave is home to both Mewtwo and Regigigas.

Moltres appears only when the player enters Cinnabar Island with at least 10 badges and has already received the Flame Plate from Blaine. Blaine must leave before Moltres appears, so the two never share the island.

At shared locations with a vanilla encounter, that Pokémon appears first. The added Pokémon appear after a later unlock. One option is to require the player to catch the original Pokémon and clear the Elite Four. The final condition is undecided.

Raikou and Entei roam Johto, while Suicune's encounter remains on Route 25. Lugia stays in the Whirl Islands and Ho-Oh stays in Bell Tower. Uxie, Mesprit, and Azelf are all found at the Lake of Rage.

## Roamers and shared questlines

Latias and Latios both roam Kanto on the same save. The Power Plant restoration quest has been removed. The new trigger for Latias and Latios is undecided.

The Embedded Tower houses Kyogre, Groudon, and Rayquaza. Players can encounter both Kyogre and Groudon on one save, allowing them to pursue Rayquaza without a version-exclusive trade. The original progression places Kyogre and Groudon after Red, using the Blue and Red Orbs respectively, and uses the Jade Orb for Rayquaza after obtaining both Pokémon.

Dialga, Palkia, and Giratina are all obtainable through the Ruins of Alph and Sinjoh Ruins questline on the same save. The exact sequence for granting all three is open.

## Research Society and special events

The Society offers location hints for Mew, Jirachi, Deoxys, and Shaymin. Mew's location is still a choice between Nugget Bridge and the S.S. Aqua harbor. Jirachi is at the top of Olivine Lighthouse, Deoxys is at the Route 3 meteorites, and Shaymin is in Erika's Gym.

The Society awards the GS Ball for Celebi's encounter at the Ilex Forest shrine and gives Manaphy as an Egg. Phione is obtained through breeding. Completing plate research earns the Azure Flute, which starts the path to Arceus at the Ruins of Alph and leads to an encounter at the Sinjoh Ruins.

Cresselia and Darkrai are tied to a moon event. Its timing and encounter details are open. Alternatively, we replace the Masterballs for Tier 5 reward with these two, Darkrai in Lavender and Cresselia at Mt Moon.

---

# Future-13. Website

Create a dedicated static website for Pokémon Wandering Heart, hosted for free through GitHub Pages. The website should include a homepage introducing the game, a list of major features, a changelog, and an integrated browser-based ROM patcher using Rom Patcher JS. Players should be able to patch their ROM directly on the website without downloading additional software.

The website should also include searchable documentation covering Pokémon stats, level-up movesets, evolutions, encounter information, and other modified game mechanics. Wherever possible, documentation data should be generated directly from the game source to keep it accurate and up to date with each release. Keep the website simple, mobile-friendly, and entirely client-side, with no backend or accounts required.

---

# Future-14. Other potential changes

Ideas that do not have their own `Future-*` section yet.

- **Specialty/Discount/Daily Trader** — let players exchange items or currencies for selected rewards through the [shared hub](DESIGN-WORLD.md#world-5-shared-pokémon-center-hub). Inventory and pricing TBD.
- **Battle AI** — Complete overhaul
- **Portable resting** — consider a tent, sleeping bag, or camping system that lets players rest outside towns to advance time.
- For the Vermillion City construction site, we could add a way to gift them fighting types to help, and get rewards.
- **Viridian Trainer House** — revisit the daily practice battles, Battle Point rewards and Pokéwalker opponents. Consider how the facility could support repeat battles with local Trainers or Silver.
- Other Misc notes in [SCRATCHPAD.txt](SCRATCHPAD.txt)

## Location Discovery

Track **Located** separately from **Seen** and **Caught**. A wild encounter records the location even if the player flees. A Gym Leader or a [living Trainer](#future-10-living-trainers--interactions) can give a lead before the player has seen the Pokémon. Seeing a Trainer use it in battle alone reveals nothing about where to find it.

Mark known leads in the Pokédex and let players revisit them on the Area screen. Replace the static habitat data with locations from that save’s randomized ecology. Show the map, encounter method and relevant time, level or Badge requirements. For special sources, give directions to the reward or exchange instead of marking a wild habitat.

Decide whether a lead covers one species or its family, and whether it reveals one spot or every matching location. Should the Pokédex distinguish tips from firsthand sightings, and should both count for Trainer requests? We also need to decide how much an unseen entry reveals and what to credit on older saves.

## HG-Engine updates since the fork

Review upstream changes individually for improvements that fit Wandering Heart.

- **Battle fixes** — Prioritize crashes. Review damage modifiers, Berry activation, switch-in abilities and forced switches. Bring over relevant battle tests with each fix.
- **Potential overlay savings** — Check whether moving battle selection and ability popups into separate overlays frees space in our most crowded overlays. Measure the savings and check for loading conflicts when opening the battle PC, switching Pokémon or interrupting a move.
- **Cynthia** — Consider using the new trainer class and sprites for a special battle. A visiting Champion could make a memorable postgame opponent at the Battle Frontier or elsewhere in Johto or Kanto.

## Apricorn recipes and new Poké Balls

Expand [Apricorn crafting](DESIGN-ITEMS.md#items-6-apricorn-economy--poké-ball-rebalance) so each Ball requires a distinct combination of Apricorns. Match the ingredients to the Ball’s colours where possible. For example:

- **Dusk Ball** — 2 Black + 1 Green
- **Dream Ball** — 1 Red + 1 Pink + 1 Purple
- **Fast Ball** — 2 Red + 1 Yellow
- **Quick Ball** — 2 Blue + 1 Yellow
- **Love Ball** — 3 Pink

Move Lure, Repeat, and Timer balls from shop to Apricorn crafting. Choose recipes for the new Balls after reviewing which colours the existing recipes use least.

- **Precision Ball** — Increased catch rate when the target has exactly **1 HP** remaining.
- **Weather Ball** — Increased catch rate during rain, sun, hail or a sandstorm.
- **Pokédex Ball** — Catch rate increases with the player’s **Pokédex completion percentage**.
- **Reversal Ball** — The lower the species’ **base catch rate**, the higher the Ball’s multiplier.

When making this change, bring Apricorn Tree havest rates back up to 3-5.

## Portable PC in Pokémon selection

Consider offering a boxed Pokémon picker wherever a service acts on one Pokémon. Candidates include move tutors, the Move Reminder and Move Deleter, nickname and appraisal services, grooming and friendship checks, photos and species requests, NPC trades, and the Route 5 EV training and reset services.

Bag and held-item targeting would need to preserve the chosen item and return to the same flow. Union Room and Battle Frontier registration need a separate decision about whether boxed Pokémon can be picked under their team and eligibility rules.

---

# Priority

Working scores for what to build next. [Future-14](#future-14-other-potential-changes) groups several ideas and has no score.

**Score** = Vision + Excitement + Uniqueness + Presence − 2 × Difficulty. Difficulty is counted twice because a hard item should have to clear a higher bar, and the other columns tend to rise and fall together. The Difficulty column itself still means “higher is harder.” Ties break toward the higher Vision score.

| Column | What it measures |
| ------ | ---------------- |
| **Score** | Vision + Excitement + Uniqueness + Presence − 2×Difficulty. |
| **Vision** | How much the road-trip identity needs this. A **5** means the hack is about it. |
| **Excitement** | How much we want to work on it. |
| **Difficulty** | Expected effort and risk. Higher is harder. Subtracted twice in the total. |
| **Uniqueness** | How unlike other romhacks this is. A **1** is common hack craft. |
| **Presence** | How often a player feels it on a normal run. A **1** is a single side track; a **5** shows up every session. |

| Item | Score | Vision | Excitement | Difficulty | Uniqueness | Presence | Notes |
| ---- | :---: | :----: | :--------: | :--------: | :--------: | :------: | ---------- |
| [Future-8](#future-8-dynamic-battle-rosters) Dynamic rosters | 10 | 5 | 3 | 4 | 5 | 5 | Partially implemented |
| [Future-10](#future-10-living-trainers--interactions) Living trainers | 9 | 5 | 4 | 4 | 4 | 4 | — |
| [Future-7](#future-7-trainer-party-improvements) Trainer party improvements | 7 | 3 | 2 | 1 | 1 | 3 | Partially implemented |
| [Future-13](#future-13-website) Website | 5 | 3 | 4 | 3 | 2 | 2 | — |
| [Future-1](#future-1-pokémon-balance) Pokémon balance | 4 | 3 | 2 | 3 | 1 | 4 | — |
| [Future-4](#future-4-map-editing--world-connectivity-wishlist) Map connectivity | 2 | 4 | 2 | 4 | 1 | 3 | — |
