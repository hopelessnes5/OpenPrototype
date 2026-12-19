"""Generate OpenPrototype progress history (history.json + history.html).

Measures first-parent git history by UTC day (last commit of the day).
Uses only stdlib + git. Deterministic output.
"""
from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys
from collections import Counter
from datetime import date, datetime, timezone
from html import escape
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REGISTER = ROOT / "docs" / "progress" / "functions.json"
EVIDENCE_DIR = "research/renderer/evidence"
OUT_HTML = ROOT / "docs" / "history.html"
OUT_JSON = ROOT / "docs" / "history.json"

GREEN = "#2ea043"
GREY = "#8b949e"
GRID = "#30363d"
TEXT = "#e6edf3"
MUTED = "#8b949e"
BG = "#0d1117"
PANEL_FILL = "#161b22"

WIDTH = 1000
LEFT = 72
RIGHT = 190
TOP_PAD = 44
PANEL_H = 260
GAP = 18
AXIS_H = 34
MAX_DOTS = 20

SVG_STYLE = """<style>
text{font-family:Arial,sans-serif;fill:#e6edf3}
.hit{fill:#fff;fill-opacity:0}
.hit:hover{fill-opacity:0.06}
</style>"""


def git(*args: str, check: bool = True) -> subprocess.CompletedProcess:
    return subprocess.run(
        ["git", "-C", str(ROOT), *args],
        check=check,
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
    )


def load_registry():
    data = json.loads(REGISTER.read_text(encoding="utf-8"))
    entries = data["functions"]
    reg = {}
    for e in entries:
        addr = e["address"].lower()
        reg[addr] = e
    return reg


def registry_at(sha: str) -> dict[str, dict] | None:
    """Load the function register committed at sha, or None if absent/invalid."""
    res = git("show", f"{sha}:docs/progress/functions.json", check=False)
    if res.returncode != 0:
        return None
    try:
        entries = json.loads(res.stdout)["functions"]
    except (json.JSONDecodeError, KeyError, TypeError):
        return None
    return {entry["address"].lower(): entry for entry in entries}


def daily_commits(ref: str):
    # newest first from git log; keep first seen per day = last commit of that day
    out = git("log", "--first-parent", "--format=%H %ct", ref, "--").stdout
    seen: dict[str, str] = {}
    for line in out.splitlines():
        if not line.strip():
            continue
        sha, ts = line.split()
        day = datetime.fromtimestamp(int(ts), timezone.utc).date().isoformat()
        seen.setdefault(day, sha)
    return sorted(seen.items())


def evidence_addresses_at(sha: str) -> set[str]:
    # entry= is not at line start; search content
    res = git("grep", "-h", "entry=", sha, "--", EVIDENCE_DIR, check=False)
    addrs: set[str] = set()
    for line in res.stdout.splitlines():
        # extract entry=<hex>
        pos = line.find("entry=")
        if pos == -1:
            continue
        rest = line[pos + 6:]
        # hex token
        token = []
        for ch in rest:
            if ch in "0123456789abcdefABCDEF":
                token.append(ch)
            else:
                break
        if token:
            addrs.add("0x" + "".join(token).upper())
    return addrs


def path_exists_at(sha: str, path: str) -> bool:
    res = git("cat-file", "-e", f"{sha}:{path}", check=False)
    return res.returncode == 0


def measure(sha: str, registry: dict[str, dict]) -> dict:
    """Measure statuses recorded in this commit's registry, not evidence coverage."""
    done = 0
    covered = 0
    for e in registry.values():
        status = e.get("status")
        if status == "model":
            done += 1
        elif status == "covered":
            covered += 1
    total = len(registry)
    percent = round(100.0 * done / total, 1) if total else 0.0
    return {"done": done, "total": total, "covered": covered, "percent": percent}


def collect(ref: str):
    points = []
    for day, sha in daily_commits(ref):
        registry = registry_at(sha)
        if registry is None:
            continue
        m = measure(sha, registry)
        points.append({"date": day, "commit": sha, **m})
    return points


def labelled(day: date, span_days: int) -> str:
    if span_days <= 45:
        # show month-day; avoid crowding: show every day when few, else every 2nd/weekly
        if span_days <= 14:
            return f"{day.month:02d}-{day.day:02d}"
        if day.weekday() == 0 or span_days <= 20:
            return f"{day.month:02d}-{day.day:02d}"
        return ""
    return f"{day.year}-{day.month:02d}" if day.day <= 7 else ""


def scale(peak: int):
    if peak <= 0:
        return 1, 1
    magnitude = 1
    while peak > 20 * magnitude:
        magnitude *= 10
    step = 0
    for s in (1, 2, 5, 10):
        cand = s * magnitude
        if peak <= cand * 5:
            step = cand
            break
    if step == 0:
        step = 10 * magnitude
    top = ((peak + step - 1) // step) * step
    return step, max(step, top)


def spread(ys: list[float], gap: float = 16.0) -> list[float]:
    out = list(ys)
    order = sorted(range(len(ys)), key=ys.__getitem__)
    for above, below in zip(order, order[1:]):
        if out[below] < out[above] + gap:
            out[below] = out[above] + gap
    # if pushed past bottom, shift up
    return out


def line(coords):
    return " ".join(f"{x:.1f},{y:.1f}" for x, y in coords)


def chart(points: list[dict]) -> str:
    if not points:
        return ""
    days = [date.fromisoformat(p["date"]).toordinal() for p in points]
    first = days[0]
    last = days[-1]
    span = max(last - first, 1)

    plot_w = WIDTH - LEFT - RIGHT
    def px(day_ord: int) -> float:
        return LEFT + (day_ord - first) / span * plot_w

    xs = [px(d) for d in days]
    edges = [LEFT] + [(a + b) / 2 for a, b in zip(xs, xs[1:])] + [WIDTH - RIGHT]
    labels = []
    for d in range(first, last + 1):
        lab = labelled(date.fromordinal(d), span)
        if lab:
            labels.append((px(d), lab))

    series_name = "Модели C++"
    top = TOP_PAD
    base = top + PANEL_H
    peak_val = max(max(p["total"] for p in points), max(p["done"] for p in points), 1)
    step, peak = scale(peak_val)
    def py(v: float) -> float:
        return base - (v / peak) * PANEL_H

    out = []
    height = TOP_PAD + PANEL_H + AXIS_H + 10
    out.append(
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH} {height}" '
        f'width="{WIDTH}" height="{height}" role="img" '
        f'aria-label="История прогресса моделей C++ по дням">'
    )
    out.append(SVG_STYLE)
    out.append(f'<rect width="{WIDTH}" height="{height}" rx="6" fill="{BG}"/>')
    out.append(f'<rect x="{LEFT}" y="{top}" width="{plot_w}" height="{PANEL_H}" fill="{PANEL_FILL}" rx="2"/>')
    out.append(f'<text x="{LEFT}" y="{top-12}" font-size="14" font-weight="bold">{escape(series_name)}</text>')

    # gridlines
    for tick in range(0, peak + 1, step):
        yy = py(tick)
        out.append(
            f'<line x1="{LEFT}" x2="{WIDTH-RIGHT}" y1="{yy:.1f}" y2="{yy:.1f}" '
            f'stroke="{GRID}" stroke-width="1"/>'
        )
        out.append(
            f'<text x="{LEFT-8}" y="{yy+4:.1f}" text-anchor="end" font-size="11" fill="{MUTED}">{tick}</text>'
        )

    # x labels / vertical guides
    for x, lab in labels:
        out.append(
            f'<line x1="{x:.1f}" x2="{x:.1f}" y1="{top}" y2="{base}" stroke="{GRID}" stroke-width="0.5"/>'
        )
        out.append(
            f'<text x="{x:.1f}" y="{base+20}" text-anchor="middle" font-size="11" fill="{MUTED}">{escape(lab)}</text>'
        )

    done_pts = [(x, py(p["done"])) for x, p in zip(xs, points)]
    total_pts = [(x, py(p["total"])) for x, p in zip(xs, points)]

    # area under done
    out.append(
        f'<polygon points="{done_pts[0][0]:.1f},{base:.1f} {line(done_pts)} {done_pts[-1][0]:.1f},{base:.1f}" '
        f'fill="{GREEN}" opacity="0.18"/>'
    )
    # total dashed
    out.append(
        f'<polyline points="{line(total_pts)}" fill="none" stroke="{GREY}" '
        f'stroke-width="2" stroke-dasharray="6 4"/>'
    )
    # done solid
    out.append(
        f'<polyline points="{line(done_pts)}" fill="none" stroke="{GREEN}" stroke-width="2.5"/>'
    )

    # dots
    if len(points) <= MAX_DOTS:
        for (x, y), p in zip(done_pts, points):
            out.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="3.5" fill="{GREEN}"><title>{escape(p["date"])} · Модели {p["done"]} из {p["total"]} ({fmt_pct(p["percent"])})</title></circle>')

    # end labels (spread to avoid overlap)
    last = points[-1]
    total_y = py(last["total"])
    done_y = py(last["done"])
    labels_y = spread([min(total_y, done_y), max(total_y, done_y)], gap=16)
    # assign back: smaller y (higher on chart) gets the higher value
    # determine which is which
    if total_y <= done_y:
        ty, dy = labels_y[0], labels_y[1]
    else:
        dy, ty = labels_y[0], labels_y[1]
    out.append(
        f'<text x="{WIDTH-RIGHT+10}" y="{ty+4:.1f}" font-size="12" fill="{MUTED}">Записей в реестре {last["total"]}</text>'
    )
    out.append(
        f'<text x="{WIDTH-RIGHT+10}" y="{dy+4:.1f}" font-size="12" font-weight="bold" fill="{TEXT}">'
        f'<tspan fill="{GREEN}">●</tspan> Модели {last["done"]} ({fmt_pct(last["percent"])})</text>'
    )

    # hover hit rects
    for (left_edge, right_edge), p in zip(zip(edges, edges[1:]), points):
        out.append(
            f'<rect class="hit" x="{left_edge:.1f}" y="{top}" width="{right_edge-left_edge:.1f}" height="{PANEL_H}">'
            f'<title>{escape(p["date"])} · Модели {p["done"]} из {p["total"]} ({fmt_pct(p["percent"])})</title></rect>'
        )

    out.append('</svg>')
    return "\n".join(out)


def fmt_pct(v: float) -> str:
    return f"{v:.1f}%".replace(".", ",")


def gain_window(points: list[dict], days: int):
    stop = points[-1]
    end = date.fromisoformat(stop["date"])
    start = points[0]
    for p in reversed(points):
        if (end - date.fromisoformat(p["date"])).days >= days:
            start = p
            break
    span_days = (date.fromisoformat(stop["date"]) - date.fromisoformat(start["date"])).days
    gain = stop["done"] - start["done"]
    return span_days, gain


def daily_chart(points: list[dict]) -> str:
    bars = []
    for prev, cur in zip(points, points[1:]):
        delta = cur["done"] - prev["done"]
        bars.append({"date": cur["date"], "prev_date": prev["date"], "delta": delta})
    if not bars:
        return ""

    top = 34
    plot_h = 140
    height = top + plot_h + 40
    peak = max(max(b["delta"] for b in bars), 1)
    lowest = min(min(b["delta"] for b in bars), 0)
    step, peak_tick = scale(peak)
    # make sure zero fits
    span_val = peak_tick - lowest
    if span_val <= 0:
        span_val = 1
    def py(v: float) -> float:
        return top + (peak_tick - v) / span_val * plot_h

    plot_w = WIDTH - LEFT - RIGHT
    slot = plot_w / len(bars)

    out = []
    out.append(
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {WIDTH} {height}" '
        f'width="{WIDTH}" height="{height}" role="img" aria-label="Изменение числа моделей по дням">'
    )
    out.append(SVG_STYLE)
    out.append(f'<rect width="{WIDTH}" height="{height}" rx="6" fill="{BG}"/>')
    out.append(f'<rect x="{LEFT}" y="{top}" width="{plot_w}" height="{plot_h}" fill="{PANEL_FILL}" rx="2"/>')
    out.append(f'<text x="{LEFT}" y="{top-12}" font-size="14" font-weight="bold">Новые модели C++ между точками</text>')

    # gridlines
    tick = 0
    while tick <= peak_tick:
        yy = py(tick)
        out.append(f'<line x1="{LEFT}" x2="{WIDTH-RIGHT}" y1="{yy:.1f}" y2="{yy:.1f}" stroke="{GRID}" stroke-width="1"/>')
        out.append(f'<text x="{LEFT-8}" y="{yy+4:.1f}" text-anchor="end" font-size="11" fill="{MUTED}">{tick}</text>')
        tick += step

    # zero line
    y0 = py(0)
    out.append(f'<line x1="{LEFT}" x2="{WIDTH-RIGHT}" y1="{y0:.1f}" y2="{y0:.1f}" stroke="{MUTED}" stroke-width="0.8"/>')

    span_days_total = max((date.fromisoformat(points[-1]["date"]) - date.fromisoformat(points[0]["date"])).days, 1)
    for i, b in enumerate(bars):
        x = LEFT + i * slot
        val = b["delta"]
        y_top = py(max(val, 0))
        y_bot = py(min(val, 0))
        bh = max(abs(y_bot - y_top), 1)
        out.append(
            f'<rect x="{x + slot*0.18:.1f}" y="{y_top:.1f}" width="{slot*0.64:.1f}" height="{bh:.1f}" fill="{GREEN}"/>'
        )
        out.append(
            f'<rect class="hit" x="{x:.1f}" y="{top}" width="{slot:.1f}" height="{plot_h}">'
            f'<title>{escape(b["prev_date"])} → {escape(b["date"])}: {val:+d} моделей</title></rect>'
        )
        lab = labelled(date.fromisoformat(b["date"]), span_days_total)
        if lab:
            out.append(f'<text x="{x + slot/2:.1f}" y="{top + plot_h + 18:.1f}" text-anchor="middle" font-size="11" fill="{MUTED}">{escape(lab)}</text>')

    # summary
    days7, gain7 = gain_window(points, 7)
    last = bars[-1]["delta"]
    out.append(f'<text x="{WIDTH-RIGHT+10}" y="{top+16}" font-size="12" font-weight="bold" fill="{TEXT}">Последние {max(days7,1)} дн. {gain7:+d}</text>')
    out.append(f'<text x="{WIDTH-RIGHT+10}" y="{top+34}" font-size="12" fill="{MUTED}">Последний шаг {last:+d}</text>')

    out.append('</svg>')
    return "\n".join(out)


def page(points: list[dict]) -> str:
    rows = []
    changes = ["n/a"] + [f"{p['done'] - q['done']:+d}" for q, p in zip(points, points[1:])]
    for p, ch in reversed(list(zip(points, changes))):
        rows.append(
            "<tr>"
            f"<td>{escape(p['date'])}</td>"
            f"<td><code>{escape(p['commit'][:10])}</code></td>"
            f"<td>{p['done']}/{p['total']}</td>"
            f"<td>{fmt_pct(p['percent'])}</td>"
            f"<td>{escape(ch)}</td>"
            f"<td>{p['covered']}</td>"
            "</tr>"
        )
    rows_html = "\n".join(rows)

    # Archived points from the previously published evidence/current-register
    # method. Keep them separate: those values are not comparable to the
    # per-commit historical-register series generated above.
    archive = [
        ("2026-12-11", "a08dff26a0", 7, 43, "16,3%", 1),
        ("2026-12-12", "076e7a510a", 18, 53, "34,0%", 6),
        ("2026-12-13", "a155a750f5", 22, 56, "39,3%", 7),
        ("2026-12-17", "8935138063", 36, 70, "51,4%", 7),
        ("2026-12-18", "de6773048a", 37, 70, "52,9%", 7),
    ]
    archive_rows = "\n".join(
        "<tr>"
        f"<td>{day}</td><td><code>{commit}</code></td>"
        f"<td>{done}/{total}</td><td>{percent}</td><td>{covered}</td>"
        "</tr>"
        for day, commit, done, total, percent, covered in archive
    )

    chart_svg = chart(points)
    daily_svg = daily_chart(points)
    reg_total = points[-1]["total"] if points else 0

    return f"""<!DOCTYPE html>
<html lang="ru"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="dark light">
<title>История прогресса — OpenPrototype</title>
<style>
:root{{color-scheme:dark light}}
body{{font-family:Arial,sans-serif;max-width:1000px;margin:24px auto;padding:0 16px;background:#0d1117;color:#e6edf3;line-height:1.5}}
h1,h2{{margin:0 0 12px 0}}
p{{max-width:920px}}
a{{color:#58a6ff}}
svg{{max-width:100%;height:auto;display:block;margin:16px 0}}
.table-scroll{{max-width:100%;overflow-x:auto;margin-top:16px;-webkit-overflow-scrolling:touch}}
table{{border-collapse:collapse;width:100%;min-width:640px;max-width:920px}}
th,td{{border:1px solid #30363d;padding:6px 10px;text-align:left}}
th{{background:#161b22}}
code{{background:#161b22;padding:1px 4px;border-radius:4px}}
.muted{{color:#8b949e}}
.site-nav{{display:flex;flex-wrap:wrap;gap:16px;margin:0 0 16px}}
</style>
</head><body>
<h1>История прогресса</h1>
<nav class="site-nav" aria-label="Навигация"><a href="https://hopelessnes5.github.io/">Главная сайта</a><a href="https://github.com/hopelessnes5/OpenPrototype">Репозиторий OpenPrototype</a></nav>
<p class="muted">История реестра моделей рендера OpenPrototype; это метрика состояния реестра, а не прогресс реверса всей игры.</p>
{chart_svg}
{daily_svg}
<p>Каждая точка использует реестр <code>docs/progress/functions.json</code> из последнего коммита дня по first-parent истории <code>HEAD</code> (UTC). <strong>Записей в реестре</strong> — все записи реестра на этот коммит; <strong>Модели</strong> — число записей со статусом <code>model</code>; <strong>Покрыто</strong> — число записей со статусом <code>covered</code>. Коммиты без реестра пропускаются. Проценты отражают долю записей со статусом <code>model</code> в реестре OpenPrototype, а не процент реверса всей игры. Наведите на точку/столбец для точных чисел. Данные: <a href="https://github.com/hopelessnes5/OpenPrototype/blob/master/docs/history.json">history.json</a>. Карта: <a href="https://github.com/hopelessnes5/OpenPrototype/blob/master/docs/progress.svg">progress.svg</a>.</p>
<h2>Точки по дням</h2>
<div class="table-scroll" role="region" aria-label="Точки прогресса по дням" tabindex="0"><table>
<thead><tr><th>Дата</th><th>Коммит</th><th>Модели C++ (готово/всего)</th><th>%</th><th>Изменение</th><th>Покрыто</th></tr></thead>
<tbody>
{rows_html}
</tbody>
</table></div>
<h2>Архив прежней метрики</h2>
<p>Эти архивные точки взяты из прежней опубликованной версии страницы. Старый метод считал адреса функций, найденные в evidence на дату коммита и ограниченные тогдашним текущим реестром; статусы и наличие исходника модели проверялись по тому текущему реестру. Новый ряд выше использует реестр каждого исторического коммита. Метрики различаются, поэтому архивные значения нельзя напрямую сравнивать с новым рядом.</p>
<div class="table-scroll" role="region" aria-label="Архив прежней метрики" tabindex="0"><table>
<thead><tr><th>Дата</th><th>Коммит</th><th>Модели / evidence</th><th>%</th><th>Покрыто</th></tr></thead>
<tbody>
{archive_rows}
</tbody>
</table></div>
</body></html>
"""


def publish_outputs(
    out_html: Path, out_json: Path, publish_dir: Path,
    site_builder: Path | None = None,
) -> None:
    """Publish HTML directly, or ask an explicitly selected site builder to embed it."""
    if site_builder is not None:
        builder = Path(site_builder).resolve()
        if not builder.is_file():
            raise FileNotFoundError(f"Site builder does not exist: {builder}")
        env = dict(os.environ)
        env["PYTHONUTF8"] = "1"
        env["PYTHONIOENCODING"] = "utf-8"
        subprocess.run(
            [sys.executable, str(builder), "--history-html", str(Path(out_html).resolve())],
            cwd=builder.parent,
            env=env,
            check=True,
        )
        return

    publish_dir.mkdir(parents=True, exist_ok=True)
    target = publish_dir / out_html.name
    if out_html.resolve() != target.resolve():
        shutil.copy2(out_html, target)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ref", default="HEAD")
    parser.add_argument("--out-html", default=str(OUT_HTML))
    parser.add_argument("--out-json", default=str(OUT_JSON))
    parser.add_argument("--publish-dir", help="optional directory for publishing generated history and progress map")
    parser.add_argument("--site-builder", type=Path, help="explicit site build.py to embed the generated history HTML")
    args = parser.parse_args()

    registry = load_registry()
    reg_addrs = list(registry.keys())
    # sanity: registry size
    total_reg = len(reg_addrs)
    model_now = sum(1 for e in registry.values() if e.get("status") == "model")
    covered_now = sum(1 for e in registry.values() if e.get("status") == "covered")

    points = collect(args.ref)

    # attach change
    out_points = []
    prev_done = None
    for p in points:
        change = None if prev_done is None else p["done"] - prev_done
        out_points.append({
            "date": p["date"],
            "commit": p["commit"],
            "done": p["done"],
            "total": p["total"],
            "percent": p["percent"],
            "covered": p["covered"],
            "change": change,
        })
        prev_done = p["done"]

    # sanity check last point
    last = out_points[-1] if out_points else None
    if last and last["commit"] == git("rev-parse", args.ref).stdout.strip():
        print(f"Last point: {last['date']} done={last['done']} total={last['total']} covered={last['covered']} percent={last['percent']}")
        print(f"Current registry: model={model_now} covered={covered_now} total={total_reg}")
        if last["done"] != model_now:
            print(f"WARNING: last.done ({last['done']}) != current model count ({model_now})")
        if last["total"] != total_reg:
            print(f"WARNING: last.total ({last['total']}) != current registry total ({total_reg})")
        if last["covered"] != covered_now:
            print(f"WARNING: last.covered ({last['covered']}) != current covered count ({covered_now})")
        # A same-day commit may be skipped only when its registry is absent.

    html = page(out_points)
    out_html = Path(args.out_html)
    out_json = Path(args.out_json)
    out_json.write_text(json.dumps(out_points, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    out_html.write_text(html, encoding="utf-8")

    if args.publish_dir:
        publish_dir = Path(args.publish_dir)
        publish_outputs(out_html, out_json, publish_dir, args.site_builder)
        print(f"Published history page to {publish_dir}")

    print(f"Wrote {out_json}")
    print(f"Wrote {out_html}")
    print(f"Points: {len(out_points)}")
    for p in out_points:
        ch = "n/a" if p["change"] is None else f"{p['change']:+d}"
        print(f"  {p['date']} {p['commit'][:10]}  done={p['done']}/{p['total']}  {fmt_pct(p['percent'])}  change={ch}  covered={p['covered']}")


if __name__ == "__main__":
    main()
