# Character recreation plan

## Implementation status

The recreation command, isolated creation draft, confirmation, recoverable player and clan saves, and legacy pfresh transition are implemented. The game and OLC help files require the accompanying `bin/update-recreate-help.py` update. Deploy the code and help together; old builds do not implement the new command.

Recreation requires returning to normal form and ending active group, trade, note, or macro activity so the original character can be suspended safely. Personal room editing is currently unimplemented in the game; recreation refuses a clan record with personal-room state rather than discarding it. Independently owned rooms keep their existing name-based ownership.

Pet inventory is now included in player saves, so an interrupted draft can recover it. Older builds can read those objects as player inventory after a rollback, but cannot restore them to the pet.

The design discussion below records the decisions and investigation behind the implementation; references to proposed work describe the original plan.

## Goal and agreed behavior

Offer a repeatable way to rebuild a character and replace the one-time pfresh flow. At completion, pfresh is no longer a separate player-facing path: characters who would have used it go through the same normal, repeatable recreation flow. Reuse creation and relevant transition machinery where appropriate; do not cement the existing pfresh reset as the new feature's policy. Recreation and the existing `reclass` command are separate features; see [the reclassing plan](reclassing-plan.md) for the latter.

- Preserve the character's name, account association, accumulated experience, hours played, creation date, descriptions, title, aliases, macros, prompt, display settings, note-read markers, and remaining character history except where a reset is explicitly specified. The player chooses a new surname during recreation.
- Restart at level 1, leave the clan system, and become unclanned. The new build's race, class, and creation choices determine its experience per level. Recreation has no cost, cooldown, or usage limit.
- Immortals may recreate, but return as mortal characters: they may level to 51 and remort under normal rules, with no automatic eligibility to become immortals again. Remove immortal status and privileges as part of the committed recreation.
- Reset all advancement resources and investments, including practices, trains, skill points, trained attributes and resources, retrain and half-train balances, and previously purchased skills and groups. The recreated character starts with the normal level-one resources and earns level-up resources again.
- Keep accumulated XP, not the old level. Players claim qualifying levels individually with `level`, allowing them to equip leveling gear for each level. A more expensive build can qualify for fewer levels; a cheaper build can qualify for more. Continue honoring existing debit levels without converting them to XP; recreation requires spending or explicitly forfeiting them under the rules below.
- Remove the current kit without a refund. Players regain practices through normal leveling; refunding the kit would give recreated characters extra practices.
- Move all worn and carried equipment, items, and money to the character's vault on commit. If the vault lacks capacity, do not allow recreation.
- Lose any pets and everything they carry, including items and money, when recreation commits; cancelling leaves them unchanged.
- Reset the previous deity, alignment, sacrifice points, deity favor, trials, bounty, and killer, thug, ruffian, and thief flags. The recreated character follows the new creation flow's deity and alignment choices; clear prior deity-change, favor, and trial state and the ruffian timer.
- Retain administrative restrictions. Characters not in good standing with immortals, including frozen or denied characters, cannot recreate. Reset other remaining temporary state, sanctions, and timers unless another agreed preservation rule applies.
- Do not retain remort status. Refund the XP lost to the remort level reset, so a level-51 remort recreating with the same XP-per-level rate can level to 51, remort again, and then level back to 51.
- Forget all past skill percentages. Skills selected in the new build start at 1% and must be practiced again; prior proficiency cannot be restored. Remove `practice -old` and its supporting pfresh proficiency paths as part of retiring pfresh.
- Initiate recreation from the logged-in character; unclaimed characters can use it too. Block recreation during combat, gladiator events, or a pending reclass. Build a separate draft through character creation. Until the final confirmation, the original character and its possessions remain unchanged; the player may cancel and return to normal play.
- Before an explicitly irreversible commit, show a useful comparison of the old and proposed builds, including consequences and qualifying levels. It need not enumerate every field.

## Proposed player flow

1. Start recreation from the eligible, logged-in character. Prevent another session from playing or changing that character while the draft is open.
2. Go through character creation on an isolated draft, with a way to go back or cancel. A disconnect before confirmation discards the draft and leaves the original usable; resumable drafts can be considered later.
3. Review race, class and origin, creation choices, attributes, XP and XP per level, qualifying level, debit-level forfeiture if applicable, clan departure, lost merit and any lost clan-hall personal room, loss of the kit without a refund, vault deposit, loss of pets and their carried items and money, deity and alignment choices and reset sacrifice/favor/trial state and bounty, and any other material losses or changes. Calculate qualifying levels using the actual `level` rules rather than an approximation.
4. Confirm the irreversible change. Save the completed replacement and make the other required changes recoverably. If validation or saving fails, retain the original and its belongings.
5. Enter as the recreated level-1 character at the Temple of Mojo (recall) and claim eligible levels individually. Cancelling returns the original character to their previous room.

Recreation starts from the logged-in character, not account character selection, and is available to unclaimed characters. Prevent concurrent sessions from changing the original during the draft.

## Open decisions

### 1. Existing debit levels and pfresh progress

Keep and honor existing debit levels; do not run a bulk conversion to XP or grant their skill points in advance. Retain the existing `level` behavior for outstanding balances, including adding XP at the character's current XP-per-level rate when a credit is spent and awarding 10 skill points to eligible non-remorts. Existing debit levels and their persistence are a compatibility mechanism, not a player-facing pfresh flow.

Characters with outstanding debit levels cannot recreate until they spend them. At level 51 or above, where they cannot spend the remaining credits with `level`, allow them to choose to forfeit those credits as part of recreation. This applies to remorts and non-remorts alike. Show the remaining credits and any associated future skill-point awards that would be lost, and make forfeiture part of the final irreversible confirmation; cancellation or failed commit preserves the original balance. Do not silently remove credits or assume saved XP and credits are independent. Handle old mandatory-pfresh cases without leaving a separate pfresh experience or generating incorrect new credits.

A read-only production snapshot contained 201 characters with 3,222 credits. Of these, 28 have 559 credits beyond their current ability to level to 51; 25 are already at or above level 51. Two affected characters are remorts, and six files are old enough for the loader to require pfresh. These counts are historical and should be refreshed when needed.

A loader comparison on an isolated earlier snapshot checked all 201 player sections. It matched the file-based dry run except Brutality: the legacy mutant and smurf entries are ordered differently in `race_table` and `pc_race_table`, producing a different actual XP rate. The corrected private report is `/tmp/mhs-debit-level-dry-run-validated.csv`. Investigate that mismatch independently. The comparison did not load full inventories or simulate login and pfresh completion.

The debit-level award's 500-skill-point maximum is a comment, not an enforced cap. Do not introduce an implicit cap while retaining existing behavior. Check overflow and the special cases when implementing recreation.

References: [`creation_finalize`](../src/comm.c), [`do_level` and `gain_exp`](../src/update.c), and [`exp_per_level`](../src/skills.c).

### 2. Skills, practices, and other advancement

- Recreation clears both current and saved prior skill percentages, including `old_learned`. New-build skills start at 1% and must be practiced again. Remove `practice -old` and its pfresh-specific restoration paths and messages when retiring pfresh.
- Retain `old_learned`, its player-file persistence, and its clan skill handling: they preserve clan skill proficiency while access is unavailable or clan skills are recalculated. Clear the saved values during recreation, so clan skills cannot regain pre-recreation proficiency. Existing characters who have old pfresh proficiency lose access to `practice -old` when it is retired; plan the transition and player-facing communication explicitly.
- Reset unspent practices, trains, skill points, trained attributes and resources, retrain and half-train counters, and previously purchased skills and groups. Initialize the recreated character with normal level-one resources; re-leveling awards resources normally without carrying old balances or investments forward.
- Remove the existing kit without refunding its practice cost. A replacement kit is normally unavailable until level 10.

References: [`do_kit` and `practice -old`](../src/act_info.c), [`fwrite_char`](../src/save.c), and [`do_level`](../src/update.c).

### 3. Clan departure

- Remove the character from the clan system entirely and make them unclanned at level 1, not a loner or outcast. Clear their old clan rank, membership, permissions, and clan-granted skills. Clan merit is lost.
- A personal room within a clan hall loses its personal ownership on departure. A separately owned personal home may be retained by an unclanned character. Verify how each is owned, persisted, and accessed, and preserve independent home ownership without retaining clan affiliation.
- A clan leader cannot recreate until they transfer leadership. Apply this to every leader, not only a sole leader; validate it before beginning the transition and again at commit.
- The last member of a clan cannot recreate while the clan exists; they must manually disband the clan first. Recreation must not disband a clan as a side effect. Validate this before beginning the transition and again at commit.
- Apply normal clan departure rules to clan-owned contributions, including recalculating membership-based awarded tribute. Preserve the agreed recreation-specific exceptions: the character becomes unclanned, loses personal merit and clan-hall room ownership, and cannot trigger clan disbandment. Audit any departure effects on donations or clan balances and preserve the normal rules for those contributions.
- Membership exists both in legacy player fields and in separate clan records. Clearing the player file alone can allow login to reattach the membership. Define a recoverable commit across player and clan data, including write failures and interruptions.

References: [`clan.c`](../src/clan.c), [`save.c`](../src/save.c), and the login path in [`comm.c`](../src/comm.c).

### 4. Possessions, money, and pets

- On commit, deposit all worn and carried equipment, items, and money into the character's vault. If the vault lacks capacity, reject recreation; the player must make enough room first. Existing vault contents and balances remain there. A cancelled draft or failed commit must not move or destroy possessions.
- Pets and everything they carry, including items and money, are lost on commit. Cancellation or a failed commit must leave the original pet and its possessions unchanged. Define safe handling for absent pets.
- Broaden vault eligibility as a separate required prerequisite, using trade as a starting point while preserving safe storage semantics (see below). Decide how to handle eggs and bricks and any remaining restricted items; assess reuse of the reclass bank deposit without bypassing the agreed preservation and capacity rules.
- Avoid repeatedly granting starting money, equipment, maps, or other new-character benefits alongside retained possessions.

Reference: [`bank.c`](../src/bank.c) and [the reclassing plan](reclassing-plan.md).

**Prerequisite: review and broaden vault eligibility.** Implemented in the current change, pending deployment of the revised vault help. The vault supports no-drop items, same-owner links, modified materials, timers, and temporary effects; it rejects corpses and retains defensive restrictions for owner/loot-tracking state and other items that cannot be saved safely. Recreation banks worn no-remove items without first removing them from the live character.

- No-drop items are allowed. Trade rejects linked items and Nethermancer robes, but same-owner links may be stored in a personal vault. Worn no-remove items are included in recreation deposits.
- Preserve same-owner links and modified materials through vault and inventory saves. Reject player and mob corpses, including in containers. Keep a defensive restriction on any non-corpse item with `owner` or loot-tracking state because that state is not safely serialized.
- Allow timed items and items with temporary effects. Add vault ticking so object expiration, stolen timers, and temporary effects advance while the character is online, including within nested containers. Match carried items while offline: save the remaining values and resume ticking when the character is loaded; do not subtract elapsed offline time. Verify logout, restart, copyover, and linkdead behavior against carried items.
- Continue checking container contents recursively and preserve all nested items. Check persistence, capacity, and the interaction with recreation's all-or-nothing deposit.
- Nethermancer robes are explicitly excluded from trade, but have no special vault prohibition; their usual save and item-state restrictions still apply. Worn no-remove robes must be removed before a manual vault deposit.
- Test normal deposits and withdrawals, save/reload, nested objects, timed items and temporary effects advancing and expiring while online and remaining paused offline, and reclass and recreation integration. Update vault help to match the resulting rules.

### 5. Remorts and special character states

- Remove vampire, werewolf, and mummy remort status during recreation and refund the XP lost when remorting. Block recreation while a character participates in Highlander; they must leave the event first. Do not carry Highlander state or event bonuses into the recreated build. Provide an immortal a way to clear a stale Highlander flag left from an old event. Define interactions of other special states with a new race, class, alignment, and deity.
- Current remort sets level and XP to 25 and `25 × XP per level`, respectively. A character who remorts at level 51 therefore loses 26 XP-per-level units, not 25; old pfresh likewise adds 26 units. At the same rate, a level-51 remort with `51 × rate` XP needs `77 × rate` available at recreation to preserve enough progress for the original 51-to-25 reset and return to level 51. Preserve any additional earned XP as well.
- Draft PR [#48](https://github.com/danielmunro/moosehead/pull/48) preserves XP above the level-51 threshold through the remort reset. Verify its interaction with the recreation refund, different XP rates, and legacy characters; do not automatically level or duplicate XP on repeated recreation/remort. Show the refund and resulting progression in the preview.
- Reset specialization, species enemy, nodes, shapeshift and morph state, temporary affects, and old racial or class-derived flags and statistics. Initialize the new build's corresponding state through creation and avoid carrying over incompatible derived values.
- Characters with legacy races or class/origin combinations, including smurfs, mutants, and historical elementalist-origin hybrids, may recreate. Their draft may select only races, classes, and origins currently available in normal character creation; legacy options are not retained or made selectable merely because the original character had them. Confirm the exact currently selectable choices in the implementation.

### 6. Character identity and history

Review saved fields explicitly instead of copying or resetting the whole character indiscriminately:

- Reset the old deity, alignment, sacrifice points, deity favor, and trials, including pending deity changes and related timers. Use the recreated build's deity and alignment choices. A deity trial is a temporary challenge, such as not fleeing or killing a specified alignment, with potential skill-point rewards.
- Reset bounty. Preserve quest wins, achievements, and kill/death and theft history, along with other character history unless explicitly reset.
- Reset killer, thug, ruffian, and thief flags, including the ruffian timer. Retain administrative restrictions. Characters not in good standing with immortals, including frozen or denied characters, cannot recreate. Determine which other administrative states count as not in good standing. Reset other nonadministrative sanctions and timers, including clan restrictions, combat tracking timers, and build-specific cooldowns; do not reset retained history, player settings, or item timers as a side effect.
- Preserve creation date, hours played, descriptions, title, aliases, macros, prompt, display settings, and note-read markers. Let the player choose a new surname during creation. Review any other preferences separately.
- Password and account ownership, player ID, character name, and external references must remain consistent with the same character.

The old pfresh reset clears a number of statistics, flags, and timers; these are historical behaviors, not decisions for this feature. See [`fwrite_char`](../src/save.c) and `CON_PREFRESH_CHAR` in [`comm.c`](../src/comm.c).

### 7. Eligibility and migration

- Block recreation for clan leaders until they transfer leadership, for a clan's last member until they manually disband it, and for characters not in good standing with immortals, including frozen or denied characters. Preserve administrative restrictions. Define any other disqualifying administrative states. Immortals may recreate but lose immortal status and privileges and can progress only to level 51 plus a normal remort; any future immortal appointment follows the ordinary process. Block recreation during combat, gladiator or Highlander events, or a pending reclass. Unclaimed characters and characters with otherwise unavailable legacy races or class/origin combinations may recreate, choosing only currently selectable creation options. Decide eligibility for any other special events. Recreation is initiated in game by the logged-in character.
- Characters who would have been required to pfresh must be routed through the normal recreation flow; do not retain pfresh as a separate option. Decide how to recognize and route those characters and preserve any existing entitlements. Replacing the prompt does not automatically eliminate older file migrations: characters that never recreate must still load safely, unless an explicit migration policy requires them to recreate.
- Recreation has no cost, cooldown, or usage limit. Verify that the economy and advancement rules remain sound across repeated use.

## Implementation status

The vault and remort prerequisites have merged. Initial recreation code calculates the preserved XP and remort refund with overflow checks, calculates a level preview, and checks the agreed combat, event, debit-level, account restriction, and clan eligibility rules. Creation finalization also has a recreation mode that avoids newcomer and pfresh side effects and resets selected skill percentages. A preliminary save candidate combines that build with retained character history and a vault snapshot without changing the live character. Save/reload and failed-save tests pass; it still needs a complete saved-field audit before integration. A detached draft can run through the default creation path and stops at a dedicated confirmation state. A preview and non-mutating clan-departure snapshot are available, and clan saves now report errors; these pieces are not yet connected to a live session or recovery protocol. These changes are not yet connected to a player command.

The existing session and clan paths need more work before a draft can safely commit:

- Creation expects `descriptor->character` to be the character being built, while the original remains in the live world. A draft must isolate both the original and its pet, reserve the name against concurrent logins, and safely unwind on cancellation, disconnect, copyover, and restart. The existing duplicate-login and disconnect paths cannot be reused unchanged.
- Clan membership is stored separately from the player file. `remove_clan_member` mutates live clan state and may remove a personal room. A non-mutating departure snapshot and checked clan save now exist, but a recoverable commit still needs a durable transaction or recovery protocol covering both files and clan-hall effects.
- Vault deposit preparation has a recreation variant that includes worn no-remove items without changing the original. Wire it into the recoverable commit and test save failures.
- Recreation finalization is isolated from newbie/pfresh side effects and resets selected skills to 1%; the complete draft flow still needs integration and coverage. The old pfresh login and `practice -old` paths also still need to be retired.

## Implementation and validation

1. Retain and honor existing debit levels without a bulk conversion. Block recreation until credits are spent, except for explicit forfeiture at the level cap as part of final confirmation. Resolve interactions with remort refunds and legacy mandatory-pfresh characters; keep the spending and persistence code.
2. Deploy the separately implemented vault eligibility and ticking changes, and install the revised vault help. Complete this prerequisite before recreation.
3. Resolve the remaining clan, possessions, remort, and eligibility decisions above; document each decision as it is made.
4. Identify creation code that mutates world state, saves, grants starting items, or relies on pfresh flags. Separate draft construction and validation from permanent changes. Reuse existing code only where its behavior matches the chosen rules.
5. Design ownership and recovery for the original, draft, player save, clan data, and possessions. Lock the character against concurrent play; define cancel, disconnect, copyover, restart, and partial-write behavior. Existing reclass saves a pending transition before creation, so it does not by itself provide recreation's pre-commit cancellation guarantee.
6. Implement the player flow and preview, followed by a single explicit confirmation and recoverable commit. Keep the original intact on pre-commit failures. Integrate and verify the remort XP-preservation change from PR #48.
7. Test creation choices, skills starting at 1% with no restoration of past proficiency, exact XP thresholds, kit removal without a refund, clan and vault deposit handling (including insufficient capacity), repeat recreation, and all preservation/reset rules, including removal of immortal privileges and ordinary mortal level/remort limits. Exercise cancellation and failures at each boundary, concurrent sessions, disconnects, copyover and restart, including old pfresh and remort cases. Verify that a level-51 remort with unchanged XP-per-level can recreate, manually reach level 51, remort again, and manually return to level 51 without gaining or losing the refunded progress.
8. Route remaining pfresh-eligible characters through normal recreation; remove the separate pfresh player flow, `practice -old`, and their pfresh-specific proficiency restoration paths. Retain `old_learned` and its persistence for clan skills, handle old player files, and communicate the retirement. Add player-facing help and playtest representative existing characters before declaring the work complete.
