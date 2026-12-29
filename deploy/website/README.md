# Moosehead website

The website serves both `mooseheadsled.net` and the existing `ruinsofmidgaard.com` address. This is a separate Compose project from the game. Caddy serves the static files and terminates HTTPS; the small status service polls only the game's `/build` endpoint and caches the result for 30 seconds. Neither service restarts the game. The status response reports reachability and the build version, not individual players.

Build the pages after editing `bin/build-website.py`:

```sh
# Optionally refresh the race and class snapshots from a running game API.
python3 bin/update-website-reference.py --api http://127.0.0.1:4080
python3 bin/build-website.py
python3 -m unittest discover -s test -p 'test_website.py'
```

Deploy from a checkout with access to the instance:

```sh
./bin/deploy-website.sh
```

The script copies the static files and website deployment files to a separate directory on the Lightsail host, then recreates only the website's Compose services. Override `MHS_LIGHTSAIL_HOST`, `MHS_LIGHTSAIL_SSH_KEY`, or `MHS_WEBSITE_DIR` when needed. The domain must point at the instance, and the Lightsail firewall must allow inbound TCP 80 and 443. Caddy stores certificates in Docker volumes. The status container has no public port.

The game and website have separate Compose projects and independent lifecycles. Website deployments do not restart the game.

The race and class reference is a snapshot of the game API and in-game help, rendered into static HTML so readers can use it when the game is offline. Refresh it deliberately when game data changes; website visits do not query those game endpoints. The equipment link is maintained in `bin/build-website.py`.

The area reference is generated from a copied world using the game's own `directions` command, starting at the Temple of Mojo. The exporter uses a level 51 human warrior with no equipment or special travel effects, so routes and warnings may differ from those for an individual character. Recommended levels come from area-file credits; missing or non-level labels are shown as unspecified. Some areas have no known walking route. The snapshot does not update automatically as the world or door states change.

To refresh, provide a local copy of the game data directory (at least `area`, `clan`, and `newareas`) and run:

```sh
./bin/export-website-directions.sh /path/to/copied-game-data
python3 bin/build-website.py
```

The export script creates another temporary copy, builds an isolated Docker image, and runs without a network or player/account files. Set `MHS_EXPORT_IMAGE` to an existing compatible build image to skip the image build. It does not connect to or restart the running game. Review the resulting snapshot before deploying.

Verified alternatives for areas without generated walking routes are maintained separately in `website/data/area-alternatives.json`. They are used only when the export has no walking route, so refreshing the snapshot preserves them and automatically favors a newly available walking route. Review these directions when the world changes.

Additional area-specific guidance is maintained in `website/data/area-notes.json` and remains in place when area data is refreshed.

Clan halls that the unassociated export character cannot see are listed in `website/data/area-extras.json`; refreshes add them when the game export omits them.
