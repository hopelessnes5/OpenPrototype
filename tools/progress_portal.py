"""Publish a self-contained progress directory from local repos or exported data."""

import argparse
from html import escape
import json
from pathlib import Path
from tempfile import NamedTemporaryFile

from progress_history_page import LABELS, page
from progress_history_shared import PROFILES, WORKSPACE, history

MARKER = "progress-portal-v1.txt"
SIGNATURE = "progress-portal-v1"


def publish(root, key, data, svg):
    root = root.resolve()
    if root == WORKSPACE or not root.is_relative_to(WORKSPACE):
        raise ValueError("Choose a progress subdirectory inside this repository")
    marker = root / MARKER
    if root.exists() and (not marker.is_file() or marker.resolve() != marker
                          or marker.read_text(encoding="utf-8").strip() != SIGNATURE):
        raise ValueError(f"Existing directory is not a managed progress portal: {root}")
    if data["project"] != key:
        raise ValueError(f"Wrong project for {key}")
    navigation = ('<nav><a href="../index.html">← Все проекты</a>'
                  '<a href="map.svg">Карта функций</a><a href="history.json">JSON</a></nav>')
    html = page(data, navigation)
    encoded = json.dumps(data, ensure_ascii=False, indent=2) + "\n"
    # Render the whole catalogue and validate every destination before writing.
    outputs = {key + "/history.json": encoded, key + "/history.html": html,
               key + "/map.svg": svg, "index.html": index(root, key, data)}
    for relative in outputs:
        target = root / relative
        if (target.resolve() != target or target.is_symlink()
                or (target.exists() and (not target.is_file() or target.stat().st_nlink > 1))):
            raise ValueError(f"Unsafe destination: {target}")
    if not root.exists():
        root.mkdir(parents=True)
        marker.write_text(SIGNATURE + "\n", encoding="utf-8")
    (root / key).mkdir(exist_ok=True)
    staged = {}
    try:
        for relative, content in outputs.items():
            target = root / relative
            with NamedTemporaryFile(dir=target.parent, delete=False) as stream:
                staged[target] = Path(stream.name)
                stream.write(content.encode("utf-8"))
        for target, temp in staged.items():
            temp.replace(target)
    finally:
        for temp in staged.values():
            temp.unlink(missing_ok=True)


def index(root, incoming_key, incoming):
    cards = []
    for key, (title, label) in LABELS.items():
        path = root / key / "history.json"
        if key == incoming_key:
            data = incoming
        else:
            if not path.exists():
                continue
            if path.resolve() != path:
                raise ValueError(f"Unexpected linked history: {path}")
            data = json.loads(path.read_text(encoding="utf-8"))
            if data["project"] != key:
                raise ValueError(f"Wrong project in {path}")
            page(data)
        point = data["points"][-1]
        date = escape(point["date"])
        n, total = point["done"], point["total"]
        pct = f"{100*n/total:.1f}%".replace(".", ",") if total else "—"
        snapshot = data.get("map_snapshot")
        current = ""
        if snapshot:
            m, size = int(snapshot["done"]), int(snapshot["total"])
            share = f"{100*m/size:.1f}%".replace(".", ",") if size else "—"
            current = f'<div>Карта рабочего дерева · <strong>{share}</strong> · {m} / {size}</div>'
        cards.append(f"""<article><h2>{title}</h2><p>{label}</p>
{current}<div>Git · {date} UTC · {pct} · {int(n)} / {int(total)}</div>
<nav><a href="{key}/history.html">История</a><a href="{key}/map.svg">Карта</a>
<a href="{key}/history.json">JSON</a></nav>
<a href="{key}/map.svg"><img src="{key}/map.svg" alt="Карта функций {title}"></a></article>""")
    return f"""<!doctype html>
<html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>История реконструкции</title><style>
body{{background:#0d1117;color:#e6edf3;font:16px/1.5 system-ui;max-width:1000px;margin:2rem auto;padding:0 1rem}}
article{{border-top:1px solid #30363d;margin-top:2rem}}h2{{margin-bottom:0}}p{{color:#b1bac4}}
strong{{color:#56d364;font-size:1.75rem}}nav{{display:flex;gap:1.5rem;margin:1rem 0}}
a{{color:#79c0ff}}img{{display:block;width:100%;max-height:360px;object-fit:contain;object-position:top left}}
</style><h1>История реконструкции</h1>
<p>Карты отражают рабочие реестры на момент экспорта. История учитывает только коммиты.
Каждый проект считает свою долю записей по собственным правилам.</p>{''.join(cards)}</html>\n"""


def export_repo(repo, key, root, renderer):
    root = root.resolve()
    if root == WORKSPACE or not root.is_relative_to(WORKSPACE):
        raise ValueError("Choose a progress subdirectory inside this repository")
    groups = renderer.read_groups(repo / PROFILES[key]["registry"], key)
    svg = renderer.render(groups, key)
    data = history(repo, key)
    entries = [item for _, items in groups for item in items]
    data["map_snapshot"] = {"done": sum(item["done"] for item in entries), "total": len(entries)}
    publish(root, key, data, svg)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--repo", type=Path, help="Local Git checkout")
    source.add_argument("--import-dir", type=Path, help="Trusted export with history.json and map.svg")
    parser.add_argument("--project", choices=PROFILES, required=True)
    parser.add_argument("--output", type=Path, default=WORKSPACE / "progress")
    args = parser.parse_args()
    root = args.output.resolve()
    if root == WORKSPACE or not root.is_relative_to(WORKSPACE):
        parser.error("Choose a progress subdirectory inside this repository")
    key = args.project
    if args.repo:
        if Path(__file__).with_name("progress_map_shared.py").is_file():
            import progress_map_shared as renderer
        elif Path(__file__).with_name("progress_map.py").is_file():
            import progress_map as renderer
        else:
            parser.error("No map renderer installed. Use --import-dir with a trusted export.")
        export_repo(args.repo, key, root, renderer)
        return
    else:
        data = json.loads((args.import_dir / "history.json").read_text(encoding="utf-8-sig"))
        svg = (args.import_dir / "map.svg").read_text(encoding="utf-8")
    publish(root, key, data, svg)


if __name__ == "__main__":
    main()
