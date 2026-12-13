# Reclassing: findings and plan

## Status

The in-game `reclass` command is disabled by an unconditional early return in `do_reclass` in [act_comm.c](../src/act_comm.c). The reason is not documented in the code. The dormant implementation has correctness and design issues, but we do not know whether any one of them caused it to be disabled.

Players can still create a new character directly as a reclass; that is a separate path. Historically, an existing elementalist could reclass into any reclass except berzerker, allowing combinations that cannot be selected when creating a new character. Preserving or changing that behavior is a design decision.

## Direction discussed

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

The dormant `reclass` function resets the character and calls `raw_kill(ch, ch)` before forcing them to quit. In normal rooms, the death path generally puts equipment in a corpse in the world. The player must reconnect and complete creation to recover it; the corpse can expire or be lost during a world reset. Some items follow different death rules, and no-death rooms, Highlanders, clans, and other special cases follow different paths.

**Recommendation:** Automatically place money and equipment in the proposed bank through a reclass-specific transition. Decide how inventory, containers, pets, temporary and restricted items, capacity, and failures work. Test special rooms, clan and Highlander states, pets, and interruptions; do not assume every item should be retained without a design decision.

### Failed saves can leave a partial transition

The dormant flow mutates the live character, invokes death behavior, then calls the forced-quit path. That path attempts to save but does not stop the disconnect when the save fails. A failed save can leave the old player file alongside already changed world state, such as a corpse and moved items. Interruptions during the subsequent character-generation flow also need explicit behavior.

**Recommendation:** Define a recoverable persistence boundary before enabling the command. Ensure a failed save does not silently complete a destructive transition, and decide what happens after a crash or disconnect at each stage. Test save failures, reconnects, restart/copyover during the flow, and account-owned as well as unclaimed characters. The exact persistence mechanism should follow the chosen transition design rather than being assumed up front.

**Investigation:** `save_char_obj` already writes a temporary player file and renames it after a successful write; tests cover write and rename errors preserving the previous file. That protects the player file, but cannot roll back the live character, corpse, or other changes already made by `raw_kill`. Checking the result in `force_quit`, or saving once before the transition, would not make those changes atomic. The equipment bank described above is not yet implemented, so there is currently nowhere to commit the intended stored belongings.

**Proposed boundary:** Store the banked possessions, banked money, reclass state, and pending origin/class together in one recoverable player save. Prepare the new representation without mutating live world objects; commit it with the existing temporary-file-and-rename mechanism before removing or changing any live objects. If the save fails, keep the original character and belongings in play. After a successful commit, complete the in-memory transition without another destructive death; after a disconnect or restart, load the committed pending state and resume creation. If the bank instead uses a separate file, define a recovery protocol across both files; two independent renames are not an atomic transaction. Account, clan, pet, and other external state need explicit ownership and recovery decisions.

A rename provides a file replacement boundary but is not, by itself, a guarantee of durability across a power failure; decide separately whether file and directory synchronization is required. During character creation, ordinary disconnect handling intentionally does not save (`should_save_disconnected_character` only saves playing/editor states), so resume from the last committed checkpoint and define exactly when completion is persisted. Keep `reclass` disabled until storage, recovery, and failure-injection tests are in place.

### Default packages ignored the original class — fixed

Default creation previously always used the current class's fixed package. For example, a cleric-origin druid received the mage-druid package despite a separate cleric-druid package being defined. Default selection now uses the package matching the origin for monk, paladin, berzerker, druid, assassin, and samurai. It falls back to the class's existing default for other origins, including historical elementalist combinations. Customized creation is unchanged. Tests cover both origins for each class, direct creation, the fallback, and customization.

### Progression and retained character history need design

The dormant implementation resets the character to level 1, clears skills, resets trained resources and attributes, and sets experience and played time to zero. Its `fPenalty` parameter is present, but the old penalty calculation is commented out. Some state is retained or reset elsewhere in the flow. Creating a new character directly as a reclass is now possible, so the reason to transform an established character—and which benefits or costs should carry over—needs clarification.

**Recommendation:** Develop the proposed bank and practice refund into a complete player-facing design. Decide level and experience, trains, stats and mana, skills and groups, clan membership and merit, deity and alignment, remort status, achievements, playtime, quests, and other character history. Avoid treating the current reset as intentional policy without checking.

### Legacy and elementalist paths need dedicated review

`MHS_OLD_RECLASS` takes a special branch before the normal destination and level checks. The dormant code also allows elementalists to choose any reclass except berzerker, even when elementalist is not one of that class's normal allowed origins. Skill lookup and creation logic may not have been designed for every such combination. Reclassing is currently disabled, so these paths have not been validated as working features.

**Recommendation:** Decide whether to keep the legacy flag and the broad elementalist options. If retained, test origin preservation, class eligibility, default groups, skill availability, casting, and saves for representative combinations; review every permitted combination before promising support.

## Suggested sequence

1. **Creation fixes complete.** The mage-origin overwrite and origin-specific default packages are covered by focused tests.
2. **Design the bank and practice refund.** Settle storage rules, practice tracking and existing-character estimates, and failure handling. Implement the bank as a useful feature independently where practical.
3. **Design and implement the reclass transition.** Decide eligible classes and retained history, bank money and equipment without an ordinary death, and handle save failures and interrupted transitions. Decide whether confirmation is needed before irreversible changes.
4. **Test the full lifecycle.** Cover eligibility and rejection, origin and groups, belongings, successful persistence, failed saves, disconnect and restart at each stage, account selection, copyover, clan and Highlander behavior, and completion of character generation. Include a real playtest using disposable characters and data.
5. **Update player help and enable the command.** Check the exact help text with the game owner as required by [AGENTS.md](../AGENTS.md), then enable the command only after the agreed tests pass.
