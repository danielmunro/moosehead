# Lightsail deployment

`moosehead-prod` is the production instance in `us-west-2a`, using the $7/month `micro_3_0` bundle. It retains the static IP `54.148.26.4` (the Lightsail static-IP resource is still named `moosehead-test-ip`). SSH is limited to the setup address; update the Lightsail firewall if that address changes. The private key on the setup machine is `~/.ssh/moosehead-lightsail`.

The game is publicly reachable at `mooseheadsled.net:4000` (or `54.148.26.4:4000`); the HTTP API is on port 4080. You can also connect through an SSH tunnel:

```sh
ssh -i ~/.ssh/moosehead-lightsail -L 14000:127.0.0.1:4000 ubuntu@54.148.26.4
```

The game was cut over from the home cluster on 2026-12-22 after the home game saved its connected players and stopped. The final transfer archive was verified by SHA-256. The home volume remains as a rollback copy, but it becomes stale as soon as Lightsail accepts new changes. A live-file backup is not necessarily a transactionally consistent snapshot.

## Operations

Application files live in `/srv/moosehead-test/app`, game data in `/srv/moosehead-test/data`, and protected mail and backup credentials in `/srv/moosehead-test/secrets`. The historical directory name is intentional; the instance has been renamed without replacing its data. `deploy/lightsail/.env` contains non-secret settings.

Deploy an existing release tag, or reload the same version from a machine with the SSH key:

```sh
./bin/deploy.sh v4.0
./bin/reload.sh
```

These commands connect to `ubuntu@54.148.26.4` using `~/.ssh/moosehead-lightsail` and execute the scripts installed on the host. Override these with `MHS_LIGHTSAIL_HOST`, `MHS_LIGHTSAIL_SSH_KEY`, and `MHS_LIGHTSAIL_APP_DIR` if needed. The commands do not copy updated deployment scripts to the host. When operating directly on the instance, run `deploy/lightsail/deploy.sh v4.0`, or source `deploy/lightsail/.env` before running `deploy/lightsail/reload.sh`.

Both scripts pause the proxy, wait for the game to save, replace the game container, and resume clients. The deployment script pulls the image before pausing and attempts to generate player change notes from public GitHub PRs. A pending note or failed note generation does not block deployment. If handoff or startup fails, the proxy may remain paused; inspect the game and retry. Restarting the proxy disconnects clients. Authenticated active-player copyover has been tested for both reload and same-version deployment.

The game reads the Resend key and sender (`accounts@mooseheadsled.net`) from the protected `mail.env` file through Compose. Signup has been checked through the email prompt; no email was sent in that check.

## Backups

Systemd timers invoke `backup.sh` daily, weekly, and monthly at the same UTC times and with the same retention periods as the home Kubernetes jobs. They use the existing three S3 buckets but separate `lightsail-prod-{daily,weekly,monthly}-` prefixes, with a dedicated IAM user restricted to Lightsail prefixes. The first production daily backup was uploaded after cutover. The home Kubernetes backup schedules are suspended.

Check the schedules and last run:

```sh
systemctl list-timers 'moosehead-backup*'
systemctl status moosehead-backup@daily.service
journalctl -u moosehead-backup@daily.service
```

Backups read live files and do not guarantee an application-consistent snapshot across multiple files. No failure alerts are configured. The production prefix does not delete or rotate Kubernetes backups.

## Recovery and rollback

The home game and proxy are scaled to zero and its backup CronJobs are suspended. The original home volume, the final transfer archive at `/srv/moosehead-test/cutover.tar.gz`, and the former Lightsail test data at `/srv/moosehead-test/data-test-before-cutover` have been retained. The transfer archive and home volume reflect the cutover instant only.

To roll back after Lightsail has accepted changes, first stop new connections, save players, stop Lightsail writes, and transfer the latest authoritative Lightsail data back to the home volume before restarting the home game and switching DNS. Starting the old home volume as-is would discard progress since cutover. Test a full restore before relying on this procedure.

The startup logs report the same bad-room and bad-object warnings present on the home game before migration. A real new-version deployment with player change notes has not been tested end to end.

## Mercenary content

The mercenary feature requires game-data updates as well as the new image. Before deploying the feature, back up the current files and run `bin/update-mercenary-area.py` on both `data/area/newthalos.are` and `data/olc/olcarea/newthalos.are`, and `bin/update-mercenary-help.py` on both `data/area/new_helps.are` and `data/olc/olcarea/new_helps.are`. The scripts check their input and atomically replace each file. The repository scripts must first be copied to the host; deploying the image does not copy game data or these scripts. Deploy the corresponding image after applying the updates so the next game boot loads the clerk and role prototypes.

## Website

The public website runs as a separate Compose project, so it can be updated without restarting the game. See [the website deployment guide](../website/README.md).

Before deploying the birthsign feature, back up both the game and OLC help files and run `bin/update-birthsign-help.py` on `data/area/new_helps.are` and `data/olc/olcarea/new_helps.are`. Copy the script to the host first; deploying the image does not update game data. Restart or reload the game to load the new help entry.

### Armor refitting

Before deploying refitting, back up the game and OLC Midgaard area and help files. Run `bin/update-refit-area.py` on both `data/area/midgaard.are` and `data/olc/olcarea/midgaard.are`, and `bin/update-refit-help.py` on both corresponding `new_helps.are` files. Copy the scripts to the host first; deploying the image does not update game data. Deploy the image and reload the game to load the updated area and help.

### Shard banking

Back up the game and OLC copies of `new_helps.are` and `midgaard.are`. Run `bin/update-banking-help.py` on each help file and `bin/update-shard-bank-area.py` on each area file; the scripts preserve unrelated text, including the different game and OLC bank signs. Copy the scripts to the host first; deploying the image does not update game data. Deploy the image, then reload the game for the updated sign and help. Compare the game and OLC copies before using `syncarea` or `synchelps`, which replace whole files.
