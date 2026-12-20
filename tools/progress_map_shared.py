"""Render a project function register as a standalone SVG."""

import argparse
import json
from collections import Counter, defaultdict
from html import escape
from math import ceil
from pathlib import Path
from progress_history_shared import PROFILES as METRICS, identity_key

DOCS = Path(__file__).resolve().parents[1] / "docs"
# Set this deployment default when copying the tool to another project's tools/.
LOCAL_PROJECT = 'openprototype'
STATUS = {
    "cplusplus": "Реализация C++",
    "native": "Вызов EXE",
    "mixed": "Частичная реализация",
    "unverified": "Требует проверки",
}
GREEN, GREY = "#2ea043", "#6e7681"
COLORS = {
    "hyperlinked": {key: GREEN if key == "cplusplus" else GREY for key in STATUS},
    "openprototype": {"model": GREEN, "covered": "#58a6ff", "planned": GREY},
    "bfv": {"discovered": GREY, "analyzed": "#e3b341",
            "implemented": "#58a6ff", "behavior_verified": GREEN},
}


PROFILES = {
    "hyperlinked": ("Реализации C++ в реестре", "C++", STATUS),
    "openprototype": ("OpenPrototype · модели C++", "Доля моделей",
                      {"model": "Модель (C++)", "covered": "Покрыто другой моделью",
                       "planned": "Только evidence"}),
    "bfv": ("BF Vietnam · клиент", "Реализовано, включая проверенные",
            {"discovered": "Обнаружена", "analyzed": "Изучена",
             "implemented": "Реализована", "behavior_verified": "Проверена"}),
}


def adapt(entry, project):
    _, _, labels = PROFILES[project]
    counted = METRICS[project]["done"]
    if project == "bfv":
        address = entry["id"]
        status = entry["state"]
        source = (entry.get("implementation") or
                  (entry.get("partial_implementation") or {}).get("path") or "не реализовано")
        module = source
    else:
        address = entry["address"]
        source = entry["source"]
        status = entry["status"]
        module = module_name(entry) if project == "hyperlinked" else (
            Path(source.split("#")[0]).stem or "unknown")
    for value in (address, entry["name"], entry["subsystem"], source):
        if not isinstance(value, str) or not value.strip() or "???" in value:
            raise ValueError(f"Invalid register field at {address}: {value!r}")
    if status not in labels:
        raise ValueError(f"Unknown status at {address}: {status}")
    return dict(address=address, key=identity_key(address, project), name=entry["name"], module=module, source=source,
                status=status, label=labels[status], colour=COLORS[project][status],
                note=entry.get("note", ""), done=status in counted)


def read_groups(path=DOCS / "progress/functions.json", project="hyperlinked"):
    register = json.loads(path.read_text(encoding="utf-8-sig"))
    if project == "bfv" and register.get("schema_version") != 1:
        raise ValueError("Unsupported BF Vietnam registry version")
    groups = defaultdict(list)
    seen = set()
    for entry in register["functions"]:
        item = adapt(entry, project)
        if item["key"] in seen:
            raise ValueError(f"Duplicate register key: {item['address']}")
        seen.add(item["key"])
        groups[entry["subsystem"]].append(item)
    if not seen:
        raise ValueError("Empty function register")
    return sorted(groups.items(), key=lambda pair: -len(pair[1]))


def caption(x, y, label, size=16, align="start"):
    return (f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{align}">'
            f'{escape(label)}</text>')


def score(entries):
    count = sum(item["done"] for item in entries)
    return f"{100 * count / len(entries):.1f}%  ({count}/{len(entries)})".replace(".", ",")


def module_name(entry):
    # A patch and its hyperlib counterpart often have the same file stem.
    source = Path(entry["source"].split("#")[0])
    return source.stem if source.suffix in (".cpp", ".hpp") else "Заметки"


CELL = 28


def partition(modules, cells):
    """Split discrete cells along the long axis without resizing a final row."""
    if len(modules) == 1:
        yield (*modules[0], cells)
        return
    counts = [len(items) for _, items in modules]
    split = min(range(1, len(modules)), key=lambda i: abs(2 * sum(counts[:i]) - len(cells)))
    limit = sum(counts[:split])
    xs, ys = zip(*cells)
    if max(xs) - min(xs) >= max(ys) - min(ys):
        cells = sorted(cells)
    else:
        cells = sorted(cells, key=lambda point: point[::-1])
    yield from partition(modules[:split], cells[:limit])
    yield from partition(modules[split:], cells[limit:])


def module_block(name, entries, cells):
    yield f'<g><title>{escape(name)} — {score(entries)}</title>'
    ordered = sorted(entries, key=lambda e: (not e["done"], e["key"]))
    occupied = set(cells)
    edges = []
    runs = []
    for (x, y), entry in zip(sorted(cells, key=lambda point: point[::-1]), ordered):
        tip = (f'{name} · {entry["address"]}  {entry["name"]} — {entry["label"]}'
               f' · {entry["source"]}')
        if entry["note"]:
            tip += f' · {entry["note"]}'
        yield (f'<rect x="{x}" y="{y}" width="{CELL}" height="{CELL}" fill="{entry["colour"]}">'
               f'<title>{escape(tip)}</title></rect>')
        if (x - CELL, y) not in occupied:
            edges.append(f'M{x} {y}v{CELL}')
            span = CELL
            while (x + span, y) in occupied:
                span += CELL
            runs.append((span, x, y))
        if (x + CELL, y) not in occupied:
            edges.append(f'M{x + CELL} {y}v{CELL}')
        if (x, y - CELL) not in occupied:
            edges.append(f'M{x} {y}h{CELL}')
        if (x, y + CELL) not in occupied:
            edges.append(f'M{x} {y + CELL}h{CELL}')
    yield (f'<path d="{"".join(edges)}" fill="none" stroke="#0d1117" '
           'stroke-width="3" pointer-events="none"/>')
    width, x, y = max(runs, key=lambda run: run[0])
    label = name.removesuffix("_renderer").replace("_", " ").replace("-", " ")
    size = 14 if width > 85 else 11
    capacity = max(1, int((width - 6) / (size * .65)))
    words = label.split()
    if len(label) <= capacity:
        lines = [label]
    elif len(words) > 1:
        # A two-line caption keeps narrow modules identifiable. The cell
        # tooltip retains the complete name and source path.
        size = 10
        capacity = max(2, (width - 5) // 7)
        lines = [words[0][:capacity], words[1][:capacity]]
    else:
        lines = [label[:capacity]]
    for i, line in enumerate(lines):
        baseline = y + (12 + 11 * i if len(lines) == 2 else size + 3)
        yield (f'<text x="{x + 3}" y="{baseline}" font-size="{size}" '
               f'pointer-events="none" style="stroke-width:3">{escape(line)}</text>')
    yield '</g>'


def panel(name, entries, x, y, width, columns, large, project, stacked):
    size = 19 if large else 15
    name = name.replace("_", " ")
    yield caption(x, y + 21, name, size)
    if stacked:
        yield caption(x, y + 40, score(entries), 14)
        y += 18
    else:
        yield caption(x + width, y + 21, score(entries), size, "end")
    by_module = defaultdict(list)
    for entry in entries:
        by_module[entry["module"]].append(entry)
    modules = sorted(by_module.items(), key=lambda item: -len(item[1]))
    cells = [(x + i % columns * CELL, y + 30 + i // columns * CELL)
             for i in range(len(entries))]
    for module, items, positions in partition(modules, cells):
        label = Path(module).stem if project == "bfv" else module
        yield from module_block(label or module, items, positions)


def render(groups, project="hyperlinked"):
    entries = [item for _, group in groups for item in group]
    title, legend, labels = PROFILES[project]
    external = project != "hyperlinked"
    body = [
        caption(16, 32, title, 21),
        '<rect x="410" y="7" width="222" height="36" rx="5" fill="#1b4529"/>',
        caption(521, 32, score(entries), 22, "middle"),
    ]
    if external:
        body.append(caption(665, 31, legend, 15))
    else:
        body.extend([
            f'<rect x="665" y="17" width="16" height="16" fill="{GREEN}"/>',
            caption(689, 31, legend),
            f'<rect x="758" y="17" width="16" height="16" fill="{GREY}"/>',
            caption(782, 31, "Остальные адреса"),
        ])
    y = 55
    offset = 0
    while offset < len(groups):
        large = offset == 0
        remaining = len(groups) - offset
        count = 2 if large else (4 if remaining == 4 else 3)
        band = groups[offset:offset + count]
        stacked = len(band) == 4 or (large and len(band) == 3)
        gap = 16
        available = 968 - gap * (len(band) - 1)
        minimum = 175 if stacked else (330 if large else 266)
        extra = available - minimum * len(band)
        total = sum(len(items) for _, items in band)
        rows = 0
        x = 16
        for name, items in band:
            width = minimum + round(extra * len(items) / total)
            # Balance line lengths within each panel, keeping small groups
            # on a single line when the complete group fits.
            depth = max(ceil(len(items) / (width // CELL)),
                        round((len(items) / 4) ** .5) if len(items) > 9 else 1)
            columns = ceil(len(items) / depth)
            rows = max(rows, depth)
            body.extend(panel(name, items, x, y, width, columns, large, project, stacked))
            x += width + gap
        offset += len(band)
        y += 43 + rows * CELL + (18 if stacked else 0)

    counts = Counter(item["status"] for item in entries)
    if external:
        for index, (key, label) in enumerate(labels.items()):
            x = 16 + index * (968 // len(labels))
            body.append(f'<rect x="{x}" y="{y + 4}" width="16" height="16" '
                        f'fill="{COLORS[project][key]}"/>')
            body.append(caption(x + 24, y + 18, f"{label} — {counts[key]}", 15))
    else:
        breakdown = "   ·   ".join(f"{label} — {counts[key]}" for key, label in labels.items())
        body.append(caption(16, y + 18, breakdown, 15))
    y += 26
    note = {
        "hyperlinked": "Одна ячейка — один адрес реестра. Карта не оценивает работоспособность в игре.",
        "openprototype": "Одна ячейка — одна запись реестра. В долю моделей входят только записи model.",
        "bfv": "Одна ячейка — одна запись клиента. Реализованные включают проверенные записи.",
    }
    body.append(caption(16, y + 18, note[project], 15))
    return "\n".join([
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 {y + 34}" '
        f'width="1000" height="{y + 34}" role="img">',
        f'<title>{title} — {score(entries)}</title>',
        '<style>text{font-family:Arial,sans-serif;font-weight:600;fill:white;'
        'stroke:#0d1117;stroke-width:2;paint-order:stroke}rect{stroke:#0d1117;stroke-width:1.5}</style>',
        '<rect width="100%" height="100%" fill="#0d1117"/>',
        *body,
        '</svg>',
        '',
    ])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", choices=PROFILES, default=LOCAL_PROJECT)
    parser.add_argument("--input", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    sidecar = Path(__file__).name.casefold() == "progress_map_shared.py"
    if sidecar and args.output is None:
        parser.error("Use the project exporter or supply a separate --output SVG")
    local_source = (DOCS.parent / "metadata/registry.json" if LOCAL_PROJECT == "bfv"
                    else DOCS / "progress/functions.json")
    default = DOCS / ("status/function-map.svg" if LOCAL_PROJECT == "bfv" else "progress.svg")
    source = args.input or local_source
    custom = args.project != LOCAL_PROJECT or source.resolve() != local_source.resolve()
    if custom and (args.input is None or args.output is None):
        parser.error("Custom registers require both --input and --output")
    output = (args.output or default).resolve()
    if not output.is_relative_to(DOCS.parent) or output.suffix.lower() != ".svg":
        parser.error("Choose an SVG output inside this repository")
    if output == source.resolve() or (output.exists() and output.samefile(source)):
        parser.error("The register cannot be overwritten")
    if sidecar:
        for original in (DOCS / "progress.svg", DOCS / "status/progress.svg", DOCS / "status/function-map.svg"):
            if output == original.resolve() or (output.exists() and original.exists() and output.samefile(original)):
                parser.error("The original project's SVG is reserved for its own generator")
    if custom and (output == default.resolve() or (
            output.exists() and default.exists() and output.samefile(default))):
        parser.error("The default map is reserved for the local register")
    svg = render(read_groups(source, args.project), args.project)
    output.write_bytes(svg.encode("utf-8"))


if __name__ == "__main__":
    main()
