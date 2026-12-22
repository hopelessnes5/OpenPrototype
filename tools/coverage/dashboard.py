"""Build the working-tree map and remeasure daily Git snapshots without checkouts."""
from __future__ import annotations

import argparse
import io
import json
import math
import subprocess
from datetime import datetime, timezone
from html import escape
from pathlib import Path

import measure as project
import history
from reconstruction import LABELS

ROOT = Path(__file__).resolve().parents[2]
GREEN, GREY, BG = "#2ea043", "#6e7681", "#0d1117"


def git(*args, data=None):
    return subprocess.run(["git", "-C", str(ROOT), *args], input=data, check=True,
                          stdout=subprocess.PIPE).stdout


def working_tree():
    names = git("ls-files", "-z", "--cached", "--others", "--exclude-standard",
                "--", *project.PATHS).decode().split("\0")
    return {name: (ROOT / name).read_bytes() for name in sorted(set(names))
            if name and (ROOT / name).is_file() and not (ROOT / name).is_symlink()}


def revisions():
    if git("rev-parse", "--is-shallow-repository").strip() == b"true":
        raise ValueError("Full Git history required. Fetch the complete branch first.")
    days = {}
    # A generated snapshot cannot contain its own commit hash.
    log = git("log", "--first-parent", "--format=%ct %H", "HEAD", "--",
              ".", ":(exclude)docs/coverage/**")
    for line in log.decode().splitlines():
        stamp, sha = line.split()
        day = datetime.fromtimestamp(int(stamp), timezone.utc).date().isoformat()
        days.setdefault(day, sha)
    return sorted(days.items())


def snapshot(sha, cache):
    entries = {}
    for record in git("ls-tree", "-r", "-z", sha, "--", *project.PATHS).split(b"\0"):
        if record:
            info, name = record.split(b"\t", 1)
            mode, kind, oid = info.split()
            if kind == b"blob" and mode != b"120000":
                entries[name.decode()] = oid
    # Keep only adjacent snapshots in memory. A single batch reads all changed blobs.
    wanted = set(entries.values())
    for old in cache.keys() - wanted:
        del cache[old]
    missing = sorted(wanted - cache.keys())
    if missing:
        stream = io.BytesIO(git("cat-file", "--batch", data=b"\n".join(missing) + b"\n"))
        for oid in missing:
            key, kind, size = stream.readline().split()
            cache[oid] = stream.read(int(size))
            if key != oid or kind != b"blob" or stream.read(1) != b"\n":
                raise ValueError("Incomplete Git response")
    return {name: cache[oid] for name, oid in entries.items()}


def counts(files, pending=None):
    groups = project.measure(files, pending)
    keys = [key for key, *_ in project.METRICS]
    if len(set(keys)) != len(keys) or groups.keys() - set(keys):
        raise ValueError("Invalid metric keys")
    totals = {}
    for key in keys:
        rows = groups.get(key)
        if not rows:
            continue
        for label, (done, total) in rows.items():
            if not label or type(done) != int or type(total) != int or not (0 <= done <= total and total):
                raise ValueError(f"Invalid count for {key}/{label}: {done}/{total}")
        totals[key] = [sum(col) for col in zip(*rows.values())]
    return groups, totals


def dataset():
    pending = {}
    working_files = working_tree()
    groups, now = counts(working_files, pending)
    functions = project.records(working_files)
    del working_files
    primary = project.METRICS[0][0]
    if primary not in now:
        raise ValueError("Primary metric unavailable in working tree")
    expected = {name: b-a for name, (a, b) in groups[primary].items() if b>a}
    if expected != {name: len(items) for name, items in pending.items()}:
        raise ValueError("Outstanding records do not match primary counts")
    days, cache = [], {}
    for day, sha in revisions():
        files = snapshot(sha, cache)
        sections, values = counts(files)
        # A vanished DLL registry must not turn a combined percentage into EXE-only coverage.
        if any(path not in files for _, path in project.TARGETS):
            values = {}
        days.append(dict(date=day, commit=sha, values=values, groups=sections))
    metrics = [dict(id=k, name=n, rule=r) for k, n, r in project.METRICS
               if k in now or any(k in day["values"] for day in days)]
    return dict(schema=1, project=project.SLUG, name=project.NAME, repo=project.REPO,
                metrics=metrics, current=now, groups=groups, pending=pending, days=days,
                functions=functions)


def fmt(pair):
    a, b = pair
    return f"{100 * a/b:.2f}% ({a}/{b})"


def partition(items, x, y, w, h):
    """Split by cumulative weight on the longer axis, keeping input order."""
    if len(items) == 1:
        yield items[0], x, y, w, h
        return
    total = sum(v[1] for _, v in items)
    left = 0
    for i, (_, (_, weight)) in enumerate(items[:-1], 1):
        left += weight
        if left * 2 >= total:
            if i > 1 and abs(total-2*(left-weight)) < abs(total-2*left):
                i, left = i-1, left-weight
            break
    if w >= h:
        cut = round(w * left / total)
        yield from partition(items[:i], x, y, cut, h)
        yield from partition(items[i:], x+cut, y, w-cut, h)
    else:
        cut = round(h * left / total)
        yield from partition(items[:i], x, y, w, cut)
        yield from partition(items[i:], x, y+cut, w, h-cut)


COLORS = {"done": GREEN, "partial": "#d29922", "studied": "#388bfd", "unknown": GREY}


def tile(item, x, y, w, h, records=None):
    label, (done, total) = item
    w, h = max(1, w-2), max(1, h-2)
    rows = min(total, max(1, round(math.sqrt(total * h/w))))
    out = [f'<g transform="translate({x} {y})"><title>{escape(label)} · {fmt(item[1])}</title>']
    # Each row has an integral number of cells. Its height follows that count.
    for i in range(rows):
        start, end = round(total*i/rows), round(total*(i+1)/rows)
        columns = end-start
        step, height = w/columns, h*columns/total
        top = h*start/total
        for col in range(columns):
            record = records[start+col] if records else None
            color = COLORS[record["status"]] if record else (GREEN if start+col < done else GREY)
            tip = ""
            if record:
                tip = escape(f'{record["image"]} · {record["address"]} · {record["name"]} · {LABELS[record["status"]]} · {record["source"]}')
            gap = min(.85, step*.16, height*.16)
            out.append(f'<rect x="{col*step:.2f}" y="{top:.2f}" width="{step-gap:.2f}" height="{height-gap:.2f}" fill="{color}"><title>{tip}</title></rect>')
    size = min(14, h-4)
    if size >= 10 and w >= 22:
        title = label.removesuffix(" renderer").replace(" renderer ", " ")
        size = min(size, max(10, int((w-6)/(.60*len(title)))))
        limit = max(2, int((w-6)/(size*.60)))
        if len(title) > limit:
            parts = title.split()
            title = ("".join(p[0] for p in parts).upper() if len(parts)>1 else title)[:limit]
        out.append(f'<text x="4" y="{size+1}" font-size="{size}" class="label">{escape(title)}</text>')
    out.append("</g>")
    return "".join(out)


def progress_map(data):
    out = []
    def text(x, y, title, size=17, fill="#f0f6fc"):
        out.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}">{escape(title)}</text>')

    main = data["metrics"][0]
    key = main["id"]
    text(12, 28, data["name"]+" · C++  "+fmt(data["current"][key]), 21)
    for x, (state, label) in zip((480, 636, 758, 868), LABELS.items()):
        out.append(f'<rect x="{x}" y="16" width="12" height="12" fill="{COLORS[state]}"/>')
        text(x+16, 27, f"{label} {data['current'][state][0]}", 13)

    sections = {}
    for entry in data["functions"]:
        sections.setdefault(entry["group"], {}).setdefault(entry["module"], []).append(entry)
    totals = data["groups"][key]
    names = sorted(sections, key=lambda name: (-totals[name][1], name))
    y = 48
    while names:
        # Large subsystems get a wider panel. Titles always describe the subsystem.
        columns = min(len(names), 2 if totals[names[0]][1] >= 40 else 3)
        if len(names) == 4:
            columns = 2
        row, names = names[:columns], names[columns:]
        width = (990 // columns) - 12
        height = max(64, round(760 * totals[row[0]][1] / width), 23*math.ceil(max(len(sections[n]) for n in row)/5))
        for index, name in enumerate(row):
            x = 12 + (width+12)*index
            score = fmt(totals[name])
            size = min(18, max(11, int(width / (.59*(len(name)+len(score)+2)))))
            text(x, y+18, name, size)
            out.append(f'<text x="{x+width-2}" y="{y+18}" font-size="{size}" fill="#f0f6fc" text-anchor="end">{score}</text>')
            modules = sections[name]
            items = [(module, (sum(e["status"] == "done" for e in entries), len(entries)))
                     for module, entries in modules.items()]
            items.sort(key=lambda item: (-item[1][1], item[0]))
            for item, bx, by, bw, bh in partition(items, x, y+26, width, height):
                entries = sorted(modules[item[0]], key=lambda e: (list(LABELS).index(e["status"]), e["address"]))
                out.append(tile(item, bx, by, bw, bh, entries))
        y += height+44
    text(12, y+12, "Одна ячейка — одна функция. В процент входят только зелёные ячейки. Объём ограничен реестром.", 15)
    height = y+27
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="1000" height="{height}" viewBox="0 0 1000 {height}" role="img">'
            f'<title>{escape(data["name"])} · {escape(main["name"])} · {fmt(data["current"][key])}</title>'
            '<style>text{font-family:Arial,sans-serif}.label{font-weight:bold;fill:white;stroke:#0d1117;stroke-width:3;paint-order:stroke;stroke-linejoin:round}</style>'
            f'<rect width="1000" height="{height}" fill="{BG}"/>\n'+"\n".join(out)+"\n</svg>\n")


def build():
    data = dataset()
    files = {"map.svg": progress_map(data),
             "history.json": json.dumps(data, ensure_ascii=False, indent=2)+"\n",
             "history.html": history.render(data)}
    print(project.SLUG, data["current"], len(data["days"]), "UTC days")
    return {name: content.encode("utf-8") for name, content in files.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail if any output differs")
    args = parser.parse_args()
    folder = ROOT / "docs/coverage"
    outputs = build()
    stale = []
    for name, body in outputs.items():
        path = folder / name
        if not path.is_file() or path.read_bytes().replace(b"\r\n", b"\n") != body:
            stale.append(name)
            if not args.check:
                folder.mkdir(parents=True, exist_ok=True)
                path.write_bytes(body)
    if stale and args.check:
        parser.exit(1, "Outdated coverage files: " + ", ".join(stale) + "\n")


if __name__ == "__main__":
    main()
