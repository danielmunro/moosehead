#!/usr/bin/env python3
"""Generate a deployment note from merged PRs between two GitHub refs."""

import json
import re
import subprocess
import sys
from urllib.parse import quote

from release_manifest import make_manifest

REPO = "danielmunro/moosehead"
MAX_TEXT_BYTES = 3500


class Rollback(Exception):
    """A rollback must not move the note-delivery baseline backward."""


def github_pages(endpoint):
    result = subprocess.run(["gh", "api", "--paginate", "--slurp", endpoint],
                            check=True, capture_output=True, text=True)
    return json.loads(result.stdout)


def generate(previous, target, pages=github_pages):
    if not re.fullmatch(r"v[A-Za-z0-9_.-]{0,127}", target):
        raise ValueError("Invalid release tag")
    base = quote(previous, safe="")
    head = quote(target, safe="")
    comparison = pages(f"repos/{REPO}/compare/{base}...{head}?per_page=100")
    if not comparison:
        raise ValueError("Missing comparison data")
    status = comparison[0]["status"]
    if status == "identical":
        return ""
    if status == "behind":
        raise Rollback()
    if status != "ahead":
        raise ValueError("Release and previous baseline have diverged")
    commits = [item["sha"] for page in comparison for item in page["commits"]]
    if len(commits) != comparison[0]["total_commits"]:
        raise ValueError("GitHub comparison did not return every commit")
    commit_set = set(commits)
    requests = []
    seen = set()
    for commit in commits:
        for page in pages(f"repos/{REPO}/commits/{commit}/pulls?per_page=100"):
            for pr in page:
                if (pr.get("merged_at") and pr.get("base", {}).get("ref") == "main"
                        and pr.get("merge_commit_sha") in commit_set
                        and pr["number"] not in seen):
                    seen.add(pr["number"])
                    requests.append(pr)
    position = {sha: index for index, sha in enumerate(commits)}
    requests.sort(key=lambda pr: position[pr["merge_commit_sha"]])
    entries = make_manifest(target, commits[-1], previous, requests)["changes"]
    if not entries:
        return ""
    text = "\n".join("- " + item["player"].replace("~", "-") for item in entries) + "\n"
    if len(text.encode("utf-8")) > MAX_TEXT_BYTES or len(text.encode("utf-8")) + text.count("\n") >= 4608:
        raise ValueError("Release change notes exceed the in-game note size limit")
    return target + "\n" + text


def main():
    if len(sys.argv) != 3:
        print("Usage: release-changes.py PREVIOUS_REF RELEASE_TAG", file=sys.stderr)
        return 2
    try:
        sys.stdout.write(generate(sys.argv[1], sys.argv[2]))
    except Rollback:
        return 3
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError, json.JSONDecodeError) as exc:
        print(f"Could not prepare release changes: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
