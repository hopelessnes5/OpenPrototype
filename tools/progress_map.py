"""Render the OpenPrototype function register as a standalone SVG.

Reads docs/progress/functions.json and writes docs/progress.svg.
The register is maintained by hand; this script only visualizes it.
"""
from __future__ import annotations

import json
from collections import Counter, defaultdict
from html import escape
from math import ceil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
REGISTER = DOCS / "progress" / "functions.json"
OUT_SVG = DOCS / "progress.svg"

STATUS_LABEL = {
    "model": "Модель (C++)",
    "covered": "Покрыто другой моделью",
    "planned": "Только evidence",
}
STATUS_COLOR = {
    "model": "#2ea043",
    "covered": "#58a6ff",
    "planned": "#6e7681",
}
STATUS_ORDER = ["model", "covered", "planned"]
MODEL_STATUS = "model"
COVERED_STATUS = "covered"
GREEN = "#2ea043"
BLUE = "#58a6ff"
GREY = "#6e7681"

WIDTH = 1000
MARGIN = 16
GAP = 16
TITLE = "Изученные адреса рендера"


def load_register():
    data = json.loads(REGISTER.read_text(encoding="utf-8"))
    entries = data["functions"]
    seen = set()
    for e in entries:
        addr = e["address"].lower()
        if addr in seen:
            raise ValueError(f"Duplicate address: {e['address']}")
        if e["status"] not in STATUS_LABEL:
            raise ValueError(f"Unknown status {e['status']!r} for {e['address']}")
        seen.add(addr)
    if not entries:
        raise ValueError("Register is empty")
    return entries


def group_by_subsystem(entries):
    groups = defaultdict(list)
    for e in entries:
        groups[e["subsystem"]].append(e)
    return sorted(groups.items(), key=lambda kv: (-len(kv[1]), kv[0]))


def module_key(entry):
    src = entry.get("source", "")
    stem = Path(src.split("#")[0]).stem
    return stem or "unknown"


def counts(entries):
    c = Counter(e["status"] for e in entries)
    return c.get("model", 0), c.get("covered", 0), c.get("planned", 0), len(entries)


def score(entries):
    """Full breakdown for tooltips/titles."""
    m, c, p, t = counts(entries)
    parts = [f"Модель {m}"]
    if c:
        parts.append(f"Покрыто {c}")
    if p:
        parts.append(f"Evidence {p}")
    return " · ".join(parts) + f" / {t}"


def short_score(entries):
    """Compact panel caption: modelled/total."""
    m, _c, _p, t = counts(entries)
    return f"{m}/{t}"


def prettify_module(name, width_px, font_size):
    """Return a whole label that fits, or None if it doesn't."""
    label = name.replace("_", " ")
    replacements = {
        "light frame driver": "frame driver",
        "light blend controller": "blend ctrl",
        "light selection": "selection",
        "light collection": "collection",
        "collect lights": "collect",
        "spot cone": "spot cone",
        "shader light constants": "constants",
        "shader matrix build": "matrix",
        "pddi light batch": "pddi batch",
        "pddi light upload": "pddi upload",
        "light loader": "loader",
        "inventory texture": "inventory",
        "light animation": "animation",
        "light fields": "fields",
        "visibility frustum": "visibility",
        "vertex lights": "vertex",
        "userdata assignment": "userdata",
        "camera view": "camera",
    }
    label = replacements.get(label, label)
    # conservative width estimate: 0.62 * font_size per char, 8px padding
    char_w = font_size * 0.62
    capacity = max(0, int((width_px - 8) / char_w))
    if len(label) <= capacity:
        return label
    short = {
        "selection": "select",
        "collection": "sort",
        "collect": "collect",
        "spot cone": "cone",
        "frame driver": "frame",
        "blend ctrl": "blend",
        "constants": "const",
        "matrix": "matrix",
        "pddi batch": "batch",
        "pddi upload": "upload",
        "inventory": "inv",
        "animation": "anim",
        "visibility": "vis",
        "vertex": "vertex",
        "userdata": "user",
        "camera": "camera",
    }
    short_label = short.get(label)
    if short_label and len(short_label) <= capacity:
        return short_label
    # whole-or-nothing: no mid-word truncation
    return None


def partition_blocks(modules, x, y, w, h):
    """Recursively bisect module groups along the longer side."""
    if len(modules) == 1:
        name, items = modules[0]
        yield name, items, x, y, w, h
        return
    total = sum(len(items) for _, items in modules)
    best_split = 1
    best_imbalance = total
    acc = 0
    for i, (_, items) in enumerate(modules[:-1], 1):
        acc += len(items)
        imbalance = abs(total - 2 * acc)
        if imbalance < best_imbalance:
            best_imbalance = imbalance
            best_split = i
    left = modules[:best_split]
    right = modules[best_split:]
    left_count = sum(len(items) for _, items in left)
    if w >= h:
        cut = round(w * left_count / total) if total else w // 2
        cut = max(1, min(w - 1, cut))
        yield from partition_blocks(left, x, y, cut, h)
        yield from partition_blocks(right, x + cut, y, w - cut, h)
    else:
        cut = round(h * left_count / total) if total else h // 2
        cut = max(1, min(h - 1, cut))
        yield from partition_blocks(left, x, y, w, cut)
        yield from partition_blocks(right, x, y + cut, w, h - cut)


def render_module_block(name, entries, x, y, w, h, out):
    out.append(f'<g><title>{escape(name)} — {escape(score(entries))}</title>')
    status_rank = {s: i for i, s in enumerate(STATUS_ORDER)}
    ordered = sorted(entries, key=lambda e: (status_rank.get(e["status"], 99), int(e["address"], 16)))
    n = len(ordered)
    rows = min(n, max(1, round((n * h / w) ** 0.5))) if w > 0 else 1
    rows = max(1, rows)
    for row in range(rows):
        y0 = y + row * h // rows
        y1 = y + (row + 1) * h // rows
        i0 = row * n // rows
        i1 = (row + 1) * n // rows
        line = ordered[i0:i1]
        m = len(line)
        for col, entry in enumerate(line):
            x0 = x + col * w // m
            x1 = x + (col + 1) * w // m
            color = STATUS_COLOR.get(entry["status"], GREY)
            tip = (
                f'{entry["address"]}  {entry["name"]} — {STATUS_LABEL[entry["status"]]}'
                f' · {entry["source"]}'
            )
            out.append(
                f'<rect x="{x0}" y="{y0}" width="{x1 - x0}" height="{y1 - y0}" '
                f'fill="{color}"><title>{escape(tip)}</title></rect>'
            )
    out.append(
        f'<path d="M{x} {y}h{w}v{h}h-{w}Z" fill="none" '
        f'stroke="#0d1117" stroke-width="3"/>'
    )
    font_size = 14 if (w > 85 and h >= 24) else 11
    label = prettify_module(name, w, font_size)
    if label and h >= 14 and w >= 20:
        baseline = min(y + font_size + 3, y + h - 3)
        out.append(
            f'<text x="{x + 4}" y="{baseline}" font-size="{font_size}" '
            f'pointer-events="none" style="stroke-width:3">{escape(label)}</text>'
        )
    out.append('</g>')


def render_panel(name, entries, x, y, w, grid_h, large, out):
    font = 19 if large else 15
    # panel group with full breakdown tooltip (no information lost)
    out.append(f'<g><title>{escape(name)} — {escape(score(entries))}</title>')
    out.append(text(x, y + 21, name, font))
    out.append(text(x + w, y + 21, short_score(entries), font, anchor="end"))
    by_module = defaultdict(list)
    for e in entries:
        by_module[module_key(e)].append(e)
    modules = sorted(by_module.items(), key=lambda kv: (-len(kv[1]), kv[0]))
    for mod_name, mod_entries, bx, by, bw, bh in partition_blocks(modules, x, y + 30, w, grid_h):
        if bw <= 0 or bh <= 0:
            continue
        render_module_block(mod_name, mod_entries, bx, by, bw, bh, out)
    out.append('</g>')


def text(x, y, content, size=16, anchor="start"):
    return (
        f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{anchor}">'
        f"{escape(content)}</text>"
    )


def render(entries):
    groups = group_by_subsystem(entries)
    total = len(entries)
    model_n, covered_n, planned_n, _ = counts(entries)

    parts = []
    # header
    parts.append(text(MARGIN, 32, TITLE, 20))
    # compact badge: short text that fits comfortably
    badge = f"{model_n}/{total} моделей"
    badge_w = 150
    badge_x = 405
    parts.append(f'<rect x="{badge_x}" y="8" width="{badge_w}" height="34" rx="5" fill="#1b4529"/>')
    parts.append(text(badge_x + badge_w // 2, 32, badge, 18, anchor="middle"))
    # legend (placed right of badge with clear gaps)
    parts.append(f'<rect x="590" y="17" width="14" height="14" fill="{GREEN}"/>')
    parts.append(text(608, 30, "Модель", 13))
    parts.append(f'<rect x="680" y="17" width="14" height="14" fill="{BLUE}"/>')
    parts.append(text(698, 30, "Покрыто", 13))
    parts.append(f'<rect x="775" y="17" width="14" height="14" fill="{GREY}"/>')
    parts.append(text(793, 30, "Evidence", 13))

    y = 55
    i = 0
    while i < len(groups):
        large = (i == 0)
        band_size = 2 if large else 3
        band = groups[i:i + band_size]
        available = (WIDTH - 2 * MARGIN) - GAP * (len(band) - 1)
        min_w = 365 if large else 272
        extra = available - min_w * len(band)
        if extra < 0:
            min_w = available // max(1, len(band))
            extra = available - min_w * len(band)
        band_total = sum(len(items) for _, items in band)
        scale = 30 if large else 27
        grid_h = max(42, ceil(band_total * (scale ** 2) / max(1, available)))

        x = MARGIN
        cumulative = 0
        widths = []
        for idx, (_name, items) in enumerate(band):
            cumulative += len(items)
            next_edge = MARGIN + (idx + 1) * min_w + idx * GAP + (extra * cumulative // max(1, band_total))
            w = next_edge - x
            widths.append(w)
            x = next_edge + GAP
        right_edge = MARGIN + sum(widths) + GAP * (len(widths) - 1)
        drift = (WIDTH - MARGIN) - right_edge
        if widths:
            widths[-1] += drift

        x = MARGIN
        for (name, items), w in zip(band, widths):
            render_panel(name, items, x, y, w, grid_h, large, parts)
            x += w + GAP

        i += len(band)
        y += 43 + grid_h

    model_n, covered_n, planned_n, _ = counts(entries)
    breakdown = (
        f"Модель (C++) — {model_n}   ·   Покрыто другой моделью — {covered_n}"
        f"   ·   Только evidence — {planned_n}   ·   Всего в реестре — {total}"
    )
    parts.append(text(MARGIN, y + 18, breakdown, 14))
    y += 26
    parts.append(text(
        MARGIN,
        y + 18,
        "Одна ячейка — один адрес из evidence этого проекта (не весь реверс игры). Карта не оценивает работоспособность в игре.",
        13,
    ))
    height = y + 34

    svg = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH} {height}" '
        f'width="{WIDTH}" height="{height}" role="img">',
        f"<title>{escape(TITLE)} — {escape(score(entries))}</title>",
        "<style>"
        "text{font-family:Arial,sans-serif;font-weight:600;fill:white;"
        "stroke:#0d1117;stroke-width:2;paint-order:stroke}"
        "rect{stroke:#0d1117;stroke-width:1.5}"
        "</style>",
        f'<rect width="100%" height="100%" fill="#0d1117"/>',
        *parts,
        "</svg>",
        "",
    ]
    return "\n".join(svg)


def main():
    entries = load_register()
    svg = render(entries)
    OUT_SVG.write_text(svg, encoding="utf-8")
    modeled = sum(1 for e in entries if e["status"] == MODEL_STATUS)
    print(f"Wrote {OUT_SVG} ({modeled}/{len(entries)} modelled, {len(group_by_subsystem(entries))} subsystems)")


if __name__ == "__main__":
    main()
