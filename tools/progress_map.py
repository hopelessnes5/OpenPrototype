"""Render the curated OpenPrototype function register as a standalone SVG.

Adapted in spirit from hyperlinked's tools/progress_map.py. The register in
docs/progress/functions.json is maintained by hand from models and evidence;
this script only draws it, it does not analyze binaries or sources.
"""
import json
from collections import Counter, defaultdict
from html import escape
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
STATUS = {"model": "Есть C++-модель и тест", "planned": "Есть evidence, нет модели"}
GREEN, GREY = "#2ea043", "#6e7681"


def read_groups():
    register = json.loads((DOCS / "progress/functions.json").read_text(encoding="utf-8"))
    groups = defaultdict(list)
    seen = set()
    for entry in register["functions"]:
        address = entry["address"]
        if address in seen or entry["status"] not in STATUS:
            raise ValueError(f"Duplicate address or unknown status: {address}")
        seen.add(address)
        groups[entry["subsystem"]].append(entry)
    if not seen:
        raise ValueError("Empty function register")
    return sorted(groups.items(), key=lambda pair: -len(pair[1]))


def score(entries):
    count = sum(item["status"] == "model" for item in entries)
    return f"{100 * count / len(entries):.1f}%  ({count}/{len(entries)})".replace(".", ",")


def main():
    groups = read_groups()
    total = sum(len(entries) for _, entries in groups)
    modelled = sum(e["status"] == "model" for _, entries in groups for e in entries)

    width, margin, cell, gap = 980, 16, 14, 6
    y = 56
    lines = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="640" viewBox="0 0 {width} 640">',
        '<rect width="100%" height="100%" fill="#0d1117"/>',
        f'<text x="{margin}" y="32" fill="#e6edf3" font-family="sans-serif" font-size="20">OpenPrototype — адреса с C++-моделью</text>',
        f'<text x="{margin}" y="50" fill="#8b949e" font-family="sans-serif" font-size="12">'
        f'Зелёный = есть читаемая модель и тест ({modelled}/{total}). Статус не означает хук в игру.</text>',
    ]
    for name, entries in groups:
        cols = max(1, (width - 2 * margin) // (cell + gap))
        rows = (len(entries) + cols - 1) // cols
        lines.append(
            f'<text x="{margin}" y="{y + 16}" fill="#e6edf3" font-family="sans-serif" font-size="15">{escape(name)}</text>'
        )
        lines.append(
            f'<text x="{width - margin}" y="{y + 16}" fill="#8b949e" font-family="sans-serif" font-size="13" '
            f'text-anchor="end">{score(entries)}</text>'
        )
        y += 26
        for i, entry in enumerate(entries):
            x = margin + (i % cols) * (cell + gap)
            yy = y + (i // cols) * (cell + gap)
            colour = GREEN if entry["status"] == "model" else GREY
            tip = f'{entry["address"]} {entry["name"]} — {STATUS[entry["status"]]} · {entry["source"]}'
            lines.append(
                f'<rect x="{x}" y="{yy}" width="{cell}" height="{cell}" fill="{colour}">'
                f'<title>{escape(tip)}</title></rect>'
            )
        y += rows * (cell + gap) + 18
    lines.append("</svg>")
    out = DOCS / "progress.svg"
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Wrote {out} ({modelled}/{total} modelled)")


if __name__ == "__main__":
    main()
