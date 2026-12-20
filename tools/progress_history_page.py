"""Render a portable HTML page from a shared progress-history JSON file."""

from __future__ import annotations

import argparse
from datetime import date
from html import escape
import json
from pathlib import Path
from progress_history_shared import ARCHIVE, PROFILES


WORKSPACE = Path(__file__).resolve().parents[1]
LABELS = {
    "hyperlinked": ("Hyperlinked", "Адреса с переходом в C++"),
    "openprototype": ("OpenPrototype", "Модели C++"),
    "bfv": ("Battlefield Vietnam", "Реализованные записи клиента"),
}


def archive_table(data: dict) -> str:
    if "archive" not in data and data["project"] != "openprototype":
        return ""
    archive = data.get("archive")
    if (data["project"] != "openprototype" or not isinstance(archive, dict)
            or archive.get("metric") != "legacy_evidence_intersection"
            or not isinstance(archive.get("points"), list)
            or len(archive["points"]) != len(ARCHIVE)):
        raise ValueError("Unsupported archive")
    rows = []
    for point, published in zip(archive["points"], ARCHIVE):
        n, total, covered = point["done"], point["total"], point["covered"]
        if (point["date"], point["commit"], n, total, covered) != published:
            raise ValueError("Archive differs from the published OpenPrototype series")
        if not all(type(v) is int and v >= 0 for v in (n, total, covered)) or not total or n + covered > total:
            raise ValueError("Invalid archive counts")
        pct = f"{100*n/total:.1f}%".replace(".", ",")
        rows.append(f'<tr><td>{escape(point["date"])}</td><td><code>{escape(point["commit"])}</code></td>'
                    f'<td>{n}/{total}</td><td>{pct}</td><td>{covered}</td></tr>')
    return f"""<h2>Архив прежней метрики OpenPrototype</h2>
<p>В прежней публикации адреса из evidence на дату коммита сопоставлялись с реестром на момент публикации.
Статус и наличие исходника модели определялись по этому более позднему реестру.
Архив исключён из графика и расчёта изменений.</p>
<div class="scroll"><table><thead><tr><th>Дата UTC</th><th>Коммит</th><th>Модели / адреса</th>
<th>Доля</th><th>Покрыто</th></tr></thead><tbody>{''.join(rows)}</tbody></table></div>"""


def page(data: dict, navigation: str = "") -> str:
    project, metric = LABELS[data["project"]]
    profile = PROFILES[data["project"]]
    if (data["schema_version"] != 1 or data["metric"] != profile["metric"]
            or data["registry"] != profile["registry"] or data["done_states"] != list(profile["done"])
            or data["sampling"] != "last_first_parent_commit_per_utc_day"):
        raise ValueError("Unexpected history metric")
    points = data["points"]
    if not isinstance(points, list) or not points:
        raise ValueError("Expected at least one history point")
    if "map_snapshot" in data:
        snapshot = data["map_snapshot"]
        if (not isinstance(snapshot, dict) or type(snapshot.get("done")) is not int
                or type(snapshot.get("total")) is not int
                or not 0 <= snapshot["done"] <= snapshot["total"]):
            raise ValueError("Invalid working tree counts")
    states = profile["states"]
    for p in points:
        counts = p["counts"]
        if (set(counts) != set(states) or any(type(n) is not int or n < 0 for n in counts.values())
                or p["total"] != sum(counts.values()) or type(p["total"]) is not int
                or p["done"] != sum(counts[k] for k in profile["done"]) or type(p["done"]) is not int):
            raise ValueError("Inconsistent history counts")
    max_count = max((point["total"] for point in points), default=0) or 1
    days = [date.fromisoformat(point["date"]).toordinal() for point in points]
    if days != sorted(set(days)):
        raise ValueError("Expected distinct ascending dates")
    first = days[0] if days else 0
    span = days[-1] - first if len(days) > 1 else 0
    xs = [70 + 650 * (day - first) / span if span else 395 for day in days]

    def y(value: int) -> float:
        return 250 - value * 200 / max_count

    def polyline(field: str) -> str:
        return " ".join(f"{x:.1f},{y(point[field]):.1f}" for x, point in zip(xs, points))

    dots = []
    for x, point in zip(xs, points):
        label = f"{point['date']}: {point['done']}/{point['total']}"
        dots.append(f'<circle cx="{x:.1f}" cy="{y(point["total"]):.1f}" r="3" fill="#8b949e"><title>{escape(label)}</title></circle>')
        dots.append(f'<circle cx="{x:.1f}" cy="{y(point["done"]):.1f}" r="4" fill="#2ea043"><title>{escape(label)}</title></circle>')
    rows = []
    previous = None
    for point in points:
        delta = "—" if previous is None else f'{point["done"] - previous:+d}'
        previous = point["done"]
        percent = f'{100 * point["done"] / point["total"]:.1f}%'.replace(".", ",") if point["total"] else "—"
        counts = " · ".join(f"{state}: {point['counts'][state]}" for state in states)
        rows.append(f'<tr><td>{escape(point["date"])}</td><td><code>{escape(point["commit"][:10])}</code></td>'
                    f'<td>{point["done"]}/{point["total"]}</td><td>{percent}</td>'
                    f'<td>{delta}</td><td>{escape(counts)}</td></tr>')
    table = "\n".join(reversed(rows)) or '<tr><td colspan="6">Нет снимков реестра.</td></tr>'
    dates = ""
    if len(points) == 1:
        dates = f'<text x="395" y="280" text-anchor="middle">{escape(points[0]["date"])}</text>'
    elif points:
        dates = (f'<text x="70" y="280">{escape(points[0]["date"])}</text>'
                 f'<text x="720" y="280" text-anchor="end">{escape(points[-1]["date"])}</text>')
    title = f"История прогресса — {project}"
    return f'''<!doctype html>
<html lang="ru"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{escape(title)}</title><style>
body{{font:16px Arial,sans-serif;max-width:1000px;margin:2rem auto;padding:0 1rem;background:#0d1117;color:#e6edf3;line-height:1.5}}
svg{{width:100%;height:auto}} svg text{{fill:#e6edf3;font:12px Arial,sans-serif}}
.scroll{{overflow-x:auto}} table{{border-collapse:collapse;min-width:720px;width:100%}} td,th{{border:1px solid #30363d;padding:.5rem;text-align:left}}
a{{color:#79c0ff}} nav{{display:flex;flex-wrap:wrap;gap:1.5rem}} td{{white-space:nowrap}} th{{color:#a5d6ff}}
</style></head><body>{navigation}<h1>{escape(title)}</h1>
<p>Зелёная линия — {escape(metric[0].lower() + metric[1:])} (<code>{' + '.join(profile["done"])}</code>). Серая пунктирная линия показывает размер реестра.</p>
<svg viewBox="0 0 800 300" role="img" aria-label="Количество записей по дням UTC">
<path d="M70 50V250H720" stroke="#8b949e" fill="none"/><text x="62" y="54" text-anchor="end">{max_count}</text><text x="62" y="254" text-anchor="end">0</text>
<polyline points="{polyline('total')}" fill="none" stroke="#8b949e" stroke-width="2" stroke-dasharray="6 4"/>
<polyline points="{polyline('done')}" fill="none" stroke="#2ea043" stroke-width="3"/>{''.join(dots)}{dates}</svg>
<p>Для каждого дня UTC выбран последний коммит по цепочке первых родителей. Используется реестр этого коммита. Дни без реестра пропущены. Изменение считается от предыдущей точки. Доля относится только к записям реестра. Незакоммиченные изменения видны только на карте рабочего дерева.</p>
<div class="scroll"><table><thead><tr><th>Дата UTC</th><th>Коммит</th><th>Готово / всего</th><th>Доля</th><th>Изменение</th><th>Статусы</th></tr></thead><tbody>{table}</tbody></table></div>
{archive_table(data)}</body></html>\n'''


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    if not output.is_relative_to(WORKSPACE) or output.suffix.lower() != ".html" or output == args.input.resolve():
        parser.error("choose a separate HTML output inside this repository")
    data = json.loads(args.input.read_text(encoding="utf-8-sig"))
    if data.get("schema_version") != 1 or data.get("project") not in LABELS:
        parser.error("unsupported history format")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(page(data), encoding="utf-8")


if __name__ == "__main__":
    main()
