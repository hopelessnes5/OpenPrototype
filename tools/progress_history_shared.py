"""Export daily, first-parent registry snapshots without mixing project metrics."""

from __future__ import annotations

import argparse
from collections import Counter
from datetime import datetime, timezone
import json
from pathlib import Path
import subprocess


WORKSPACE = Path(__file__).resolve().parents[1]
# Frozen published series from OpenPrototype/tools/progress_history.py (page).
# Evidence addresses were intersected with a later register, not the daily register.
ARCHIVE = (
    ("2026-12-11", "a08dff26a0", 7, 43, 1),
    ("2026-12-12", "076e7a510a", 18, 53, 6),
    ("2026-12-13", "a155a750f5", 22, 56, 7),
    ("2026-12-17", "8935138063", 36, 70, 7),
    ("2026-12-18", "de6773048a", 37, 70, 7),
)
PROFILES = {
    "hyperlinked": {
        "registry": "docs/progress/functions.json",
        "identity": "address",
        "state": "status",
        "states": ("cplusplus", "native", "mixed", "unverified"),
        "done": ("cplusplus",),
        "metric": "redirected_to_cpp",
    },
    "openprototype": {
        "registry": "docs/progress/functions.json",
        "identity": "address",
        "state": "status",
        "states": ("model", "covered", "planned"),
        "done": ("model",),
        "metric": "cpp_model",
    },
    "bfv": {
        "registry": "metadata/registry.json",
        "identity": "id",
        "state": "state",
        "states": ("discovered", "analyzed", "implemented", "behavior_verified"),
        "done": ("implemented", "behavior_verified"),
        "metric": "client_implemented",
    },
}


def git(repo: Path, *args: str, check: bool = True) -> subprocess.CompletedProcess:
    return subprocess.run(
        ["git", "-C", str(repo), *args], check=check,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    )


def identity_key(identity: str, project: str):
    if not isinstance(identity, str) or not identity.strip():
        raise ValueError(f"Invalid key: {identity!r}")
    if project == "bfv":
        return identity
    parts = identity.split("..") if project == "openprototype" else [identity]
    key = tuple(int(part, 16) for part in parts)
    if len(key) > 2 or key[-1] < key[0]:
        raise ValueError(f"Invalid address range: {identity}")
    return key


def collect(repo: Path, ref: str, profile: dict) -> list[dict]:
    project = next(name for name, spec in PROFILES.items() if spec == profile)
    if ref.startswith("-"):
        raise ValueError("Expected a Git revision")
    log = git(repo, "log", "--first-parent", "--format=%H %ct", ref, "--")
    days = {}
    for line in log.stdout.decode("ascii").splitlines():
        commit, timestamp = line.split()
        day = datetime.fromtimestamp(int(timestamp), timezone.utc).date().isoformat()
        days.setdefault(day, commit)

    points = []
    for day, commit in sorted(days.items()):
        tree = git(repo, "ls-tree", "--name-only", commit, "--", profile["registry"])
        if not tree.stdout:
            continue
        blob = git(repo, "show", f"{commit}:{profile['registry']}")
        data = json.loads(blob.stdout.decode("utf-8-sig"))
        if data.get("schema_version") != 1 or not isinstance(data.get("functions"), list):
            raise ValueError(f"Invalid registry at {commit}")
        counts = Counter()
        seen = set()
        for entry in data["functions"]:
            identity, state = entry[profile["identity"]], entry[profile["state"]]
            key = identity_key(identity, project)
            if key in seen or state not in profile["states"]:
                raise ValueError(f"Duplicate identity or unknown state at {commit}: {identity}")
            seen.add(key)
            counts[state] += 1
        total = len(seen)
        done = sum(counts[state] for state in profile["done"])
        points.append({
            "date": day, "commit": commit, "total": total, "done": done,
            "counts": {state: counts[state] for state in profile["states"]},
        })
    return points


def history(repo: Path, project: str, ref: str = "HEAD") -> dict:
    profile = PROFILES[project]
    points = collect(repo, ref, profile)
    if not points:
        raise ValueError(f"No committed registry snapshots found for {project}")
    result = {
        "schema_version": 1, "project": project, "metric": profile["metric"],
        "registry": profile["registry"], "sampling": "last_first_parent_commit_per_utc_day",
        "done_states": list(profile["done"]), "points": points,
    }
    if project == "openprototype":
        result["archive"] = {
            "metric": "legacy_evidence_intersection",
            "points": [dict(date=d, commit=c, done=n, total=t, covered=k)
                       for d, c, n, t, k in ARCHIVE],
        }
    return result


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", required=True, choices=PROFILES)
    parser.add_argument("--repo", required=True, type=Path)
    parser.add_argument("--ref", default="HEAD")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    if not output.is_relative_to(WORKSPACE) or output.suffix.lower() != ".json":
        parser.error("choose a JSON output inside this repository")
    for spec in PROFILES.values():
        registry = WORKSPACE / spec["registry"]
        if output == registry.resolve() or (registry.exists() and output.exists() and output.samefile(registry)):
            parser.error("cannot overwrite a registry")
    result = history(args.repo.resolve(), args.project, args.ref)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
