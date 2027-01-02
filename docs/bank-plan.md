# Character bank and vault

**Current implementation note:** Shards are stored as a separate character-owned balance alongside eggs and bricks. Deposit and withdrawal accept the existing quantity forms; `deposit all` and `withdraw all` include shards. Ordinary bank transactions follow the normal player-save cycle. Earlier persistence proposals in this document describe the original design and do not reflect the later removal of per-transaction saves.

## Goal

Give each character a bank balance and equipment vault, accessible through existing money changers. Otho in Midgaard is the first access point. All participating bankers expose the same character-owned storage; it is not shared with other characters on the account. Storage survives logout, restart, and copyover.

This is useful independently of reclassing. Later, reclassing should deposit the character's money and equipment safely rather than create a corpse.

## Player experience

- Bankers handle gold and silver and provide access to a vault. The bank has no recurring rent initially.
- Preserve existing money-changing behavior: giving a money changer silver returns gold plus any silver remainder; giving gold returns silver. Keep the current 5% exchange fee, rounding, and return of amounts too small to change unless deliberately redesigned. Banking is separate from exchanging money.
- Keep the existing `deposit` and `withdraw` forms for eggs and platinum bricks (such as `deposit eggs 5` and `withdraw all`) as aliases. Add the familiar quantity forms `deposit 5*egg` and `withdraw 5*egg`, and matching-item forms such as `deposit all.egg` and `withdraw all.brick`. These forms are implemented.
- For currency, use natural forms such as `deposit 1000 gold` and `withdraw 500 silver`; also accept `deposit 1000*gold` and `withdraw 500*silver`. Add vault commands to list, store, and retrieve items. The approved command help is below.
- Require a banker for deposits and withdrawals. A vault listing from anywhere is an optional convenience, not a requirement for the first slice.
- Provide 50 item slots initially; count each item, including nested contents. Show used and available capacity.
- Manual deposits take items from inventory; worn equipment must first be removed. Reject a withdrawal if the resulting inventory would exceed carry limits. Failed operations leave the money and items where they were.
- Allow containers only when every nested item is eligible and the entire container fits. Reject the whole deposit otherwise. Preserve nesting, item properties, and ownership.

## Item rules

Reuse normal persistence and ownership restrictions rather than turning the vault into a way to preserve items that cannot ordinarily be saved. Define behavior for cursed or no-drop items, keys, maps, under-development items, temporary items, limited/owned items, and items that melt or disappear under particular conditions. In particular, reclassing must have an explicit resolution for a character carrying an item that cannot be stored.

The original implementation rejected timed items because vault contents did not tick. The current change permits them and advances their timers while loaded; offline time is handled like carried items, with remaining durations saved and resumed on load.

The existing `fwrite_obj` applies level, key, map, and under-development filters and can skip an entire container subtree. Audit these rules and the corresponding load path before reusing it. A successful deposit must never be acknowledged if any deposited item or nested content will be silently omitted on save.

## Current rules

- **Capacity:** 50 items per character, counting each container and nested item. Gold, silver, eggs, bricks, and shards do not use vault slots. A full inventory may not fit. Reject an entire container or new-style bulk deposit if it exceeds capacity.
- **Eligible items:** Permit saveable carried items, including owned items and containers whose entire contents qualify. Check every descendant and the loader's nesting limit. Apply normal player-save restrictions for the current character, including level, keys, maps, and under-development areas. Because eligibility can change (for example when `logout_tracker` expires or a character reclasses to level 1), storage must never silently skip an accepted item on a later save: define stable vault serialization and reject unsafe state changes rather than copying the current conditional skip behavior. Preserve ownership, object state, and rarity accounting.
- **No-drop and linked items:** Allow no-drop items and items linked to the vault owner; reject links to another character. Moving a temporarily uncursed no-drop item out of inventory removes its temporary uncurse, as it does for trade. Preserve same-owner links for stored and nested items on save and reload.
- **Other flags:** Allow `ITEM_MELT_DROP`; storing an item does not drop it, and it will still melt if dropped after retrieval. Reject `ITEM_INVENTORY`. `ITEM_ROT_DEATH` alone does not prevent storage; retain its ordinary death behavior after retrieval.
- **Timers and affects:** Allow object expiration timers, stolen timers, and temporary item affects. Stored items and nested contents tick while loaded and pause offline, matching carried items. An expired ordinary container and its contents are removed as with a carried container; player corpses preserve their contents. Preserve permanent affects and `wear_timer`; the wear-timer update logic is currently commented out. Items already stored remain retrievable if rules later change.
- **Corpses and item state:** Reject player and mob corpses, including inside containers. Preserve modified materials and same-owner links through vault and inventory saves. Retain a defensive rejection for any non-corpse item with `owner` or loot-tracking state, which is not safely represented in the current player-file format. Preserve existing level, key, map, and under-development save restrictions.
- **Manual transactions:** Store only inventory items; worn equipment must be removed. Retrieval checks carry number and weight. Currency operations reject invalid or overflowing amounts and insufficient balances. Preserve money-changing and the legacy egg/brick syntax and behavior.
- **New bulk item forms:** Validate the full selection and contents before applying a change; on failure explain the reason and move nothing. Existing egg/brick forms retain their current partial-deposit behavior. A successful operation must not report or save only part of the requested new bulk transfer.

## Command help

The shard banking text below is prepared for deployment. Update game and OLC help independently to preserve unrelated changes.

```text
BANKING

Visit a money changer to deposit or withdraw gold, silver, eggs, shards, and platinum
bricks. Each character has a separate bank balance.

  deposit 1000 gold       Deposit 1,000 gold.
  withdraw 500 silver     Withdraw 500 silver.
  deposit 5*egg           Deposit five eggs.
  deposit 5*shard         Deposit five shards.
  withdraw 5*shard        Withdraw five shards.
  withdraw all.brick      Withdraw all platinum bricks.

Existing forms such as 'deposit eggs 5' still work. 'withdraw all' withdraws
all eggs, bricks, and shards, but not coins. Your balance appears after a transaction.
Only standard, unmodified eggs, bricks, and shards can be deposited.
Giving coins to a money changer still exchanges them for the other denomination.

VAULT

Visit a money changer to store or retrieve items. Each character has a separate
vault with space for 50 items.

  vault list              List your stored items and available space.
  vault put sword         Store a sword from your inventory.
  vault get sword         Retrieve a sword from your vault.

Remove worn items before storing them. Containers and each item inside them
count toward the limit. Cursed items and items linked to you may be stored.
Timed items and temporary effects continue while you are online and pause
while you are offline. Corpses and some other items cannot be stored. Items
remain in the vault if you cannot safely carry them.
```

## Integrating existing egg and brick storage

Treat gold, silver, eggs, and platinum bricks as balances in one character-owned bank, separate from the item vault. Present one coherent balance through bank interactions and `score`; reuse the same banker lookup, transaction validation, save-failure handling, and clear success messages for all four asset types. Keep Otho's coin-exchange behavior separate.

The existing implementation stores eggs and bricks as counts in `BankEggs` and `BankBricks` in the player file. Deposits currently remove the objects and increase those counts; withdrawals create standard objects and decrease the counts. Continue to read existing balances without conversion or loss, and preserve the existing commands and their accepted quantities. Keep the stored counts as the source of truth rather than duplicating them as vault objects. Gold and silver use their own stored balances; neither the balances nor eggs and bricks consume vault capacity.

Bring egg and brick transfers into the same save-aware transaction boundary as the new operations. These commands now prepare and save the candidate state before applying the live changes. Prepare the candidate state first and report success only after it is saved; a failed deposit or withdrawal must leave the original items and balances intact. Check currency and count overflow, item availability, and withdrawal carry limits. Preserve the existing behavior where a legacy deposit requesting more than carried deposits what is available; retain existing `deposit all` and `withdraw all` meanings. New forms should produce the same results as their equivalent legacy forms.

Existing egg and brick deposits discard individual object state and withdrawals recreate the standard prototype. Verify that existing bankable objects cannot have meaningful instance-specific state before retaining that behavior; otherwise define preservation or reject affected items rather than silently losing data. Test existing player files and balances, save failure, capacity, and equivalent old and new command forms.

## Persistence and failure handling

Prefer keeping vault contents and currency in the existing character file, using a distinct section from carried objects. Existing files without a vault load as empty. Reuse the existing object serialization where appropriate, including nested objects, but make save eligibility and destination explicit; stored objects must not be loaded into inventory, equipped, counted toward carry weight, or apply affects.

A deposit or withdrawal changes both inventory and vault or both carried and banked currency. Treat each operation as one player-file transaction:

1. Validate the entire operation, including limits, item eligibility, and numeric bounds.
2. Prepare a candidate character/vault state without permanently mutating live world state.
3. Write and commit the candidate player file using the existing temporary-file-and-rename mechanism.
4. Only after a successful commit, apply the corresponding live change and report success. On failure, preserve the original live state and report the failure.

The game currently uses a single shared temporary player-save path; verify that saving is serialized with other save and copyover operations. Atomic rename makes a file replacement boundary, not a power-loss durability guarantee; decide whether file and directory synchronization is needed. The implementation must account for object-list membership, timers, equipment effects, rarity counts, and concurrent characters on the same account.

## Reclass integration

Do not enable `reclass` as part of initial banking. When its transition is implemented, prepare the pending character state and automatic deposit together, then commit them at the same player-file boundary before changing the live character. A save failure must leave the original character and possessions intact; after a successful save, reconnect or restart must resume the pending transition.

Recommend refusing to start reclassing if the vault lacks capacity or an item cannot be stored, with a clear explanation. Define handling of carried versus worn items, nested contents, pets, temporary items, and any item that cannot be removed before implementing the transition. Money and items must not be credited twice on retries.

## Implementation sequence

1. **Complete:** Scope initial capacity, eligibility, and timer rules and obtain approval for command help.
2. **Complete:** Add character-owned bank storage and backward-compatible save/load, with round-trip tests for nested items and properties. Vaulted objects are kept out of character inventory and world updates; deposit and withdrawal rules are implemented in the next step.
3. **Implemented:** Add a banker interface and save-aware transactions for eggs, bricks, gold, silver, and vault items. Preserve existing balances and commands. Automated tests cover successful and failed transfers, limits, save/reload, and money changing. The owner has playtested the bank successfully; reclass integration and its end-to-end recovery tests remain.
4. **Implemented:** Reclassing prepares automatic deposits and the pending character together, with failure and retry tests. See [reclassing-plan.md](reclassing-plan.md) for details and deployment notes.

## Future enhancements

- **Clan vaults:** Consider shared vaults owned by a clan, separate from each character’s personal vault. Access, permissions, capacity, and persistence would need to be designed before implementation.
