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
    groups, now = counts(working_tree(), pending)
    primary = project.METRICS[0][0]
    if primary not in now:
        raise ValueError("Primary metric unavailable in working tree")
    expected = {name: b-a for name, (a, b) in groups[primary].items() if b>a}
    if expected != {name: len(items) for name, items in pending.items()}:
        raise ValueError("Outstanding records do not match primary counts")
    days, cache = [], {}
    for day, sha in revisions():
        _, values = counts(snapshot(sha, cache))
        days.append(dict(date=day, commit=sha, values=values))
    metrics = [dict(id=k, name=n, rule=r) for k, n, r in project.METRICS
               if k in now or any(k in day["values"] for day in days)]
    return dict(schema=1, project=project.SLUG, name=project.NAME, repo=project.REPO,
                metrics=metrics, current=now, groups=groups, pending=pending, days=days)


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


def tile(item, x, y, w, h):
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
            color = GREEN if start+col < done else GREY
            gap = min(.85, step*.16, height*.16)
            out.append(f'<rect x="{col*step:.2f}" y="{top:.2f}" width="{step-gap:.2f}" height="{height-gap:.2f}" fill="{color}"/>')
    size = min(14, h-4)
    if size >= 10 and w >= 22:
        limit = int((w-7)/(size*.65))
        title = label if len(label) <= limit else label[:max(1, limit-1)]+"…"
        out.append(f'<text x="4" y="{size+1}" font-size="{size}" class="label">{escape(title)}</text>')
    out.append("</g>")
    return "".join(out)


def progress_map(data):
    out = []
    def text(x, y, title, size=17, fill="#f0f6fc"):
        out.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}">{escape(title)}</text>')

    def panel(title, items, x, y, width, height):
        pair = [sum(col) for col in zip(*(v for _, v in items))]
        text(x, y+19, f"{title} · {fmt(pair)}", 17)
        for block in partition(items, x, y+29, width, height):
            out.append(tile(*block))
        return y+height+40

    def ordered(key):
        return sorted(data["groups"][key].items(), key=lambda row: (-row[1][1], row[0]))

    main, *others = [m for m in data["metrics"] if m["id"] in data["current"]]
    key = main["id"]
    text(12, 27, main["name"]+" · "+fmt(data["current"][key]), 21)
    for x, color, label in [(715, GREEN, "Учтено"), (845, GREY, "Осталось")]:
        out.append(f'<rect x="{x}" y="14" width="13" height="13" fill="{color}"/>')
        text(x+20, 26, label, 15)
    rows = ordered(key)
    y = 44
    if len(rows) >= 12:
        a, b = max(2, len(rows)//8), max(6, len(rows)//3)
        panel("Крупные группы", rows[:a], 12, y, 484, 270)
        y = panel("Средние группы", rows[a:b], 506, y, 484, 270)
        y = panel("Малые группы", rows[b:], 12, y, 978, max(170, math.ceil((len(rows)-b)/9)*55))
    else:
        for block in partition(rows, 12, y, 978, 338):
            out.append(tile(*block))
        y += 350
    for i in range(0, len(others), 2):
        chunk = others[i:i+2]
        width = 484 if len(chunk) == 2 else 978
        for j, metric in enumerate(chunk):
            bottom = panel(metric["name"], ordered(metric["id"]), 12+494*j, y, width, 185)
        y = bottom
    text(12, y+18, "Осталось по группам", 18)
    text(506, y+18, "Покрытие", 18)
    left = sorted(((b-a, name) for name, (a, b) in rows if b>a), reverse=True)[:8]
    right = [(m["name"], *data["current"][m["id"]]) for m in [main]+others]
    if not left:
        text(12, y+46, "Все записи учтены", 15)
    for col, entries in enumerate([[(n, v, sum(b-a for _, (a,b) in rows)) for v,n in left], right]):
        x = 12+494*col
        for i, (name, value, total) in enumerate(entries):
            top = y+34+i*24
            text(x, top+13, name if len(name)<=24 else name[:23]+"…", 14)
            color = GREEN if col else "#d29922"
            out.append(f'<rect x="{x+202}" y="{top}" width="190" height="14" fill="{GREY}"/>'
                       f'<rect x="{x+202}" y="{top}" width="{190*value/total:.2f}" height="14" fill="{color}"/>')
            text(x+400, top+13, f"{value}/{total}" if col else str(value), 14)
    height = y+54+max(1,len(left),len(right))*24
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
