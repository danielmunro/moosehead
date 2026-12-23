# Porting candidates from Moosehead modernization

This is a prioritized shortlist of ideas and fixes to investigate from
[Berman510/moosehead-modernization](https://github.com/Berman510/moosehead-modernization).
It compares that repository's `modernization` branch at `9a02fc11` with our
`lightsail` branch at `be8befe0`. The projects have diverged; a candidate below
is not a claim that the upstream implementation can be applied unchanged.
Recheck both branches before starting work.

## Highest priority

### 1. Wall of fire: crashes and item duplication

Upstream identified cases where wall-of-fire damage extracts an NPC while its
caller still uses it, and where a player quitting in a wall can die after being
saved, potentially duplicating items. Our `char_from_room` and movement paths
still deal wall damage and merit a focused review.

Upstream's fix preserves lethal damage to players but makes an NPC survive a
potentially lethal departure burn to avoid freeing it during the operation.
Do not copy that gameplay tradeoff blindly: reproduce the relevant bugs, test
their impact, and decide whether lethal NPC behavior can be preserved safely.

- Upstream: [wall-of-fire analysis and tests](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/docs/GAMEPLAY_CHANGES.md#wall-of-fire-f26-class-a-redesigned)
- Here: [`char_from_room`](../src/handler.c), [`move_char`](../src/act_move.c)

### 2. Graceful shutdown and save-failure reporting

Upstream has a shared shutdown path that saves characters, records whether
persistence succeeded, and distinguishes a clean stop from an incomplete one.
Our server currently uses default `SIGTERM` handling, and the `save` command
reports saving without checking its result. This matters for Lightsail restarts
and unexpected shutdowns.

Integrate with our connection-preserving copyover proxy and the account, vault,
reclass, and recreation flows. Define what happens on a failed or interrupted
save before relying on a shutdown result for deployment or backup decisions.

- Upstream: [persistence analysis](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/docs/PERSISTENCE.md)
- Here: [`comm.c`](../src/comm.c), [`do_save`](../src/act_comm.c), [`handoff.c`](../src/handoff.c)

### 3. Durability and failure-injection tests

Our player saves already write a temporary file and rename it, and several
newer operations check the save result. Upstream also distinguishes failure
before replacement from a directory-sync failure after replacement, and tests
write, rename, and synchronization failures.

Assess the durability guarantees we want, including multi-file account and clan
operations. Measure `fsync` and save latency on Lightsail before adopting an
approach: upstream measured material synchronous-write latency on slow storage.

- Upstream: [persistence analysis](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/docs/PERSISTENCE.md), [save-failure integration tests](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/tests/integration/test_save_failures.py)
- Here: [`commit_player_save`](../src/save.c), [`recreate_journal.c`](../src/recreate_journal.c)

## Strong candidates

### 4. End-to-end and load testing

Upstream runs disposable servers with synthetic players and tests actual client
connections, gameplay, persistence, and recovery. Its load generator mixes
movement, combat, spells, inventory, communication, saves, and reconnects,
while recording client latency and host resource use.

Adapt the approach to our accounts, character creation, copyover, and Lightsail
setup rather than assuming upstream's login and deployment flows match ours. Use
it to evaluate memory, CPU credits, and responsiveness under representative load.

- Upstream: [test/build guide](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/docs/BUILD.md), [load-testing methodology](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/docs/aws/LOAD_TESTING.md)

### 5. Game-server metrics

Upstream has an optional Prometheus exporter for game-loop duration and
overruns, connection counts, combat, spell casts, resets, save latency and
failures, and memory. Start with a small useful set: pulse latency and overruns,
players online, save duration and failures, and memory. Consider additional
gameplay counters later.

The upstream exporter is integrated into the game loop; inspect its I/O and
failure behavior before adapting it to our HTTP and copyover architecture.

- Upstream: [metrics documentation](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/docs/METRICS.md)

### 6. Backup restore verification

Our deployment already backs up to S3. Upstream adds tooling that restores a
backup into an isolated runtime and verifies it, and distinguishes backup
consistency based on how the game was stopped or saved. Adapt the restore drill
and consistency concepts to our existing backups; do not replace them merely
to match upstream.

- Upstream: [operations documentation](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/docs/OPERATIONS.md), [backup integration tests](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/tests/integration/test_backup.py)

## Gameplay fixes to review individually

Upstream documents the historical behavior, fixes, and tests in its
[gameplay review](https://github.com/Berman510/moosehead-modernization/blob/9a02fc11b8459237c8892da7995c9046cf2403c3/docs/GAMEPLAY_CHANGES.md).
Reproduce each against our current code and confirm intended gameplay before
porting it:

- **Venom of Vhan:** stray semicolons may cause the NPC damage multiplier to
  apply to players too. The upstream correction changes player-facing damage.
- **Banish deity gift:** an operator-precedence error may make a chance check
  effectively unconditional. Confirm intended chances before changing balance.
- **Deity trial and favored-weapon attacks:** conditions intended to exclude
  backstab and knight charge may always be true.
- **Draw life and corpse money:** verify whether coins are handled correctly
  when items are moved from a corpse.

Some upstream fixes are already in our fork, including the hide calculation
and animate-dead default target. Compare behavior and tests individually rather
than porting the entire list.

## Lower priority

- **Persistent Double XP:** our `doublexp` command already exists; upstream
  additionally preserves event state across restarts.
- **Browser admin console:** potentially useful, but our current operating
  footprint may not justify another service yet.
- **EC2 infrastructure and self-hosted CI runners:** upstream's work is useful
  reference material, but its architecture is more involved than our current
  Lightsail plan.

## Suggested order

1. Investigate wall of fire with a regression test.
2. Design graceful shutdown and accurate save-failure reporting around copyover.
3. Add backup restore verification and failure-injection coverage.
4. Add a minimal set of game metrics and exercise Lightsail with synthetic players.
5. Review the gameplay fixes one at a time, with player-facing decisions where needed.
