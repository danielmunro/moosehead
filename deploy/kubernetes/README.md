# Kubernetes test deployment

These manifests create a single-instance Moosehead deployment in a separate
`moosehead` namespace. The game is exposed on node port 31748 and the HTTP API on node port 31749. The deployment starts at zero replicas so an empty volume cannot boot.
The existing application image expects the full game data tree at
`/mud/moosehead/data` and requires the build version, MUD port, and HTTP port
as positional arguments.

The claim uses the cluster's `local-path` storage class. This is node-local,
not replicated, and `ReadWriteOnce` does not guarantee a single pod writer.
Use one replica and the `Recreate` strategy. Back up data independently. The
2 GiB claim is an initial request; verify capacity for the restored backup and
future growth. Local-path provisioning may not enforce that requested size.

## Initial setup

1. Restore the chosen backup to a local directory containing `area/area.act`,
   `area/new_helps.are`, and `player/`. Inspect the backup before copying it.
   The production backup location and archive layout depend on the existing
   backup configuration, which is not stored in this repository.
2. Apply `deploy/kubernetes/namespace.yaml`, then apply `deploy/kubernetes/storage.yaml` and
   `deploy/kubernetes/mud.yaml` in the `moosehead` namespace.
3. Run `deploy/kubernetes/seed-data.sh /path/to/restored-data`. It copies the complete data
   tree, refuses to overwrite a nonempty claim, and requires the game to be
   scaled down. A failed copy can leave a partially populated claim; inspect
   it before deciding how to recover.
4. Run `deploy/kubernetes/bootstrap-proxy.sh IMAGE_TAG` to install the proxy, set the image, and start the game. The first installation restarts the game and disconnects existing clients; ask players to save and log out first. Once installed, use `bin/deploy.sh --kubernetes IMAGE_TAG` for coordinated updates. The
   Before tagging a release, verify that CI passed for the commit being tagged. CD builds and publishes an image when a Git tag is pushed, using the Git tag as the image tag; it does not wait for CI. Never move a published release tag or overwrite its image; use a new version for fixes. Use a Docker-compatible tag such as `v0.1.0` (letters, digits, underscores, periods, and hyphens; no slash).
   Full SHA tags are also shown in-game as their first seven characters, and
   non-SHA tags are shown unchanged. The default image tag in the manifest is
   the commit available when these files were prepared. The image registry may require an image pull secret if
   the package is private.
5. Check the pod logs and use `kubectl -n moosehead port-forward svc/moosehead
   4000:4000` for an isolated playtest. The HTTP API is available internally on
   port 4080. To connect through the network, use a cluster node address and
   port 31748 for the game or 31749 for HTTP. External access may also require
   router or firewall configuration.

For another namespace, pass it as the first argument to either script. Apply
that namespace separately before applying the namespaced manifests.

The listener-based startup and readiness probes check the HTTP socket, which
opens after area loading. They do not verify that the main game loop is
progressing. No liveness probe is configured. Moosehead does not yet perform a
clean save in response to Kubernetes SIGTERM; do not treat this test setup as a
production cutover until graceful shutdown and backup/restore have been tested.

## Help files

The game reads `data/area/new_helps.are`; the OLC build reads
`data/olc/olcarea/new_helps.are`. Update the appropriate files when changing
help, including both local and production data when applicable. The old
`help.are` files are archived as `help.are.legacy` and are not in the area
lists; editing them will not change in-game help.

The immortal `synchelps` command replaces the entire live help file with the
OLC copy and reloads it. Compare the files before syncing so unrelated live
updates are not overwritten. File edits otherwise take effect on game reload.

## Connection-preserving game updates

The game service on node port 31748 targets a separate, single-replica proxy.
The proxy connects directly to the game through the headless
`moosehead-upstream` service and shares the data volume. The PVC's node
constraints keep both pods on the storage node. Player addresses are passed to
the game through private files on that volume so existing site rules continue
to use the address the proxy sees.

Build and publish an image containing the handoff code before the one-time
`deploy/kubernetes/bootstrap-proxy.sh IMAGE_TAG` step. The bootstrap installs the proxy
ConfigMap and Deployment, switches the game image, and directs the node port to
the proxy. This first restart does **not** preserve existing connections or save
players on their behalf. Ask everyone to save and log out first. Both scripts
accept an optional namespace before the image, defaulting to `moosehead`.

To reload the running game and its area data without changing the image, run
`bin/reload.sh --kubernetes [NAMESPACE]` (the namespace defaults to `moosehead`). It uses the
same player-preserving handoff as deployment and does not create a release note.

For later updates, `bin/deploy.sh --kubernetes IMAGE_TAG` pauses input at the proxy, asks the
game to save players, waits for the game to freeze, replaces the game pod, and
restores sessions after the replacement is ready. The game world boots normally:
combat and other in-memory world state reset; ordinary pits are emptied, while
persistent clan containers are saved. Players in character creation or
at login return to the login screen. Text typed during the pause and unsaved
editor or note drafts may be discarded.
If an individual session cannot be restored, that player is returned to login
when possible.

If a save fails, the script cancels the update and resumes the current game. If
the game does not finish preparing or the rollout fails, the proxy remains
paused to protect the saved state. The preparation timeout defaults to 300
seconds and can be changed with `MHS_HANDOFF_TIMEOUT`. Inspect the game and proxy logs. Once the
problem is resolved, rerun `bin/deploy.sh --kubernetes` with a working handoff-capable image;
the script resumes the pending handoff. Reconnect tokens expire after 15 minutes,
after which affected players must log in again. If preparation failed before the
game froze, `kubectl -n moosehead exec deployment/moosehead-proxy -- python
/app/proxy.py cancel` can resume normal operation; do not cancel after a
successful snapshot, because the old game is frozen. Deployments take an
exclusive lock on the data volume; if a deploy process is forcibly killed,
verify no deployment is running before removing `/data/handoff/deploy.lock`
from the proxy pod.

A restart or failure of the proxy pod itself disconnects players. Updating the
proxy ConfigMap does not change the running Python process; a proxy rollout must
be planned as a disconnecting maintenance event. Direct connections to the game
service bypass the proxy and cannot be preserved. The game and proxy must be the
only writers of the private `handoff` directory on the data volume. Avoid manual
rollouts or `kubectl set image` for the game: they bypass the save and handoff.

## Deployment change notes

For `v`-tagged images, `bin/deploy.sh --kubernetes` uses the GitHub CLI (`gh`) to compare
commits from the last note-delivery baseline through the target tag. It collects
`# Change note` sections from associated PRs merged into `main`, including PRs
from intermediate releases, in commit order. The GitHub CLI needs access to the
repository and the GitHub API. PR descriptions are read at deployment time, so
later edits can change the text included in a future deployment.

Preview a note with `python3 bin/release-changes.py PREVIOUS_REF RELEASE_TAG`.
The first output line identifies the target release for the game. An empty
result means there are no player changes; missing GitHub data, unrelated
history, malformed sections, and oversized notes are errors, not empty results.
A failed lookup retains the note baseline for a later deployment.

The note baseline is stored in
`/data/handoff/deployed-version`; a successful tagged rollout also records the
deployed tag separately in `deployed-release`. If no baseline is stored, the
running game's `BUILD_VERSION` is used when it is a SHA or release tag; if
neither is available, the deployment establishes a baseline without a historical
note. Rollbacks do not move the note-delivery baseline backward, so a subsequent
roll-forward does not repeat previously delivered notes.

Tagged release notes require a game image that advertises release-note import
support. Older images still deploy, but a note is not staged and the baseline
is retained. Arbitrary non-release image tags clear the legacy baseline. A
pending note does not block a deployment; the script leaves it and the note
baseline untouched and warns that a new note was not staged.

A note is staged only after the new game is ready. The game writes it to the
change-note file atomically and imports it into its in-memory list; retries of
the same staged note do not duplicate it. A pending note is imported only by its
matching game version, so a rollback may leave it pending until that version is
running again. Check the game logs and the files in `/data/handoff` before
resolving a stuck note. The handoff directory is shared with the proxy and should remain
private to these services.

## S3 backups

`backup.yaml` defines daily, weekly, and monthly CronJobs that archive the
`moosehead-data` claim to S3 with the same backup image as the local Docker
volume script. They run at 01:00 UTC daily, 02:00 UTC on Monday, and 03:00 UTC
on the first of each month, respectively. Retention is 7, 31, and 365 days.
Each job has a five-minute start window and a 55-minute deadline to keep the
regularly scheduled jobs from overlapping.

The daily, weekly, and monthly jobs target `mhs-mud-data-backup`,
`mhs-mud-data-backup-weekly`, and `mhs-mud-data-backup-monthly`, respectively.
Create a Kubernetes Secret named `moosehead-backup-s3` containing S3
authentication settings with access to these buckets. For example, using a local
environment file that is not checked into Git:

```sh
kubectl -n moosehead create secret generic moosehead-backup-s3 --from-env-file=/path/to/s3-credentials.env
kubectl -n moosehead apply -f deploy/kubernetes/backup.yaml
```

The environment file can contain `AWS_ACCESS_KEY_ID` and
`AWS_SECRET_ACCESS_KEY` if static credentials are required, or the backup
image's supported IAM settings. Limit access to the intended buckets and
protect the Kubernetes Secret. The policy in `backup-iam-policy.json` scopes
access to the new archive prefixes in the three buckets. Check `kubectl -n moosehead get cronjobs,jobs`
and job logs for success. A one-off test can be started with
`kubectl -n moosehead create job --from=cronjob/moosehead-backup-daily moosehead-backup-test`.

Archives use distinct `k8s-moosehead-{daily,weekly,monthly}-` prefixes, and
pruning is restricted to each tier's prefix; existing backup objects are left
alone. Each job reads the volume while the game is running. This matches the
old volume backup approach but is not a point-in-time snapshot: files modified
during the archive may be inconsistent. Extract an archive into a temporary
directory and pass its `backup/data` directory to `deploy/kubernetes/seed-data.sh` when
restoring into an empty, stopped deployment. Verify a restore before relying on
the backups.
