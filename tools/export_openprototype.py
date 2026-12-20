"""Copy beside the shared tools as tools/export_openprototype.py."""

from pathlib import Path

from progress_portal import export_repo
import progress_map_shared

if __name__ == "__main__":
    repo = Path(__file__).resolve().parents[1]
    export_repo(repo, "openprototype", repo / "docs/progress-export", progress_map_shared)
