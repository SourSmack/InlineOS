#!/usr/bin/env python3
"""Draws the performance graphics and fills the tables of the README files.

    python3 docs/performance/generate.py

Every data/<system>.json becomes a filled tab. A system without a data file gets a "not measured
yet" tab. The graphics are plain SVG with CSS animations, because GitHub doesn't run scripts.
Each number pair in the data is [ InlineOS , plain system ].
"""
import json
import math
import pathlib
import random
import statistics
from html import escape

HERE = pathlib.Path(__file__).parent
ROOT = HERE.parent.parent
IMG = HERE / "img"
TABS = [("freertos", "FreeRTOS"), ("linux", "Linux"), ("zephyr", "Zephyr")]
THEMES = {
    "light": dict(ink="#1f2328", soft="#59636e", line="#d1d9e0", track="#eff2f5", lib="#eb6834", ref="#2a78d6", on="#ffffff"),
    "dark": dict(ink="#f0f6fc", soft="#9198a1", line="#3d444d", track="#1c222b", lib="#d95926", ref="#3987e5", on="#ffffff"),
}
FONT = "-apple-system,BlinkMacSystemFont,'Segoe UI','Noto Sans',Helvetica,Arial,sans-serif"


def svg(name, theme, width, height, title, desc, css, body):
    text = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" width="{width}" height="{height}" role="img" aria-labelledby="t d">'
            f'<title id="t">{escape(title)}</title><desc id="d">{escape(desc)}</desc>'
            f'<style>text{{font-family:{FONT};fill:{theme["ink"]}}}.s{{fill:{theme["soft"]}}}.n{{font-variant-numeric:tabular-nums}}{css}'
            f'@media (prefers-reduced-motion:reduce){{*{{animation:none!important}}}}</style>{body}</svg>\n')
    (IMG / name).write_text(text)


def change(pair):
    return 100 * (pair[0] / pair[1] - 1)


def mean_change(pairs):
    return 100 * (math.exp(statistics.mean(math.log(a / b) for a, b in pairs)) - 1)


def is_tie(pair):
    """One instruction is the resolution of the comparison."""
    return abs(pair[0] - pair[1]) <= 1


def verdict(pair, system):
    """Names the winner, so it is clear who is faster."""
    if is_tie(pair):
        return "tie"
    winner = "InlineOS" if pair[0] < pair[1] else system
    return f"{winner} {100 * (max(pair) / min(pair) - 1):.0f}% faster"


def operations(data):
    return [op for group in data["groups"] for op in group["operations"]]


# ---------------------------------------------------------------- hero: every measurement is a ball


def hero(data):
    pairs = [op[chip["id"]] for op in operations(data) for chip in data["chips"]]
    changes = [change(pair) for pair in pairs]
    median, mean = statistics.median(changes), mean_change(pairs)
    worst = round(max(changes))
    worst_name = max((change(op[chip["id"]]), op["short"] if "short" in op else op["name"]) for op in operations(data) for chip in data["chips"])[1]
    ties = sum(is_tie(pair) for pair in pairs)
    low, high = min(-3, math.floor(min(changes)) - 1), max(14, math.ceil(max(changes)) + 1)
    width, height, left, right, base = 1000, 430, 40, 960, 374
    unit = (right - left) / (high - low)
    radius, per_row = 7.5, 3
    random.seed(7)
    order = list(range(len(changes)))
    random.shuffle(order)
    filled, balls = {}, []
    for step, index in enumerate(order):
        column = round(changes[index])
        slot = filled.get(column, 0)
        filled[column] = slot + 1
        x = left + (column - low) * unit + (slot % per_row - (per_row - 1) / 2) * (radius * 2 + 1.5)
        if column != 0 and sum(round(c) == column for c in changes) < per_row:
            total = sum(round(c) == column for c in changes)
            x = left + (column - low) * unit + (slot - (total - 1) / 2) * (radius * 2 + 1.5)
        y = base - radius - 2 - (slot // per_row) * (radius * 2 + 1)
        balls.append((x, y, step * 0.075))
    for name, theme in THEMES.items():
        css = ("@keyframes drop{0%{transform:translateY(-330px);opacity:0;animation-timing-function:cubic-bezier(.55,0,.9,.6)}"
               "1%{opacity:1}5%{transform:none;animation-timing-function:ease-out}6.3%{transform:translateY(-16px);animation-timing-function:ease-in}"
               "7.6%{transform:none}94%{transform:none;opacity:1}97%,100%{transform:none;opacity:0}}"
               ".b{animation:drop 15s infinite both}.h{font-weight:700}")
        ticks = ""
        for value in range(low + (low % 2), high + 1, 2):
            x = left + (value - low) * unit
            label = "same speed" if value == 0 else f"{value:+d}%"
            ticks += (f'<path d="M{x:.1f} {base}v6" stroke="{theme["line"]}"/>'
                      f'<text x="{x:.1f}" y="{base + 24}" text-anchor="middle" font-size="15" class="{"h" if value == 0 else "s"}">{label}</text>')
        body = (f'<text x="40" y="62" font-size="46" class="h">InlineOS vs. bare {data["system"]}</text>'
                f'<text x="40" y="98" font-size="21" class="s">Each ball is one operation on one chip, compared by the number of instructions it takes.</text>'
                f'<g transform="translate(500 178)"><text font-size="58" class="h n">{median:.0f}%</text><text y="28" font-size="16" class="s">median overhead</text></g>'
                f'<g transform="translate(662 178)"><text font-size="58" class="h n">{mean:+.0f}%</text><text y="28" font-size="16" class="s">mean overhead</text></g>'
                f'<g transform="translate(824 178)"><text font-size="58" class="h n">{ties}<tspan font-size="28" class="s"> /{len(pairs)}</tspan></text><text y="28" font-size="16" class="s">dead heats</text></g>'
                f'<path d="M{left} {base}H{right}" stroke="{theme["line"]}" stroke-width="2"/>{ticks}'
                f'<text x="{right}" y="{base + 46}" text-anchor="end" font-size="15" class="s">{data["system"]} faster →</text>'
                f'<text x="{left}" y="{base + 46}" font-size="15" class="s">← InlineOS faster</text>'
                f'<text x="{left + (worst - low) * unit:.1f}" y="{base - 30}" text-anchor="middle" font-size="14" class="s">{escape(worst_name)}</text>'
                + '<clipPath id="c"><rect y="112" width="1000" height="318"/></clipPath><g clip-path="url(#c)">' + "".join(f'<circle class="b" cx="{x:.1f}" cy="{y:.1f}" r="{radius}" fill="{theme["lib"]}" style="animation-delay:{delay:.2f}s"/>' for x, y, delay in balls) + "</g>")
        svg(f"hero-{name}.svg", theme, width, height, f"InlineOS compared with bare {data['system']}",
            f"Distribution of {len(pairs)} measurements: median overhead {median:.0f}%, mean {mean:.1f}%, {ties} within one instruction.", css, body)


# ---------------------------------------------------------------- photo finish of every operation


def race(system, data, chip):
    width, left, right, row, head = 1000, 326, 692, 34, 44
    track = right - left
    top = 92
    height = top + sum(head + row * len(group["operations"]) for group in data["groups"]) + 26
    for name, theme in THEMES.items():
        # The race stops when the first one crosses the line: the other bar stays where it was then.
        css = ("@keyframes run{0%{transform:translateX(var(--l));animation-timing-function:linear}30%{transform:none}"
               "95%{transform:none;opacity:1}98%{transform:none;opacity:0}98.1%,100%{transform:translateX(var(--l));opacity:0}}"
               "@keyframes flash{0%,29%{opacity:.25}31%{opacity:1}95%{opacity:1}98%,100%{opacity:.25}}"
               ".r{animation:run 11s infinite both}.v{animation:flash 11s infinite both}.h{font-weight:600}")
        y = top
        body = (f'<text x="0" y="28" font-size="24" class="h">{chip["name"]}</text><text x="0" y="52" font-size="15" class="s">{chip["core"]}, {data["optimization"]}, {data["unit"]}</text>'
                f'<rect x="{left}" y="13" width="26" height="8" rx="4" fill="{theme["lib"]}"/><text x="{left + 34}" y="22" font-size="16">InlineOS</text>'
                f'<rect x="{left + 124}" y="13" width="26" height="8" rx="4" fill="{theme["ref"]}"/><text x="{left + 158}" y="22" font-size="16">bare {data["system"]}</text>'
                f'<text x="{left}" y="52" font-size="15" class="s">Photo finish: where both are when the first one is done</text>'
                f'<text x="{right + 14}" y="{top - 8}" font-size="14" class="s">InlineOS / {data["system"]}</text>')
        clips = rows = ""
        for group in data["groups"]:
            y += head
            rows += f'<text x="0" y="{y - 12}" font-size="17" class="h">{escape(group["name"])}</text><path d="M0 {y - 2}H{width}" stroke="{theme["line"]}"/>'
            for op in group["operations"]:
                pair = op[chip["id"]]
                best = min(pair)
                middle = y + row / 2
                rows += f'<text x="0" y="{middle + 5:.0f}" font-size="15.5">{escape(op["name"])}</text>'
                for value, color, offset in ((pair[0], theme["lib"], -9), (pair[1], theme["ref"], 1)):
                    length = track * best / value
                    rows += (f'<rect x="{left}" y="{middle + offset:.0f}" width="{track}" height="8" fill="{theme["track"]}"/>'
                             f'<g clip-path="url(#c)"><rect class="r" style="--l:-{length + 6:.0f}px" x="{left - 4}" y="{middle + offset:.0f}" width="{length + 4:.1f}" height="8" rx="4" fill="{color}"/></g>')
                result = verdict(pair, data["system"])
                medal = "" if is_tie(pair) else f'<circle class="v" cx="{right + 124}" cy="{middle:.0f}" r="5" fill="{theme["lib"] if pair[0] < pair[1] else theme["ref"]}"/>'
                rows += (f'<text x="{right + 14}" y="{middle + 5:.0f}" font-size="15" class="n">{pair[0]} / {pair[1]}</text>'
                         f'{medal}<text x="{right + 137}" y="{middle + 5:.0f}" font-size="15" class="v {"s" if result == "tie" else "h"}">{result}</text>')
                y += row
        clips = f'<clipPath id="c"><rect x="{left}" y="0" width="{track}" height="{height}"/></clipPath>'
        line = "".join(f'<rect x="{right + (i % 2) * 4}" y="{top + i * 4}" width="4" height="4" fill="{theme["ink"]}"/>' for i in range((height - top - 22) // 4))
        svg(f"{system}-{chip['id']}-{name}.svg", theme, width, height, f"Speed of every InlineOS operation on {chip['name']}",
            "; ".join(f"{op['name']}: {op[chip['id']][0]} against {op[chip['id']][1]}" for op in operations(data)), css, clips + body + rows + line)


# ---------------------------------------------------------------- tabs and empty tabs


def tabs(measured):
    for system, label in TABS:
        for active in (True, False):
            for name, theme in THEMES.items():
                note = "measured" if system in measured else "not yet"
                css = ".h{font-weight:600}@keyframes grow{from{transform:scaleX(0)}to{transform:none}}.u{transform-origin:150px 0;animation:grow .6s ease-out both}"
                under = f'<rect class="u" x="0" y="52" width="300" height="4" rx="2" fill="{theme["lib"]}"/>' if active else f'<rect x="0" y="54" width="300" height="1" fill="{theme["line"]}"/>'
                body = (f'<text x="150" y="24" text-anchor="middle" font-size="18" class="{"h" if active else "s"}">{label}</text>'
                        f'<text x="150" y="43" text-anchor="middle" font-size="13" class="s">{note}</text>{under}')
                svg(f"tab-{system}-{'on' if active else 'off'}-{name}.svg", theme, 300, 58, f"{label}, {note}", "Performance tab", css, body)


def empty(system, label):
    for name, theme in THEMES.items():
        css = ("@keyframes hop{0%,100%{transform:none}50%{transform:translateX(9px)}}.p{animation:hop 1.1s ease-in-out infinite}.q{animation-delay:.55s}.h{font-weight:600}")
        line = "".join(f'<rect x="{900 + (i % 2) * 6}" y="{96 + i * 6}" width="6" height="6" fill="{theme["ink"]}"/>' for i in range(16))
        body = (f'<text x="0" y="34" font-size="28" class="h">{label}: still at the start line</text>'
                f'<text x="0" y="64" font-size="17" class="s">InlineOS has no {label} implementation yet, so there is nothing to measure.</text>'
                f'<rect x="0" y="112" width="900" height="16" fill="{theme["track"]}"/><rect x="0" y="160" width="900" height="16" fill="{theme["track"]}"/>'
                f'<rect class="p" x="6" y="112" width="44" height="16" rx="8" fill="{theme["lib"]}"/><rect class="p q" x="6" y="160" width="44" height="16" rx="8" fill="{theme["ref"]}"/>'
                f'<text x="70" y="125" font-size="15" class="s">InlineOS</text><text x="70" y="173" font-size="15" class="s">bare {label}</text>{line}')
        svg(f"{system}-empty-{name}.svg", theme, 1000, 206, f"{label}: not measured yet", "Two runners waiting at the start line", css, body)


# ---------------------------------------------------------------- markdown


def picture(stem, alt, folder, width=None):
    size = f' width="{width}"' if width else ""
    return (f'<picture><source media="(prefers-color-scheme: dark)" srcset="{folder}/{stem}-dark.svg">'
            f'<img src="{folder}/{stem}-light.svg" alt="{escape(alt)}"{size}></picture>')


def tab_bar(active, folder, links):
    return ("<p>" + "".join(f'<a href="{links[system]}">{picture("tab-" + system + ("-on" if system == active else "-off"), label, folder, "33%")}</a>'
                            for system, label in TABS) + "</p>")


def table(data):
    chips = data["chips"]
    lines = ["| Operation | " + " | ".join(f"{c['name']}: InlineOS | {c['name']}: {data['system']} | Result" for c in chips) + " |",
             "| --- |" + " ---: | ---: | --- |" * len(chips)]
    for group in data["groups"]:
        lines.append(f"| **{group['name']}** |" + " | | |" * len(chips))
        for op in group["operations"]:
            name = op["name"].replace("|", "\\|")
            lines.append(f"| {name} | " + " | ".join(f"{op[c['id']][0]} | {op[c['id']][1]} | {verdict(op[c['id']], data['system'])}" for c in chips) + " |")
    return "\n".join(lines)


def optimizations(data):
    rows = [("`-O2`", {c["id"]: [op[c["id"]] for op in operations(data)] for c in data["chips"]})]
    rows += [(f"`-{o}`", v) for o, v in data["other_optimizations"].items()]
    lines = ["| Optimization | " + " | ".join(c["name"] for c in data["chips"]) + " |", "| --- |" + " ---: |" * len(data["chips"])]
    lines += [f"| {name} | " + " | ".join(f"{mean_change(values[c['id']]):+.1f}%" for c in data["chips"]) + " |" for name, values in rows]
    return "\n".join(lines)


def fill(path, blocks):
    text = path.read_text()
    for name, content in blocks.items():
        start, end = f"<!-- {name}:begin -->", f"<!-- {name}:end -->"
        head, rest = text.split(start)
        text = head + start + "\n" + content + "\n" + end + rest.split(end)[1]
    path.write_text(text)


def main():
    IMG.mkdir(exist_ok=True)
    for old in IMG.glob("*.svg"):
        old.unlink()
    measured = {s: json.loads((HERE / "data" / f"{s}.json").read_text()) for s, _ in TABS if (HERE / "data" / f"{s}.json").exists()}
    tabs(measured)
    data = measured["freertos"]
    hero(data)
    folder = "docs/performance/img"
    links = {"freertos": "README.md#performance", "linux": "docs/performance/linux.md#performance", "zephyr": "docs/performance/zephyr.md#performance"}
    for system, chips in measured.items():
        for chip in chips["chips"]:
            race(system, chips, chip)
    first, *others = data["chips"]
    fill(ROOT / "README.md", {
        "hero": picture("hero", "Median overhead 0%, mean overhead 2%", folder),
        "tabs": tab_bar("freertos", folder, links),
        "race": picture(f"freertos-{first['id']}", f"Photo finish of every operation on {first['name']}", folder) + "".join(
            f"\n\n<details>\n<summary><b>Same race on {c['name']}</b></summary>\n<br>\n\n{picture('freertos-' + c['id'], 'Photo finish of every operation on ' + c['name'], folder)}\n\n</details>" for c in others),
        "table": table(data),
        "optimizations": optimizations(data),
    })
    back = {"freertos": "../../README.md#performance", "linux": "linux.md#performance", "zephyr": "zephyr.md#performance"}
    for system, label in TABS:
        if system in measured:
            continue
        empty(system, label)
        (HERE / f"{system}.md").write_text(f"<!-- Written by generate.py -->\n\n# InlineOS\n\n## Performance\n\n{tab_bar(system, 'img', back)}\n\n{picture(system + '-empty', label + ': not measured yet', 'img')}\n\n[← Back to the FreeRTOS results](../../README.md#performance)\n")


if __name__ == "__main__":
    main()
