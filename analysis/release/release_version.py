#!/usr/bin/env python3
"""The release's version file, and whether the packs changed since the latest release
(ROADMAP 4.52). The release workflow's last job runs it on the packs its jobs made:

    python analysis/release/release_version.py <packs folder> <previous version file> <out>

<packs folder> holds each pack's <pack>.version.json, which build.py writes beside the pack:
its commit, its fingerprint, the layout of the store it reads, its SHA-256 and its size.
<previous version file> is the latest release's db-viewer-version.json, or a path where there
is no file, for a latest release that has none. <out> is written: the release's
db-viewer-version.json, which every release of the database viewer has beside its packs, and
which the viewer reads to look for a newer release (analysis/viewer_update.py):

    {"commit": ..., "tag": "db-viewer-<commit>", "made": ...,
     "packs": {"windows": {"name", "sha256", "bytes", "fingerprint", "layout"}, "linux": {...}}}

The first line printed is "changed" or "unchanged". The packs are unchanged when the previous
file has a pack for each system with the same fingerprint: the same files, byte for byte, but
for the packages' install records, which the fingerprint leaves out (build.py says why). The
workflow then publishes no release (the maintainer, 2026-12-14). The lines after it say which packs
changed, for the release's notes."""
import json
import sys
from pathlib import Path

SYSTEMS = ("windows", "linux")
KEPT = ("name", "sha256", "bytes", "fingerprint", "layout")  # what the version file says of each pack


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__.split("\n\n")[1])
    packs, previous_path, out = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
    found = {}
    for system in SYSTEMS:
        files = list(packs.glob(f"db-viewer-{system}.*.version.json"))
        if len(files) != 1:
            raise SystemExit(f"{packs} has {len(files)} version files of a pack for {system}, where one is needed")
        found[system] = json.loads(files[0].read_text(encoding="utf-8"))
    commits = {version["commit"] for version in found.values()}
    if len(commits) != 1:
        raise SystemExit(f"the packs are of different commits: {sorted(commits)}")
    commit = commits.pop()
    version = {
        "commit": commit,
        "tag": f"db-viewer-{commit}",
        "made": max(pack["made"] for pack in found.values()),
        "packs": {system: {"name": pack["pack"], **{key: pack[key] for key in KEPT if key != "name"}}
                  for system, pack in found.items()},
    }
    out.write_text(json.dumps(version, indent=1) + "\n", encoding="utf-8", newline="\n")
    previous = None
    if previous_path.is_file():
        try:
            previous = json.loads(previous_path.read_text(encoding="utf-8"))
        except ValueError:
            previous = None  # not a version file: a release, then, as for one without
    before = (previous or {}).get("packs", {})
    changed = [system for system in SYSTEMS if before.get(system, {}).get("fingerprint") != version["packs"][system]["fingerprint"]]
    print("changed" if changed else "unchanged")
    if previous is None:
        print("The latest release has no version file, so this one is published.")
        return
    for system in SYSTEMS:
        pack = version["packs"][system]
        if system not in changed:
            print(f"{pack['name']}: unchanged since {previous.get('tag')}.")
            continue
        layout = before.get(system, {}).get("layout")
        moved = f" It reads the store's layout {pack['layout']}, where the previous release read {layout}." \
            if layout is not None and layout != pack["layout"] else ""
        print(f"{pack['name']}: changed since {previous.get('tag')}.{moved}")


if __name__ == "__main__":
    sys.exit(main())
