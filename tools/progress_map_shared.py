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


def partition(modules, x, y, width, height):
    """Bisect along the longer side, keeping each file family together."""
    if len(modules) == 1:
        yield (*modules[0], x, y, width, height)
        return
    total = sum(len(items) for _, items in modules)
    prefix = 0
    best = total
    for index, (_, items) in enumerate(modules[:-1], 1):
        prefix += len(items)
        imbalance = abs(total - 2 * prefix)
        if imbalance < best:
            split, weight, best = index, prefix, imbalance
    if width >= height:
        cut = round(width * weight / total)
        yield from partition(modules[:split], x, y, cut, height)
        yield from partition(modules[split:], x + cut, y, width - cut, height)
    else:
        cut = round(height * weight / total)
        yield from partition(modules[:split], x, y, width, cut)
        yield from partition(modules[split:], x, y + cut, width, height - cut)


def module_block(name, entries, x, y, width, grid_height):
    yield f'<g><title>{escape(name)} — {score(entries)}</title>'
    ordered = sorted(entries, key=lambda e: (not e["done"], e["key"]))
    # Give every address one cell. Spread the remainder across rows to avoid blank cells.
    rows = min(len(entries), round((len(entries) * grid_height / width) ** 0.5) or 1)
    for row in range(rows):
        top = y + row * grid_height // rows
        bottom = y + (row + 1) * grid_height // rows
        line = ordered[row * len(entries) // rows:(row + 1) * len(entries) // rows]
        for col, entry in enumerate(line):
            left = x + col * width // len(line)
            right = x + (col + 1) * width // len(line)
            colour = entry["colour"]
            tip = (f'{entry["address"]}  {entry["name"]} — {entry["label"]}'
                   f' · {entry["source"]}')
            if entry["note"]:
                tip += f' · {entry["note"]}'
            yield (f'<rect x="{left}" y="{top}" '
                   f'width="{right - left}" height="{bottom - top}" fill="{colour}">'
                   f'<title>{escape(tip)}</title></rect>')
    yield (f'<path d="M{x} {y}h{width}v{grid_height}h-{width}Z" fill="none" '
           'stroke="#0d1117" stroke-width="3"/>')
    label = name.removesuffix("_renderer").replace("_", " ")
    size = 14 if width > 85 and grid_height >= 24 else 11
    capacity = max(1, int((width - 7) / (size * 0.6)))
    if len(label) > capacity:
        short = {
            "visual treatment": "visual", "directx": "DX", "anim scene": "anim",
            "face pixelation": "FP", "targets": "RT", "particle": "FX",
            "skid": "SK", "model": "MD", "frame pool": "frame", "slot pool": "slot",
            "vehicle render conn": "cars", "camera": "cam", "renderer": "rnd",
            "streak": "str", "world anims": "anims", "world anim": "WA", "props": "obj",
        }
        label = short.get(label, label[:capacity].rstrip())
    label_baseline = min(size + 3, grid_height - 3)
    yield (f'<text x="{x + 4}" y="{y + label_baseline}" font-size="{size}" '
           f'pointer-events="none" style="stroke-width:3">{escape(label)}</text>')
    yield '</g>'


def panel(name, entries, x, y, width, grid_height, large, project):
    size = 19 if large else 15
    if project != "hyperlinked":
        capacity = max(1, int(width / (size * .61)) - len(score(entries)) - 2)
        if len(name) > capacity:
            yield f'<g><title>{escape(name)}</title>'
            yield caption(x, y + 21, name[:capacity - 1] + "…", size)
            yield '</g>'
        else:
            yield caption(x, y + 21, name, size)
    else:
        yield caption(x, y + 21, name, size)
    yield caption(x + width, y + 21, score(entries), size, "end")
    by_module = defaultdict(list)
    for entry in entries:
        by_module[entry["module"]].append(entry)
    modules = sorted(by_module.items(), key=lambda item: -len(item[1]))
    for block in partition(modules, x, y + 30, width, grid_height):
        module, items, *bounds = block
        label = Path(module).stem if project == "bfv" else module
        yield from module_block(label or module, items, *bounds)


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
        band = groups[offset:offset + (2 if large else 3)]
        # Reserve room for captions, then share the remaining width by address count.
        available = 984 - 16 * len(band)
        minimum = 365 if large else 272
        extra = available - minimum * len(band)
        total = sum(len(items) for _, items in band)
        grid_height = max(42, ceil(total * (30 if large else 27) ** 2 / available))
        x = 16
        cumulative = 0
        for index, (name, items) in enumerate(band, 1):
            cumulative += len(items)
            end = index * (minimum + 16) + extra * cumulative // total
            body.extend(panel(name, items, x, y, end - x, grid_height, large, project))
            x = end + 16
        offset += len(band)
        y += 43 + grid_height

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
