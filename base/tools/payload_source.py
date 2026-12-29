#!/usr/bin/env python3
"""Write payloads.json, from which PS5 Payload Manager installs and updates the full menu.

Only releases with "(for players)" in their title count, so the base is never offered. Of these it takes the
highest version that is not a draft or a pre-release. The format:
https://github.com/itsPLK/ps5-payload-manager/blob/main/CUSTOM_REPOSITORIES.md

Usage: payload_source.py releases.json --repository owner/name --out payloads.json
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

TITLE = "(for players)"
DESCRIPTION = (
    "A complete menu for story mode: vehicles, weapons, teleports, weather, bodyguards and much more. "
    "Open it with R3 + D-pad Right. Single player only. Back up your save first."
)


def version_of(release: dict) -> tuple[int, ...] | None:
    found = re.search(r"v(\d+)\.(\d+)\.(\d+)", release["tag_name"])
    return tuple(int(number) for number in found.groups()) if found else None


def newest(releases: list[dict]) -> dict | None:
    """The release to offer, in the list that GitHub gives."""
    offered = [
        release
        for release in releases
        if TITLE in (release["name"] or "").lower()
        and not release["draft"]
        and not release["prerelease"]
        and version_of(release)
    ]
    return max(offered, key=version_of, default=None)


def source(release: dict, repository: str) -> dict:
    owner, name = repository.split("/")
    tag = release["tag_name"]
    files = [
        file
        for file in release["assets"]
        if file["name"].endswith(".elf") and not file["name"].endswith("-base.elf")
    ]
    if len(files) != 1:
        raise ValueError(f"{tag} has {len(files)} files that could be the menu, not 1")
    checksum = re.fullmatch(r"sha256:([0-9a-f]{64})", files[0].get("digest") or "")
    if not checksum:
        raise ValueError(f"GitHub gives no SHA-256 for {files[0]['name']}")
    payload = {
        "id": name.lower(),  # has to stay the same: favorites and autoload on the PS5 follow it
        "name": name,
        "filename": files[0]["name"],
        "url": files[0]["browser_download_url"],
        "version": "v" + ".".join(map(str, version_of(release))),
        "last_update": release["published_at"][:10],
        "description": DESCRIPTION,
        "category": "Game Menus",
        "checksum": checksum[1],
        "author": owner,
        "source": f"https://github.com/{repository}",
        "details_url": f"https://raw.githubusercontent.com/{repository}/{tag}/README.md",
    }
    return {"name": name, "payloads": [payload]}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("releases", type=Path)
    parser.add_argument("--repository", required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    release = newest(json.loads(args.releases.read_text(encoding="utf-8")))
    if not release:
        print(f'::warning::No release has "{TITLE}" in its title, so payloads.json stays as it is.')
        return
    try:
        result = source(release, args.repository)
    except ValueError as error:
        sys.exit(f"::error::{error}")
    args.out.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"{release['name']}: {result['payloads'][0]['filename']}")


if __name__ == "__main__":
    main()
