# Mercenary plan

## Goal

Give solo players a realistic chance at challenging group-oriented encounters by hiring powerful NPC companions, without making those encounters automatic wins. Initial balance targets are Robin of Locksley, the Yinnish Kaethan monk, and the Yinnish S'lu master. The monk and S'lu master are level 60 with approximately 20,000 base HP each; assess their abilities and the live combat rules as well as their raw stats.

## Agreed direction

- A character can hire up to **three mercenaries**, in addition to the player. Each player in a group may bring up to three; there is no group-wide mercenary cap. Hiring fewer is allowed; the starting price is **1,000 gold per mercenary** (3,000 gold for three), paid up front.
- Hire them from a mercenary office. New Thalos already has the Mercenary's Guild (room 9630), a fitting starting point. Update the office and add a clearly identifiable hiring clerk while preserving its existing exits, including the hidden Thieves' Guild connection.
- Contracts initially last **three in-game days (72 game ticks)**. Don't promise an exact number of minutes: the nominal 40-second tick is randomized to approximately 30–50 seconds.
- Mercenaries have distinct combat routines and act autonomously. The guardian/tank has rescue and uses it to protect allies.
- Mercenaries should approach player-level effectiveness, but a prepared player should still need good equipment, consumables, and tactics. Determine combat strength through measurement and playtesting; revisit the initial price and contract length if playtesting warrants it.

## Player experience

Proposed interface, subject to review and the command/help process:

- `mercenary list` shows available hires, their roles, price, and contract length.
- `mercenary info <role>` explains abilities, limitations, and contract rules.
- `mercenary hire <role>` pays for one hire using only gold from the character's vault; validate funds and the limit before changing either. Carried gold is untouched.
- `mercenary status` shows current hires, health, remaining ticks, and the shared automatic renewal setting.
- Players may explicitly renew a surviving mercenary at the mercenary office or choose automatic renewal. Each renewal costs 1,000 vault gold and adds 72 ticks; renewal does not heal or revive a mercenary. Carried gold is untouched.
- `mercenary dismiss <mercenary>` ends one contract. Give multiple hires distinguishable names or selection syntax.

Hires join the player's group, follow them, and assist automatically. For directing and controlling mercenaries, use the existing commands and permissions available for charmed followers; do not add separate mercenary-specific combat or movement controls for the initial version. The hiring and contract interface above remains necessary. Audit existing `order`, `follow`, and `group` behavior for compatibility and enforce the agreed PvP restrictions. A hire should not be shared or transferred between characters or leave lootable gear.

Follow the existing charmed-follower model for fleeing: when the employer flees, mercenaries should try to flee. If a mercenary flees to a different room, they sit and wait there. If the employer flees and the mercenaries finish killing the mob, they wait where the fight ended. The employer's death causes no special mercenary action; their existing combat and waiting behavior continues. Test actual charmie behavior and make these outcomes explicit; do not silently teleport separated mercenaries back to the employer.

## Roles and combat routines

These are starting concepts, not final skill lists or balance numbers:

- **Guardian:** Use rescue to protect the employer and, where appropriate, other group members; draw attention and use defensive or disruptive skills. Damage is secondary.
- **Healer:** Prioritize critical injuries, provide selected cures, and manage mana. Do not heal a player who is fighting another player. Contribute modest damage when healing isn't needed.
- **Striker:** Focus damage on the group's target, use offensive skills, and avoid reckless actions when badly injured.

Make decisions on the combat cadence, not only on the much slower world tick. Respect waits, skill costs, visibility, range, incapacitation, safety checks, and resource limits. Test against multiple opponents and group members, not just a single stationary target. Guard against combat actions extracting or moving a character while an update is iterating.

The existing `do_rescue` switches one opponent at a time, can fail, has a skill delay, and checks no-rescue and combat safety. Verify how it selects an opponent when an ally fights one enemy but others attack them; the guardian should rescue the actual threat. Decide whom a guardian protects and avoid multiple guardians repeatedly rescuing the same person from each other.

## Contracts and persistence

Agreed offline behavior and recommended starting lifecycle:

- Save each character-owned contract with its role/identity and remaining ticks. On each eligible world tick, decrement active contracts. If a contract expires during combat, the mercenary stays until the fight ends and then departs. Notify the player before expiry and on departure.
- **Agreed:** pause remaining contract ticks while the owner is offline. The contract resumes when the character returns. The clock continues while the owner is link-dead and remains active in the world.
- Preserve surviving hires and remaining time across logout, reconnect, restart, and copyover. Surviving mercenaries retain their health, mana, and effects on restoration; reconnecting must not provide a free heal or resurrect a dead hire. After logout, restore each mercenary to the room that mercenary was in when the character logged out, including one waiting separately from the owner. Save and restore their own locations through restart and copyover as well. Define how to handle a saved room that no longer exists or is inaccessible, and how effects and cooldowns behave while offline. A mercenary killed before disconnect stays dead.
- Death or dismissal ends that hire's contract without a refund. Prevent duplicate active copies and stale ownership across simultaneous sessions, failed saves, reconnects, and copyover. Define the behavior when the owner camps, recreates, or is deleted; employer death and fleeing follow the rules above.
- Save payment, contract creation, death, dismissal, and the rest of the character together on the normal player-save schedule. An unexpected crash can roll back changes since the last save; test interrupted saves, recovery, and duplicate prevention.

The player has only one existing `pet` pointer and pet save path, so three hires need their own ownership and persistence model. Mercenaries may coexist with an ordinary pet; do not silently consume that slot. Do not assume a normal charmed follower already has the required lifecycle.

## Rules to decide and test

- **Groups:** Each player may hire one mercenary at level 20, two at level 35, and three at level 51, with no group-wide mercenary cap. Decide how hires interact with pets, summoned creatures, and changing group leaders.
- **XP and rewards:** Use the normal group XP balance: count each participating mercenary like a player of the same level in the existing group-level calculation. Existing `group_gain` treats the single pet and other charmed followers differently, so mercenaries need explicit handling. Players retain boss loot; mercenaries do not pick up or own it.
- **PvP and events:** Mercenaries cannot participate in PvP, gladiator, or Highlander initially. They cannot target player characters with hostile actions, and they cannot heal a player who is fighting another player. If the employer is attacked by a player, idle mercenaries do not join that fight. If they are already fighting a mob when a player attacks, they continue targeting the mob and leave combat after the mob fight ends; they do not switch to the player. Test enforcement for area effects, rescue, summons, and attacks on a mercenary as well as mixed PvE/PvP.
- **Movement and access:** Test doors, movement, portals, recall, follower separation, locked or restricted rooms, clan halls, and no-transport areas. In particular, make sure a mercenary can follow the employer to the actual target encounters without bypassing area restrictions. Don't teleport stranded mercenaries through restrictions as an implicit fix.
- **Clock:** Confirm stay-behind behavior. Offline time pauses; time continues while the owner is link-dead and active in the world. A contract that expires during combat ends after the fight. Show tick duration as a range/approximation if mentioning real time.
- **Prices and availability:** The initial price is 1,000 gold per hire for 72 ticks; revisit through playtesting. Assess wealth held in trade goods, including shards, eggs, and bricks, as well as coins and vault balances; coin balances alone understate wealth. Contracts are renewable, and players can choose automatic renewal as one setting for all their hires. Manual renewal is available only at the office. If there is insufficient gold for automatic renewal, warn the player and let the affected contract expire normally, including the rule that a mercenary finishes an active fight before departing. Hiring and renewals use vault gold only; carried gold is untouched. When multiple contracts renew together and the vault cannot cover all of them, renew as many as funds allow and let the others expire normally; evaluation order does not matter. Avoid treating inactive historical player files as a representative live economy.

## Existing code considerations

- Follower movement and auto-assist use `master`, group state, and frequently `AFF_CHARM`. `mobile_update` skips most charmed NPCs, so simply assigning a normal special function will not produce autonomous routines. Integrate mercenary AI at an appropriate cadence and audit charm-specific behavior rather than assuming pets and hires are interchangeable.
- `do_rescue` currently begins with the person being rescued's `fighting` pointer and changes combat targets. Test the intended threat and all ordinary safety checks before using it from NPC AI.
- Player saves currently persist one pet, and the handoff saves players before replacing the game process. Extend persistence and restoration intentionally; prevent duplication or contract resets on repeated loads and copyovers.
- The existing New Thalos guild has a mercenary in a storage room but the public room is not configured as a working pet shop. Treat it as existing area content to inspect and adapt, not as a complete hiring system.

## Persistence design investigation

Store up to three contracts as distinct mercenary records in the owner's player section, alongside vault gold. Older player files simply have no such sections. Each section should identify the contract and role/prototype and store its remaining ticks, saved room, current and maximum HP/mana/movement, position, and persistent affects; store the shared auto-renewal preference on the player. Define additional persisted state based on the actual combat routines. Do not save fighting pointers or resurrect a killed hire. Fighting is interrupted by restart; a saved fighting position can restore as standing.

Reuse the pet format and its affect serialization as references, not the existing `fread_pet` lifecycle unchanged. Pet saves currently require the pet to be in the owner's room, restore it beside the owner, apply offline healing, immediately create a mobile, and assign the single `ch->pet` slot. Mercenaries require independent rooms, no free offline healing, up to three hires plus a pet, and a separate owner/contract association. Fixed role gear should be recreated from the prototype or otherwise be explicitly non-lootable; decide before saving any inventory.

Parse contracts into detached data first. Only materialize and place live NPCs when the character actually enters the game, after duplicate-session and ownership checks, and after the owner and rooms are ready. `load_char_obj` also runs for character claiming, immortal player loads, and recreation; those paths must not spawn mercenaries as a side effect. Clean up detached records and live hires on failed login, camp/quit, deletion, and recreation. Define `pload` behavior rather than treating an administrative load as a player login. On normal logout, save each hire's own room before extracting it. Link-dead owners remain in the world; do not duplicate hires on reconnection. Copyover saves active and link-dead owners, but link-dead characters are not automatically restored into the world after restart, so their hires would return when the owner next logs in unless that broader behavior changes.

For hire and renewal, update the contract and vault balance in memory, and save them together the next time the owner is normally saved. Serialize one coherent snapshot of contract and live NPC state, including when a candidate character is saved by another feature. The current player save uses one temporary file and rename, providing atomic replacement on a successful rename, not a guarantee that data survived power loss: it does not fsync the file or directory. Clan saves are separate and are not part of the player-file transaction. The shared temporary filename also assumes player saves are not concurrent.

Do not trigger extra player saves for death, dismissal, expiry, renewal, hiring, or timer updates. Persist mercenaries whenever their owner is normally saved, including logout and copyover. Existing autosave runs by descriptor on a staggered 15-tick cycle and does not normally autosave link-dead owners, so a crash can restore a dead hire or roll back contract time; this is an accepted tradeoff for now. Test failed saves and cleanup: ordinary quit currently continues extraction after a failed save, so logout/camp and link-dead cleanup need review. Player-file replacement does not make unrelated world effects atomic with the owner and mercenaries.

On an ordinary player death, `extract_char` calls `nuke_pets` but does not call `die_follower`; full extraction (such as logout) detaches followers. Mercenaries need separate cleanup so employer death leaves them fighting or waiting as agreed, while logout removes their live instances after a successful save. Resolve invalid or inaccessible saved rooms, offline affect/cooldown behavior, and what happens to hires during recreation or deletion before implementing those cases. Do not silently send a stranded mercenary to the owner as a fallback.

Recommended first implementation: round-trip detached contract records in player files, then materialize a test hire at actual game entry and exercise save/load, logout, link-dead reconnect, copyover, and death/cleanup. Add hire/payment only after these lifecycle tests pass, and enforce PvP boundaries before exposing paid hires.

### Implementation status

The implementation provides three hireable roles, a clerk in the New Thalos guild, hiring funded from vault and carried gold and vault-funded renewals, dismissals, contract countdown, group XP accounting, and basic guardian, healer, and striker routines. The player file saves each hire with the owner, including current resources, room, normal and combat-duration affects, and owner-cast affect attribution. Loading a player for authentication or administration does not create mercenaries; live hires are restored on entering the game. A missing or inaccessible room retains the contract without spawning or ticking it. Link-dead owners' active contracts continue ticking.

The `mercenary` help text has been approved. The repeatable `bin/update-mercenary-area.py` and `bin/update-mercenary-help.py` scripts update the New Thalos and help files respectively; run each on both game and OLC copies. The local development volume has been updated with backups. Production data has not been changed. Apply the data updates before deploying the image so the clerk and prototypes are present when the command becomes available.

Effects cast by the owner retain owner attribution across restoration. Other caster runtime IDs cannot be reliably resolved across restart and fall back to the game's unattributed damage-over-time behavior. Mercenary strength and the three target encounters still require playtesting and balance tuning. The existing player-file numeric reader can terminate on malformed numeric input. The existing normal-save schedule and accepted crash rollback window continue to apply.

## Suggested slices

1. **Measurement and design:** Review the three encounters and economy, evaluate the initial 72-tick duration and 1,000-gold price, and resolve the rules above that affect persistence and combat.
2. **Hiring and lifecycle:** Add the office, approved help, contract/payment persistence, limits, follow/group behavior, expiration, dismissal, death, and recovery tests. Use a basic combat-capable prototype; don't release a paid contract that offers no useful service.
3. **Combat roles:** Implement and test guardian rescue and striker behavior, then healer decision-making. Test individual roles, multiple hires, player groups, and PvP boundaries.
4. **Balance and playtest:** Exercise the target fights with varied classes and builds, tuning survivability, damage, healing, duration, and cost. Test failures, extended fights, reconnect/copyover, and combat cleanup before release.

Mercenary combat stats scale with the employer's level around each role's level-51 prototype. Health, mana, accuracy, damage, armor, and base attributes change as the employer advances; existing wounds and temporary bonuses remain. Scaling is an initial balance curve and should be tested against real encounters at low, middle, and high levels.

Hiring uses vault gold first and then carried gold if needed. Manual and automatic renewals continue to use vault gold only.
