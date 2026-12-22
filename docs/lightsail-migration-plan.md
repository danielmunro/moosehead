# Lightsail migration plan

## Goal

Move Moosehead from the home Kubernetes cluster to a single AWS Lightsail instance so home power or internet outages do not take the game offline. Finish and merge the character recreation work first; this plan does not authorize a deployment or cutover.

Keep the monthly cost at or close to **$7** if feasible. AWS currently lists the Linux 1 GB plan with public IPv4, 40 GB disk, and 2 TB transfer at $7/month; confirm the price and availability in the selected region before provisioning. S3 backups, requests, transfer overages, and optional snapshots can add cost, so $7 is a target for the total bill, not a guaranteed ceiling. Set an AWS budget alert and check actual charges. [Lightsail pricing](https://aws.amazon.com/lightsail/pricing/)

## Proposed setup

- One 1 GB Linux instance with a static IPv4 address. Use the instance's included disk for the persistent game data and Docker Compose for the game and proxy. Test memory and CPU under realistic load; use a larger instance only if necessary and discuss the added cost first.
- Reuse the published, release-tagged Moosehead image and the existing connection-preserving proxy. Confirm the image architecture matches the instance. Mount the game data and shared handoff directory persistently; keep the game listener private and expose the proxy for player connections.
- Configure the MUD port and firewall, DNS, restricted administration access, restart behavior, and monitoring. Decide whether to retain the existing public port or use 4000. Configure the existing Resend sender and API key without putting credentials in the image or repository.
- Use the existing S3 buckets for daily, weekly, and monthly backups: `mhs-mud-data-backup`, `mhs-mud-data-backup-weekly`, and `mhs-mud-data-backup-monthly`. Recreate the current schedules and retention after reviewing the existing CronJobs. Use narrowly scoped credentials and choose a supported credential delivery and rotation method for Lightsail; do not assume an EC2 instance profile is available.
- Keep Kubernetes and k3s off the instance: k3s recommends at least 2 GB for a server before the workload, which conflicts with the budget. [K3s requirements](https://docs.k3s.io/installation/requirements)

## Work before cutover

1. Inspect the current deployment, release image, proxy, backup schedules, data size, DNS, and available backups. Identify the current live data source and verify the selected backup is complete and restorable.
2. Prepare Compose configuration, persistent storage setup, and deployment/reload scripts. Adapt the current save-and-handoff protocol so game upgrades preserve player connections through the proxy. Define failure recovery, timeouts, rollback, and what happens to players in creation.
3. Prepare startup, shutdown, health monitoring, logs, and recovery procedures. The current game does not guarantee a clean player save on SIGTERM; use the established handoff or a separately verified save procedure before stopping it.
4. Recreate S3 backup automation and retention, add failure monitoring, and test restoring an archive to a separate location. Determine and document the consistency guarantees of a backup taken while the game is active. Lightsail snapshots are optional and billed separately; don't enable them by default under the budget target.
5. Provision and test the instance with an isolated copy of the data. Exercise logins, accounts and verification email, normal play, saves and restarts, copyover during deployment and reload, backups and restore, and memory and CPU usage. Do not expose this test as the authoritative live game or allow it to overwrite production data or backups.

## Cutover and recovery

- Plan a maintenance window. Stop new writes and shut down or otherwise fence the home game before the final copy. Take a fresh verified backup and restore it to Lightsail; never run both instances as active writers against divergent copies of player data.
- Confirm the target uses the intended release and latest data, starts normally, can send account email, and can complete a backup and restore. Point DNS or player instructions to the Lightsail endpoint only after these checks.
- Keep the home data untouched as a rollback source. If rolling back after Lightsail has accepted writes, stop the Lightsail game first and transfer the latest authoritative data back; starting the old home copy as-is would discard progress made on Lightsail.
- Document recovery from an instance failure, including restoring data to a replacement instance and reassigning the static IP. A single instance is not highly available, and either host or AWS-region failures can still cause downtime.

## Open choices

- AWS region and preferred public port / hostname.
- Backup frequency and retention if different from the current Kubernetes jobs, and acceptable cost above $7 if backup usage makes it unavoidable.
- The concrete credential delivery and rotation mechanism for S3 and Resend.
