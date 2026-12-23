# Pokémon Wandering Heart — Release TODO

Work that must ship before **initial release**. [DESIGN-FUTURE.md](DESIGN-FUTURE.md) is intentionally out of scope here.

---

## Known bugs

| ID | Symptom | Notes |
| -- | ------- | ----- |
| **KB-26** | The post-battle evolution check skips a Pokémon that leveled up on the bench and was sent to the PC. | Let a party Pokémon gain enough shared EXP to evolve without entering battle. Replace it with a Pokémon from the PC and leave it in the PC until the battle ends. The original Pokémon should still get its evolution check. |
| **KB-27** | Visual glitches on the field screen that eventually lead to a blackout | Menu is still fine so I can save and restart so I've been ignoring this but it's been a bug since very early on in the romhack. Though it may be getting worse, hard to say. |

---

## Needs testing

Implemented or suspected-fixed items that still need an in-game playtest before they can be removed.


- **KB-27 — field graphics** — Start from an in-game save. Alternate wild battles, Bag use, doors, Fly and Abra travel during a long session. Watch the player, follower and NPCs for split sprites or a black field. If it recurs, capture a DeSmuME state before restarting and note the map and last action.

- **Post-battle party heal** — Let the lead faint, win and check the follower before moving. Rematch a Gym Leader without walking and check HP, status and PP. Test fleeing, catching, a Battle Box swap and a blackout. Repeat on desktop and phone and check for crashes or Bad Eggs.

- **[Eight regional evolutions](DESIGN-DATA.md#later-generation-and-regional-evolutions)** - Win without leveling up after Farfetch’d lands three critical hits and confirm it evolves into Sirfetch’d. Switch or faint before the third hit to check that progress resets, then switch after the third to confirm it counts. Verify fleeing or losing clears progress. Check that Qwilfish learns only Barb Barrage at level 28, cannot learn Poison Jab from TM84 and evolves into Overqwil only if it knows Barb Barrage. Level up Sneasel holding a Razor Claw by day for Sneasler and at night for Weavile. Use Dusk Stone on Linoone and Corsola, Ice Stone on Mr. Mime. Confirm Quagsire remains available by level-up.
- **S.S. Aqua** - Confirm the captain mentions Plates without giving an item before or after Blue, including on a repeat trip. Sail both directions without doing either quest. Start hide-and-seek, leave, return, find the girl on B1F and receive one Ability Patch. Test a full Bag and retry, a previous crossing on an older save, and the sailor battle before and after the search. Check that the reunion never announces the wrong port and the reward cannot repeat.
- **Silph Co.** - Test the elevator without Rotom and with Rotom leading, then check the appliance room and return trip.
- **Pallet Town — after Red** - Verify no starter scene or Poké Balls appear and Mr. Pokémon offers the Orb directly. Try an older save awaiting a starter by visiting Oak’s lab first. Confirm rematching Red leaves quest progress intact and Oak still gives the Jade Orb when eligible.
- **Continue with an alternate-form Pokémon leading** - Save outdoors with an alternate form other than Unown at the front of the party, then restart and continue. Check that the game loads. Its follower may briefly use the base form’s sprite. Also check that a few followers look right, including a large one.
- **Cherrygrove rival scene** - Trigger it while living trainers run through the eastern exit. Check that nobody blocks the scene or gets stuck.
- **Pickup ability** - Check the reward cutoffs at levels 40 and 80 and verify that level 100 yields only Pokémon upgrades.

---

## Remaining Features
- **Pokéathlon prizes** - Update the prize exchange to stock the planned Pokéathlon rewards.
- **Kanto rival encounters** - Choose three Silver battles from the following — Route 22, Nugget Bridge, Lavender Town, S.S. Aqua, and the existing Mt. Moon. Consider their proximity when choosing.
- All methods to acquire gym leader phone numbers. Look into these one at a time, we like gym leaders being out in the world, but we don't need the phone numbers for rematch. We also don't like having them missing from their gyms, so even if they're out there we want them available in the gym.
- Rival Dialog needs to be encounter-order neutral.

### Living trainers

See [World-9](DESIGN-WORLD.md#world-9-living-trainers). Route 29 and Cherrygrove City are done. [Future-10](DESIGN-FUTURE.md#future-10-living-trainers--interactions) holds the rest, such as trades.

- **Headbutt Pokémon** - Only pick Pokémon that can learn Headbutt for trainers who headbutt trees.
- **Remaining routes and cities** - Add them one at a time and review each map’s fixed trainers. Route 30 is next.
- **Badge counts by area** - Remove low Badge counts where wild levels are higher.
- **Surfing trainers** - Needed for the water routes, which have almost no ground.
- **Doors** - Add the animation and sound when trainers go in or out.
- **Pokémon Centers.** Trainers visit the [shared hub](DESIGN-WORLD.md#world-5-shared-pokémon-center-hub), for example looking for a trade.
- **Cyclists.** Some trainers pass through on a bike.
- **Duels.** Let them end, so that the two trainers can battle the player, and rotate their Pokémon over time.
- **Teams.** Put the Pokémon that follows a trainer on their battle team.
---

## Needs Design Decision

- **Apricorn regrowth clock** - Whether or not to tie tree regrowth to the accelerated clock
- **Safari Zone**
- **Swarms**

---

## Lategame and Postgame
- Place the Sky Plate outside Mt. Silver. See [World-7 Plate research](DESIGN-WORLD.md#plate-research).
- Steven (Gen 3 Champion) scenes, Latios etc. - https://chatgpt.com/c/6b06fca4-b518-83ea-bfc7-d409947410ea
- **Battle Frontier prizes** - See [Items-1](DESIGN-ITEMS.md#bug-catching-contest-pokéathlon-and-battle-frontier). Separate Blackthorn and Battle Frontier shops. Give each shop its own inventory so Blackthorn’s themed stock can change independently of the Battle Frontier.
- **Azure Flute reward and Arceus encounter** - Award the Azure Flute for registering all 17 Plates and connect the Ruins of Alph to the Arceus encounter at the Sinjoh Ruins. See [World-7 completion rewards](DESIGN-WORLD.md#planned-completion-rewards).
- **Other Research Society completion rewards** - Decide and implement rewards for catching all 28 Unown forms and completing the 510-species Pokédex. See [World-7 completion rewards](DESIGN-WORLD.md#planned-completion-rewards).
- **Tier 5 Research Society redemptions** - Enable token exchanges for the two Master Ball claims and six Mythical Pokémon opportunities. See [World-7 Tier 5 rewards](DESIGN-WORLD.md#planned-tier-5-rewards).
