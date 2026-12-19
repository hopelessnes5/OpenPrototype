"""Render the OpenPrototype function register as a standalone SVG.

Treemap + tile-grid layout inspired by AnyPS5's progress map (own implementation).
Reads docs/progress/functions.json and writes docs/progress.svg.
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
STATUS_COLOR = {"model": "#2ea043", "covered": "#58a6ff", "planned": "#6e7681"}
STATUS_ORDER = ["model", "covered", "planned"]
GREEN, BLUE, GREY = "#2ea043", "#58a6ff", "#6e7681"
BG, TEXT = "#0d1117", "#ffffff"

WIDTH = 1000
MARGIN = 16
GAP = 10
PANEL_W = 484          # two panels + gap + margins = 16+484+10+484+6? we'll compute
MAP_H = 280
HEADER = 28
GRID_COLS = 8
GRID_TILE_W = 0  # computed
GRID_TILE_H = 48
GRID_GAP = 4


def load_register():
    data = json.loads(REGISTER.read_text(encoding="utf-8"))
    entries = data["functions"]
    validate_register_text(entries)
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


def validate_register_text(entries):
    """Reject visible replacement placeholders in user-facing register text."""
    fields = ("name", "subsystem", "note")
    for entry in entries:
        for field in fields:
            value = entry.get(field, "")
            if isinstance(value, str) and "???" in value:
                raise ValueError(
                    f"Literal '???' placeholder in {field} for {entry.get('address', '<unknown address>')}"
                )


def address_sort_key(address):
    """Sort an address or inclusive hexadecimal range by its start, then end."""
    parts = address.lower().split("..")
    if len(parts) == 1:
        start = end = int(parts[0], 16)
    elif len(parts) == 2:
        start, end = (int(part, 16) for part in parts)
        if end < start:
            raise ValueError(f"Invalid address range: {address}")
    else:
        raise ValueError(f"Invalid address: {address}")
    return start, end


def module_key(entry):
    src = entry.get("source", "")
    stem = Path(src.split("#")[0]).stem
    return stem or "unknown"


def counts(entries):
    c = Counter(e["status"] for e in entries)
    return c.get("model", 0), c.get("covered", 0), c.get("planned", 0), len(entries)


def pct(model_n, total):
    return 100.0 * model_n / total if total else 0.0


def pct_str(model_n, total):
    return f"{pct(model_n, total):.1f}%".replace(".", ",")


def full_breakdown(entries):
    m, c, p, t = counts(entries)
    parts = [f"Модель {m}"]
    if c:
        parts.append(f"Покрыто {c}")
    if p:
        parts.append(f"Evidence {p}")
    return " · ".join(parts) + f" / {t}"


def heading_line(name, entries):
    m, _c, _p, t = counts(entries)
    return f"{name}: {pct_str(m, t)} ({m}/{t})"


def group_by_subsystem(entries):
    groups = defaultdict(list)
    for e in entries:
        groups[e["subsystem"]].append(e)
    return sorted(groups.items(), key=lambda kv: (-len(kv[1]), kv[0]))


def group_by_module(entries):
    by = defaultdict(list)
    for e in entries:
        by[module_key(e)].append(e)
    # keep stable order: larger first, then name
    return sorted(by.items(), key=lambda kv: (-len(kv[1]), kv[0]))


# --- squarify (own implementation) ---
def _worst(row_areas, side):
    s = sum(row_areas)
    if s == 0 or side == 0:
        return float("inf")
    side2 = side * side
    s2 = s * s
    worst = 0.0
    for a in row_areas:
        if a == 0:
            return float("inf")
        r = max(side2 * a / s2, s2 / (side2 * a))
        if r > worst:
            worst = r
    return worst


def squarify(values, x, y, w, h):
    """Return list of (x,y,w,h) for values, filling the rect."""
    total = sum(values)
    if total <= 0 or w <= 0 or h <= 0:
        return [(x, y, 0, 0) for _ in values]
    areas = [v * w * h / total for v in values]
    rects = []
    row = []
    row_vals = []
    i = 0
    while i < len(areas):
        a = areas[i]
        side = min(w, h)
        candidate = row + [a]
        if not row or _worst(candidate, side) <= _worst(row, side):
            row.append(a)
            row_vals.append(values[i])
            i += 1
            continue
        # place row
        x, y, w, h = _place_row(row, x, y, w, h, rects)
        row = []
        row_vals = []
    if row:
        _place_row(row, x, y, w, h, rects)
    return rects


def _place_row(row, x, y, w, h, rects):
    s = sum(row)
    if w >= h:
        thickness = s / h if h else 0
        offset = 0.0
        for a in row:
            length = a / thickness if thickness else 0
            rects.append((x, y + offset, thickness, length))
            offset += length
        return (x + thickness, y, w - thickness, h)
    else:
        thickness = s / w if w else 0
        offset = 0.0
        for a in row:
            length = a / thickness if thickness else 0
            rects.append((x + offset, y, length, thickness))
            offset += length
        return (x, y + thickness, w, h - thickness)


# --- drawing helpers ---
def esc(s):
    return escape(str(s))


def text(x, y, content, size, anchor="start", fill=TEXT):
    return (
        f'<text x="{x:.2f}" y="{y:.2f}" font-size="{size}" fill="{fill}" '
        f'text-anchor="{anchor}">{esc(content)}</text>'
    )


def label_fits(label, width_px, font_size, pad=8):
    # conservative estimate as requested
    return len(label) * font_size * 0.62 <= (width_px - pad)


def short_module_label(name, width_px, font_size):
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
    if label_fits(label, width_px, font_size):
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
        "pddi": "pddi",
    }
    short_label = short.get(label)
    if short_label and label_fits(short_label, width_px, font_size):
        return short_label
    return None


def cell_color(entry):
    return STATUS_COLOR.get(entry["status"], GREY)


def render_cells(entries, x, y, w, h, gap=2):
    """Render per-entry cells in a grid, ordered model/covered/planned."""
    if not entries or w <= 0 or h <= 0:
        return []
    rank = {s: i for i, s in enumerate(STATUS_ORDER)}
    ordered = sorted(entries, key=lambda e: (rank.get(e["status"], 99), address_sort_key(e["address"])))
    n = len(ordered)
    # choose rows so cells are as square as possible
    rows = max(1, min(n, round((n * h / w) ** 0.5)))
    parts = []
    for r in range(rows):
        i0 = r * n // rows
        i1 = (r + 1) * n // rows
        line = ordered[i0:i1]
        cols = len(line)
        if cols == 0:
            continue
        cell_h = h / rows
        for c, entry in enumerate(line):
            cell_w = w / cols
            cx = x + c * cell_w
            cy = y + r * cell_h
            # gap inside cell (keep at least 1px fill)
            gx = gap / 2 if cell_w > gap + 2 else 0
            gy = gap / 2 if cell_h > gap + 2 else 0
            rx = cx + gx
            ry = cy + gy
            rw = max(1, cell_w - gx * 2)
            rh = max(1, cell_h - gy * 2)
            tip = (
                f'{entry["address"]}  {entry["name"]} — {STATUS_LABEL[entry["status"]]}'
                f' · {entry["source"]}'
            )
            parts.append(
                f'<rect x="{rx:.2f}" y="{ry:.2f}" width="{rw:.2f}" height="{rh:.2f}" '
                f'fill="{cell_color(entry)}" stroke="{BG}" stroke-width="0.5">'
                f'<title>{esc(tip)}</title></rect>'
            )
    return parts


def render_tile(name, entries, x, y, w, h, font_size=12):
    parts = []
    parts.append(f'<g><title>{esc(name)} — {esc(full_breakdown(entries))}</title>')
    # border
    parts.append(
        f'<rect x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" '
        f'fill="none" stroke="{BG}" stroke-width="2"/>'
    )
    # cells inside with padding for border
    pad = 2
    parts.extend(render_cells(entries, x + pad, y + pad, w - pad * 2, h - pad * 2, gap=2))
    # label
    label = short_module_label(name, w, font_size)
    if label and h >= 18:
        parts.append(text(x + 5, y + font_size + 3, label, font_size))
    parts.append('</g>')
    return parts


def render_treemap_panel(subsystem, entries, x, y, w, h):
    parts = []
    # heading
    parts.append(text(x + 4, y + 20, heading_line(subsystem, entries), 16))
    modules = group_by_module(entries)
    values = [len(m[1]) for m in modules]
    tile_y = y + HEADER
    tile_h = h - HEADER
    rects = squarify(values, x, tile_y, w, tile_h)
    for (mod_name, mod_entries), (tx, ty, tw, th) in zip(modules, rects):
        if tw <= 0 or th <= 0:
            continue
        parts.extend(render_tile(mod_name, mod_entries, tx, ty, tw, th, font_size=12))
    return parts, rects, (x, tile_y, w, tile_h)


def render_tile_grid_panel(subsystem, entries, x, y, total_w):
    parts = []
    parts.append(text(x + 4, y + 20, heading_line(subsystem, entries), 15))
    modules = group_by_module(entries)
    cols = GRID_COLS
    tile_w = (total_w - (cols - 1) * GRID_GAP) / cols
    tile_h = GRID_TILE_H
    top = y + HEADER
    for idx, (mod_name, mod_entries) in enumerate(modules):
        col = idx % cols
        row = idx // cols
        tx = x + col * (tile_w + GRID_GAP)
        ty = top + row * (tile_h + GRID_GAP)
        parts.extend(render_tile(mod_name, mod_entries, tx, ty, tile_w, tile_h, font_size=11))
    rows = ceil(len(modules) / cols) if modules else 0
    height = HEADER + rows * tile_h + max(0, rows - 1) * GRID_GAP
    return parts, height


def render(entries):
    groups = group_by_subsystem(entries)
    total = len(entries)
    model_n, covered_n, planned_n, _ = counts(entries)

    parts = []
    # top heading (AnyPS5 style, no badge)
    top_y = 28
    overall = f"Модели C++*: {pct_str(model_n, total)} ({model_n}/{total})"
    parts.append(text(MARGIN, top_y, overall, 20))
    # legend at top-right / under heading row
    legend_y = top_y - 4
    # place legend to the right, ensure no collision
    lx = 560
    parts.append(f'<rect x="{lx}" y="{legend_y-11}" width="14" height="14" fill="{GREEN}"/>')
    parts.append(text(lx + 18, legend_y, "Модель", 13))
    parts.append(f'<rect x="{lx+80}" y="{legend_y-11}" width="14" height="14" fill="{BLUE}"/>')
    parts.append(text(lx+98, legend_y, "Покрыто", 13))
    parts.append(f'<rect x="{lx+175}" y="{legend_y-11}" width="14" height="14" fill="{GREY}"/>')
    parts.append(text(lx+193, legend_y, "Только evidence", 13))

    # two large treemap panels
    panel_top = top_y + 18
    panel_w = (WIDTH - MARGIN * 2 - GAP) / 2  # 479
    panel_h = MAP_H
    panel_areas = []

    if len(groups) >= 1:
        name, ents = groups[0]
        p, rects, area = render_treemap_panel(name, ents, MARGIN, panel_top, panel_w, panel_h)
        parts.extend(p)
        panel_areas.append((name, rects, area))
    if len(groups) >= 2:
        name, ents = groups[1]
        p, rects, area = render_treemap_panel(name, ents, MARGIN + panel_w + GAP, panel_top, panel_w, panel_h)
        parts.extend(p)
        panel_areas.append((name, rects, area))

    y = panel_top + panel_h + 18

    # remaining subsystems as tile grids
    for name, ents in groups[2:]:
        p, h = render_tile_grid_panel(name, ents, MARGIN, y, WIDTH - MARGIN * 2)
        parts.extend(p)
        y += h + 14

    # footer: breakdown then footnotes
    breakdown = (
        f"Модель (C++) — {model_n}   ·   Покрыто другой моделью — {covered_n}"
        f"   ·   Только evidence — {planned_n}   ·   Всего в реестре — {total}"
    )
    parts.append(text(MARGIN, y + 14, breakdown, 13))
    y += 22
    parts.append(text(
        MARGIN, y + 14,
        "* Доля считается от адресов из evidence этого проекта (70 записей), а не от всего реверса игры.",
        12,
    ))
    y += 18
    parts.append(text(
        MARGIN, y + 14,
        "Одна ячейка — один адрес реестра. Карта не оценивает работоспособность в игре.",
        12,
    ))
    height = y + 30

    svg = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH} {height}" '
        f'width="{WIDTH}" height="{height}" role="img">',
        f"<title>{esc('Изученные адреса рендера')} — {esc(full_breakdown(entries))}</title>",
        "<style>"
        "text{font-family:Arial,sans-serif;font-weight:600;fill:white;"
        "stroke:#0d1117;stroke-width:3;paint-order:stroke}"
        "</style>",
        f'<rect width="100%" height="100%" fill="{BG}"/>',
        *parts,
        "</svg>",
        "",
    ]
    return "\n".join(svg), panel_areas, groups


def main():
    entries = load_register()
    svg, panel_areas, groups = render(entries)
    OUT_SVG.write_text(svg, encoding="utf-8")
    m, c, p, t = counts(entries)
    print(f"Wrote {OUT_SVG} ({m}/{t} modelled, {len(groups)} subsystems)")
    for name, rects, (ax, ay, aw, ah) in panel_areas:
        area_sum = sum(rw*rh for _,_,rw,rh in rects)
        panel_area = aw*ah
        print(f"panel {name}: tiles={len(rects)} tile_area={area_sum:.1f} panel_area={panel_area:.1f} diff={area_sum-panel_area:.1f}")


if __name__ == "__main__":
    main()
