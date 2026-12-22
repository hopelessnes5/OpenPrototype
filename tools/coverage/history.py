"""Static, offline history view. All numbers remain available without JavaScript."""
from html import escape as h

CSS = """
*{box-sizing:border-box}html{color-scheme:dark;background:#0d1117;color:#e6edf3;font:16px/1.5 system-ui,sans-serif}
body{max-width:1120px;padding:0 clamp(16px,4vw,36px) 48px;margin:auto;font-variant-numeric:tabular-nums}
a{color:#79c0ff;text-decoration:none}a:hover{text-decoration:underline}a:focus-visible,svg:focus-visible,summary:focus-visible{outline:2px solid #ffa657}
header,nav,.line,.legend{display:flex;align-items:center;gap:8px 24px;flex-wrap:wrap}
header,.line{justify-content:space-between}header{padding:18px 0;border-bottom:1px solid #30363d;font-size:15px}
header strong{font-weight:600}h1{font-size:clamp(28px,5vw,38px);letter-spacing:-.04em;margin:28px 0 6px}
h2{font-size:20px;letter-spacing:-.02em;margin:0}p{margin:8px 0;max-width:90ch;color:#b1bac4}
.legend{font-size:14px;color:#c9d1d9;margin-top:18px}.legend span:before{display:inline-block;content:"";width:24px;border-top:3px solid #3fb950;margin:0 8px 4px 0}
.legend span:nth-child(2):before{border-top:2px dashed #a3b3c5}.legend span:nth-child(3):before{border-top:9px solid #58a6ff;margin-bottom:1px}
section,details{margin-top:24px;padding-top:18px;border-top:1px solid #30363d}
output{font-size:14px;color:#c9d1d9}svg{display:block;width:100%;margin-top:8px;touch-action:pan-y;cursor:crosshair;outline-offset:3px}
svg text{font:13px system-ui;fill:#aeb9c6}.scroll{overflow-x:auto;margin:14px 0}table{border-collapse:collapse;white-space:nowrap;width:100%;font-size:14px}
th,td{text-align:right;padding:9px 14px;border-bottom:1px solid #252c35}th{font-weight:600;color:#b1bac4;background:#161b22}td:first-child,th:first-child{text-align:left;position:sticky;left:0;background:#0d1117}
tr:hover td{background:#161b22}td.pos{color:#56d364}td.neg{color:#ff7b72}summary{cursor:pointer;color:#79c0ff}
img{display:block;width:100%;margin:16px 0}b{font-weight:600;color:#e6edf3}details p{font-size:15px}
.records{display:grid;grid-template-columns: minmax(150px,1fr) 3fr;gap:12px 24px;font-size:14px}
.records dd{margin:0;display:flex;flex-wrap:wrap;gap:5px 16px}.records code,.records dt{overflow-wrap:anywhere;min-width:0}
.records dt{color:#b1bac4}dt span{font-weight:bold;color:#e3b341}
@media(max-width:620px){header,nav,.legend{gap:8px 15px}header{font-size:14px}.line{display:block}output{display:block;margin:6px 0}svg text{font-size:29px}svg .minor{display:none}svg path{stroke-width:3}th,td{padding:8px}p{font-size:15px}.records{grid-template-columns:1fr;gap:6px}.records dt{margin-top:10px}}
"""
SCRIPT = """
const plots = [...document.querySelectorAll('svg[data-days]')];
let index = plots.length ? +plots[0].dataset.days - 1 : 0;
function select(i) {
  index = Math.min(+plots[0].dataset.days - 1, Math.max(i, 0));
  for (const plot of plots) {
    const row = plot.querySelectorAll('g[data-note]')[index];
    plot.querySelector('.cursor').setAttribute('x1', row.dataset.x);
    plot.querySelector('.cursor').setAttribute('x2', row.dataset.x);
    plot.closest('section').querySelector('output').textContent = row.dataset.note;
    plot.setAttribute('aria-valuenow', index+1);
    plot.setAttribute('aria-valuetext', row.dataset.note);
  }
}
for (const plot of plots) {
  const seek = event => {
    const point = new DOMPoint(event.clientX,event.clientY).matrixTransform(plot.getScreenCTM().inverse());
    select(Math.round((point.x-68)/844*(+plot.dataset.days-1)));
  };
  plot.addEventListener('pointermove',seek);
  plot.addEventListener('pointerdown',seek);
  plot.addEventListener('keydown',event => {
    const target = {ArrowLeft:index-1, ArrowRight:index+1, Home:0, End:+plot.dataset.days-1}[event.key];
    if (target !== undefined) {event.preventDefault();select(target);}
  });
}
if (plots.length) select(index);
"""


def delta(days, i, key):
    if i and key in days[i]["values"] and key in days[i-1]["values"]:
        return days[i]["values"][key][0] - days[i-1]["values"][key][0]


def describe(day, key, change):
    value = day["values"].get(key)
    if not value:
        return day["date"] + " · нет данных"
    a, b = value
    diff = "—" if change is None else f"{change:+d}"
    extra = ""
    if "section" in day:
        extra = f' · частично {day["values"]["partial"][0]} · изучено {day["values"]["studied"][0]}'
    return f'{day["date"]} · {a}/{b} · {100*a/b:.2f}% · Δ {diff}{extra}'


def panel(metric, days):
    key, name = metric["id"], h(metric["name"])
    values = [day["values"].get(key) for day in days]
    if not any(values):
        return ""
    n = len(days)
    changes = [delta(days, i, key) for i in range(n)]
    peak = max(1, max(abs(v or 0) for v in changes))
    maximum = max(v[1] for v in values if v)
    width = min(32, 540/max(n-1, 1))
    def x(i):
        return round(68+844*i/(n-1), 2) if n > 1 else 490

    def y(v):
        return round(161-140*v/maximum, 2)

    baseline = 230 if any((v or 0)<0 for v in changes) else 255
    scale = (28 if baseline == 230 else 55)/peak
    parts = [f'<section><div class="line"><h2>{name}</h2><output>{describe(days[-1], key, changes[-1])}</output></div>',
             f'<svg viewBox="-22 0 1024 304" tabindex="0" role="slider" aria-label="{name}, выбор дня" aria-valuemin="1" aria-valuemax="{n}" aria-valuenow="{n}" data-days="{n}">']
    for value in sorted({round(i*maximum/4) for i in range(5)}):
        parts.append(f'<path d="M56 {y(value)}H925" stroke="#29313a"/><text x="46" y="{y(value)+5}" text-anchor="end">{value}</text>')
    parts.append(f'<path d="M56 {baseline}H925" stroke="#484f58"/><text x="46" y="{baseline+5}" text-anchor="end">Δ</text>')
    for col, color in [(1, "#a3b3c5"), (0, "#3fb950")]:
        line, connected = [], False
        for i, pair in enumerate(values):
            if pair:
                line.append(("L" if connected else "M")+f"{x(i)} {y(pair[col])}")
                connected = True
            else:
                connected = False
        dash = ' stroke-dasharray="6 5"' if col else ""
        parts.append(f'<path d="{" ".join(line)}" fill="none" stroke="{color}" stroke-width="2.6"{dash}/>')
        for i, pair in enumerate(values):
            if pair:
                parts.append(f'<circle cx="{x(i)}" cy="{y(pair[col])}" r="{3 if n<40 else 2}" fill="{color}"/>')
    for i, day in enumerate(days):
        change = changes[i]
        note = describe(day, key, change)
        parts.append(f'<g data-x="{x(i)}" data-note="{note}"><title>{note}</title>')
        if change:
            height = round(max(2,abs(change)*scale), 2)
            top = baseline-height if change>0 else baseline
            color = "#58a6ff" if change>0 else "#f78166"
            parts.append(f'<rect x="{x(i)-width/2:.2f}" y="{top}" width="{width:.2f}" height="{height}" fill="{color}"/>')
        parts.append("</g>")
    ticks = sorted({round((n-1)*j/5) for j in range(6)})
    for i in ticks:
        yyyy, mm, dd = days[i]["date"].split("-")
        cls = "" if i in (0, n-1, ticks[len(ticks)//2]) else "minor"
        parts.append(f'<text class="{cls}" x="{x(i)}" y="284" text-anchor="middle">{dd}.{mm}.{yyyy[2:]}</text>')
    parts.append(f'<line class="cursor" x1="{x(n-1)}" x2="{x(n-1)}" y1="8" y2="265" stroke="#d0d7de" opacity=".55"/></svg></section>')
    return "".join(parts)


def subsystem_history(data):
    panels = []
    for group in sorted(data["groups"]["done"]):
        days = [dict(date=day["date"], section=group,
                     values={key: rows[group] for key, rows in day["groups"].items() if group in rows})
                for day in data["days"]]
        chart = panel({"id": "done", "name": group}, days)
        if chart:
            panels.append(f'<details><summary>{h(group)}</summary>{chart}</details>')
    return "".join(panels)


def render(data):
    name, metrics, days = h(data["name"]), data["metrics"], data["days"]
    repo = "https://github.com/hopelessnes5/"+data["repo"]
    rows = []
    for i in reversed(range(len(days))):
        day = days[i]
        ref = day["commit"]
        cells = [f'<td><a href="{repo}/commit/{ref}" title="{ref}">{day["date"]}</a></td>']
        for metric in metrics:
            key = metric["id"]
            pair = day["values"].get(key)
            if not pair:
                cells.append('<td colspan="3">—</td>')
                continue
            a, b = pair
            change = delta(days, i, key)
            diff = "—" if change is None else f"{change:+d}"
            cls = "pos" if (change or 0)>0 else "neg" if (change or 0)<0 else ""
            cells.append(f'<td>{a}/{b}</td><td>{100*a/b:.2f}%</td><td class="{cls}">{diff}</td>')
        rows.append("<tr>"+"".join(cells)+"</tr>")
    heads = "".join(f'<th>{h(m["name"])}</th><th>%</th><th>Δ</th>' for m in metrics)
    rules = "".join(f'<p><b>{h(m["name"])}</b> · {h(m["rule"])}</p>' for m in metrics)
    remaining = sum(map(len, data["pending"].values()))
    groups = []
    for group, items in sorted(data["pending"].items(), key=lambda row: (-len(row[1]), row[0])):
        labels = "".join(f"<code>{h(label)}</code>" for label in sorted(items))
        groups.append(f'<dt>{h(group)} <span>{len(items)}</span></dt><dd>{labels}</dd>')
    pending = (f'<details open><summary>Осталось по основному показателю · {remaining}</summary>'
               f'<dl class="records">{"".join(groups)}</dl></details>') if remaining else ""
    return f"""<!doctype html>
<html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{name} · История прогресса</title><style>{CSS}</style>
<header><strong>{name}</strong><nav><a href="#map">Карта</a><a href="history.json">JSON</a><a href="https://hopelessnes5.github.io/progress/">Все проекты</a><a href="{repo}">GitHub ↗</a></nav></header>
<main><h1>История прогресса</h1>
<p>Каждая точка показывает последний коммит дня по UTC в основной цепочке Git (first-parent). Коммиты, меняющие только файлы в <code>docs/coverage/</code>, пропущены. Все срезы пересчитаны по одним правилам.</p>
<p>Столбцы показывают изменение числителя с предыдущей точки. При отсутствии реестра одного из образов общая доля за день пропущена. Данные других подсистем сохранены. Выберите день мышью, касанием или стрелками ← →.</p>
<div class="legend"><span>Учтено</span><span>Всего</span><span>Изменение за день</span></div>
<details><summary>Что входит в подсчёт</summary>{rules}<p>Доли относятся к найденным записям. По ним нельзя судить о готовности игры в целом.</p></details>
{panel(metrics[0], days)}
<h2>Прогресс по подсистемам</h2>{subsystem_history(data)}
<details><summary>Остальные статусы по дням</summary>{''.join(panel(metric, days) for metric in metrics[1:])}</details>
<section><h2>По дням</h2><p>Дата ведёт к коммиту на GitHub. Δ показывает изменение числа учтённых записей.</p>
<div class="scroll" tabindex="0" role="region" aria-label="Данные по дням"><table><thead><tr><th>Дата · UTC</th>{heads}</tr></thead><tbody>{''.join(rows)}</tbody></table></div></section>
<section id="map"><h2>Карта рабочей копии</h2><p>Одна ячейка соответствует одной функции. Разделы показывают подсистемы, внутри них выделены модули. В процент входят только зелёные ячейки. <a href="map.svg">Открыть SVG с подсказками</a></p>
<a href="map.svg"><img src="map.svg" alt="Карта покрытия {name} по группам" loading="lazy"></a>{pending}</section></main>
<script>{SCRIPT}</script></html>
"""
