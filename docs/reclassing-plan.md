# Reclassing: findings and plan

## Status

The `reclass` command prepares a pending character and bank deposit together, saves them before disconnecting, and resumes character creation on the next login. It preserves playtime and avoids the ordinary death path. The original implementation had been disabled for an undocumented reason.

Players can still create a new character directly as a reclass; that is a separate path. The legacy eligibility rules still allow an elementalist to reclass into any reclass except berzerker, including combinations that cannot be selected during direct creation.

## Direction discussed

For this pass, keep the original reclass behavior as closely as practical where its intent is clear, and fix unintentional bugs. The agreed exceptions are preserving accumulated playtime and safely banking possessions instead of using an ordinary death. Resolve ambiguous or conflicting behavior before treating it as an intentional rule.

- Add a character-owned bank for money and equipment as a useful feature in its own right; see [bank-plan.md](bank-plan.md). On reclass, automatically transfer the character's money and equipment into the bank instead of relying on a corpse. Define capacity, containers, pets, temporary and restricted items, and failure recovery before implementing the transition.
- Practice refunds are on hold while deciding whether characters can switch between their old and new classes. Refunding investment while preserving old-class skills could duplicate that investment.
- If refunds are pursued, for characters whose lifetime practice gains are tracked, record **all** practices gained, including level-up awards, prophet bonuses, skill-point conversions, train conversions, and other sources. The refund replaces the unspent balance, with the current balance as a minimum; do not add the full refund on top of that balance.
- If refunds are pursued, for existing characters without a tracked history, estimate the refund as **level × maximum practices gained per level at maximum wisdom**, including the prophet kit bonus if applicable. This is an approximation; it cannot recover historical conversions or kit changes. Distinguish missing history from a tracked total of zero.
- If refunds are pursued, determine the exact tracking start point, how to handle practice gains and spending during and after reclassing, and whether initial practices count. Verify the maximum wisdom gain against the actual game tables and race/stat rules. The command currently permits only one reclass; revisit accounting if that changes.
- Class switching is interesting but needs a separate design for active skills, character resources, equipment restrictions, and switching conditions. It is not required for this reclass work.

## Findings

### Mage origin was mistaken for an unset origin — fixed

`reclass` saves the old class in `old_class`, but mage has numeric class ID `0`. In the default character-creation path, [creation_finalize](../src/comm.c) also interprets `old_class == 0` as "not set" and can choose an origin from the player's preferred attribute. For example, a mage reclassing to druid could be assigned cleric as their origin after selecting wisdom in the default path.

**Verified:** An isolated test exercised the actual creation input and finalization code with a simulated reclassing character. A mage-origin druid choosing the default setup and wisdom became cleric-origin; choosing intelligence retained mage. Mage-origin assassins and samurai choosing default setup and strength became thief- and warrior-origin respectively. A mage-origin wizard remained mage. This tested the creation step, not the full command, reconnect, and save lifecycle. A customized mage-origin druid retained mage through stat selection; the test did not complete the deity step.

Direct creation is a separate flow: the player can explicitly select mage while customizing, or defaults select an origin based on the preferred attribute. The owner successfully created a mage-origin druid directly. The verified overwrite concerns the disabled reclass flow, not ordinary login or all new reclass characters.

Original class affects mechanics such as mana and health gains, some spell effects, and magical resistance checks.

**Fix:** Character creation now preserves the existing origin when finishing a reclass, including mage (ID 0), while direct creation retains its origin-selection behavior. Focused tests cover mage-origin druids, assassins, samurai, and wizards, a non-mage origin, customized reclassing, and direct default creation. No player-file format change is needed.

### Reclassing uses an in-game death to remove equipment

The former `reclass` function reset the character and called `raw_kill(ch, ch)` before forcing them to quit. In normal rooms, the death path generally puts equipment in a corpse in the world. The player must reconnect and complete creation to recover it; the corpse can expire or be lost during a world reset. Some items follow different death rules, and no-death rooms, Highlanders, clans, and other special cases follow different paths.

**Recommendation:** Automatically place money and equipment in the proposed bank through a reclass-specific transition. Decide how inventory, containers, pets, temporary and restricted items, capacity, and failures work. Test special rooms, clan and Highlander states, pets, and interruptions; do not assume every item should be retained without a design decision.

### Failed saves can leave a partial transition

The former flow mutated the live character, invoked death behavior, then called the forced-quit path. That path attempts to save but does not stop the disconnect when the save fails. A failed save can leave the old player file alongside already changed world state, such as a corpse and moved items. Interruptions during the subsequent character-generation flow also need explicit behavior.

**Recommendation:** Define a recoverable persistence boundary before enabling the command. Ensure a failed save does not silently complete a destructive transition, and decide what happens after a crash or disconnect at each stage. Test save failures, reconnects, restart/copyover during the flow, and account-owned as well as unclaimed characters. The exact persistence mechanism should follow the chosen transition design rather than being assumed up front.

**Investigation:** `save_char_obj` already writes a temporary player file and renames it after a successful write; tests cover write and rename errors preserving the previous file. That protects the player file, but cannot roll back the live character, corpse, or other changes already made by `raw_kill`. Checking the result in `force_quit`, or saving once before the transition, would not make those changes atomic. The new reclass transition prepares the bank deposit and pending character together before saving.

**Proposed boundary:** Store the banked possessions, banked money, reclass state, and pending origin/class together in one recoverable player save. Prepare the new representation without mutating live world objects; commit it with the existing temporary-file-and-rename mechanism before removing or changing any live objects. If the save fails, keep the original character and belongings in play. After a successful commit, complete the in-memory transition without another destructive death; after a disconnect or restart, load the committed pending state and resume creation. If the bank instead uses a separate file, define a recovery protocol across both files; two independent renames are not an atomic transaction. Account, clan, pet, and other external state need explicit ownership and recovery decisions.

A rename provides a file replacement boundary but is not, by itself, a guarantee of durability across a power failure; decide separately whether file and directory synchronization is required. During character creation, ordinary disconnect handling intentionally does not save (`should_save_disconnected_character` only saves playing/editor states), so resume from the last committed checkpoint and define exactly when completion is persisted. The pending save is retained if creation is interrupted or the completed character cannot be saved.

### Default packages ignored the original class — fixed

Default creation previously always used the current class's fixed package. For example, a cleric-origin druid received the mage-druid package despite a separate cleric-druid package being defined. Default selection now uses the package matching the origin for monk, paladin, berzerker, druid, assassin, and samurai. It falls back to the class's existing default for other origins, including historical elementalist combinations. Customized creation is unchanged. Tests cover both origins for each class, direct creation, the fallback, and customization.

### Existing reset and its side effects

The following describes the former code, not necessarily the rules of the current implementation. `reclass` mutates the existing character, calls `raw_kill`, sets `PLR_RECLASS`, and forces a quit; the next login enters character creation. [act_comm.c](../src/act_comm.c), [fight.c](../src/fight.c), [comm.c](../src/comm.c)

| Area | Dormant behavior |
| --- | --- |
| Class and level | Records the current class as `old_class`, changes to the selected class, and sets level to 1. Creation later temporarily sets level 0, then starts the character at level 1. |
| Skills and advancement | Clears learned skills and removes groups. Resets practices to 5, trains to 3 initially, creation points to the race base, and retrain and resource-training counters to zero. Creation rebuilds skills and groups and sets trains to 1 before the login path adds 3. The old penalty calculation is commented out. |
| Stats and resources | Resets permanent stats to racial values, and maximum/initial HP, mana, and movement to 20/100/100. Creation applies its normal stat allocation and initializes resources again. Temporary affects and damage effects are removed. |
| Experience and playtime | Sets experience and `played` to zero. Creation and the subsequent level-1 login assign starting experience; other time/history fields require separate review. |
| Clan | Sets the legacy `clan` and rank fields to zero, but does not remove `pcdata->clan_info` or delete the separate clan membership. `is_clan` recognizes that membership, and login looks it up again and reapplies clan skills. Faith-clan login can also change deity. The resulting combination needs deliberate handling. |
| Deity and alignment | Resets the deity favor timer; death or quit can fail an active deity trial. Default creation resets alignment to neutral; customized creation can behave differently. The reset itself does not explicitly clear deity. |
| Remort and specialization | Clears vampire, werewolf, and mummy flags, specialization, kit, and species enemy; race and associated physical traits are reapplied. Other remort-specific state is not comprehensively audited. |
| Other fields | Explicitly clears sacrifice points, trumps, killer and thief flags, and attempts to clear a ruffian flag. Fields such as quest history, achievements, account ownership, and other counters are not explicitly reset in `reclass`; indirect changes or later creation logic must be checked before promising they persist. |
| Money and equipment | Ordinary death normally creates a corpse and moves carried and worn objects into it; no-death rooms, Highlander rules, floating equipment, and item flags have different outcomes. Existing vault contents and balances are not explicitly reset. |
| Pets and session | The forced-quit path saves and extracts the character and disconnects the client. Pet persistence and account-menu behavior across the whole transition need dedicated tests. Save failure does not stop forced quit. |

Creation also gives a level-1 character starting money, outfit, maps, and a school starting room. A new reclass flow must explicitly decide whether those new-character grants apply in addition to banked possessions. The existing separate account and clan records mean their consistency cannot be assumed from saving the player file alone.

### Decisions for the new transition

- **Possessions:** Automatically store carried and worn items and money; reject the transition before any changes if capacity or item restrictions prevent a complete deposit. Decide how pets and items with temporary or special ownership rules are handled.
- **History:** Preserve the character’s accumulated playtime through reclassing. Decide whether to retain clan membership and merit, deity and alignment, quest and achievement history, sacrifice points, and other lifetime counters. These are player-facing decisions; the legacy reset is not a recommendation.
- **Progression:** Keep the legacy level-one restart and its reset of experience, skills and groups, attributes, trains, and resources, correcting unintended behavior as needed. Practice refunds remain on hold, especially while class switching is unresolved.
- **Recovery:** Save the pending reclass and banked belongings together, then define restart, reconnect, copyover, and character-creation completion behavior. Do not enable the command until failure and lifecycle coverage is in place.

### Progression and retained character history need design

The dormant implementation resets the character to level 1, clears skills, resets trained resources and attributes, and sets experience and played time to zero. Its `fPenalty` parameter is present, but the old penalty calculation is commented out. Some state is retained or reset elsewhere in the flow. Creating a new character directly as a reclass is now possible, so the reason to transform an established character—and which benefits or costs should carry over—needs clarification.

**Recommendation:** Develop the proposed bank and practice refund into a complete player-facing design. Decide level and experience, trains, stats and mana, skills and groups, clan membership and merit, deity and alignment, remort status, achievements, playtime, quests, and other character history. Avoid treating the current reset as intentional policy without checking.

### Legacy and elementalist paths need dedicated review

`MHS_OLD_RECLASS` takes a special branch before the normal destination and level checks. The dormant code also allows elementalists to choose any reclass except berzerker, even when elementalist is not one of that class's normal allowed origins. Skill lookup and creation logic may not have been designed for every such combination. These legacy paths remain supported by the command; broader combination-by-combination balance and gameplay testing remains useful.

**Recommendation:** Decide whether to keep the legacy flag and the broad elementalist options. If retained, test origin preservation, class eligibility, default groups, skill availability, casting, and saves for representative combinations; review every permitted combination before promising support.

## Suggested sequence

1. **Creation fixes complete.** The mage-origin overwrite and origin-specific default packages are covered by focused tests.
2. **Design the bank and practice refund.** Settle storage rules, practice tracking and existing-character estimates, and failure handling. Implement the bank as a useful feature independently where practical.
3. **Implemented:** Prepare the progression reset and bank deposit together, save before disconnecting, and retain the pending save until creation completes successfully. Reject restricted or non-removable items, insufficient capacity, currency overflow, combat, active events or deity trials, and pets that are absent or carrying equipment.
4. **Tested:** Automated tests cover eligibility, origin, belongings, save failures, account selection, interrupted creation, and copyover during creation. A disposable local-game playtest covered a mage-to-druid transition, a stored item, playtime and currency, and disconnecting and resuming during creation. Additional clan, Highlander, and class-combination playtesting remains useful.
5. **Help and deployment:** The updated help below is installed in the local and production game volumes and will be loaded when the game is restarted.

## Reclass help text

```text
RECLASS

Syntax: reclass check
        reclass <class>

Characters from level 26 through 51 can begin again as an eligible reclass.
Elementalists must reach level 51. Type 'reclass check' to see your choices.

Reclassing returns you to level 1. Your experience, skills, groups, stats,
and training are reset, including skill percentages saved from a prefresh.
Your original class becomes your origin class, and your playtime is preserved.

Your carried coins and possessions, including worn equipment, are stored in
your personal bank and vault. If anything cannot be stored safely, or your
vault lacks room, reclassing will not begin. Cursed, linked, and expiring
items cannot be stored. If you have a pet, it must be with you and carrying
no equipment.

Once the change is saved, you will be disconnected. Reconnect to complete
character creation. If you disconnect during creation, reconnect to start
that process again.
```
