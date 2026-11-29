"""Refresh the settled-page subsection of the existing profiling report."""

import csv
import gzip
from collections import defaultdict
from math import ceil
from statistics import mean
from pathlib import Path

audit = Path(__file__).resolve().parent
report = audit.parent / "render-profile.html"
start = "<!-- settled-page-results -->"
end = "<!-- /settled-page-results -->"


def insert_once(text, anchor, block):
    if text.count(anchor) != 1:
        raise ValueError(f"Expected one insertion point: {anchor}")
    return text.replace(anchor, block + anchor)


PAGES = {
    "system": "System",
    "licenses": "License list",
    "mit": "MIT license",
    "apache": "Apache license",
}


def table(headings, body):
    heads = "".join(f'<th scope="col">{cell}</th>' for cell in headings)
    rows = []
    for label, *cells in body:
        values = "".join(f"<td>{cell}</td>" for cell in cells)
        rows.append(f'<tr><th scope="row">{label}</th>{values}</tr>')
    return f'<div class="tablebox"><table><thead><tr>{heads}</tr></thead><tbody>{"".join(rows)}</tbody></table></div>'


def hardware_tables():
    samples = defaultdict(list)
    with gzip.open(audit / "settled-s3-paired.csv.gz", "rt") as file:
        matched = list(csv.DictReader(file))
    for row in matched:
        if row["actual_crc32"] != row["reference_crc32"] or int(row["frames"]) != 1:
            raise ValueError(f"Framebuffer mismatch for {row['scene']}")
        samples[row["scene"], int(row["home_draw_suppression"])].append(
            int(row["draw_us"]) / 1000
        )
    if (
        len(matched) != 800
        or len(samples) != 40
        or any(len(x) != 20 for x in samples.values())
    ):
        raise ValueError(
            "Expected 20 warmed draws per state in 20 same-image scenarios"
        )

    def compare(key, *, p95=False):
        values = [samples[key, mode] for mode in (0, 1)]
        if p95:
            values = [sorted(group)[ceil(len(group) * 0.95) - 1] for group in values]
        else:
            values = [mean(group) for group in values]
        return f"{values[0]:.2f} → {values[1]:.2f}"

    full = []
    controls = []
    for key, label in PAGES.items():
        saved = mean(samples[key, 0]) - mean(samples[key, 1])
        full.append([label, compare(key), f"{saved:.2f}", compare(key, p95=True)])
        controls.append(
            [
                label,
                compare(key + "_header"),
                compare(key + "_body"),
                compare(key + "_split"),
            ]
        )
    main = table(
        ["Full page, ms", "Mean before → after", "Mean saved", "p95 before → after"],
        full,
    )
    control = table(
        ["Mean draw, ms", "Header only", "Body only", "Header and body split"], controls
    )
    control += f"<p>Forced full Home redraws took {compare('ordinary_full')} ms in ordinary traffic and {compare('warning_full')} ms in warning traffic. The suppression applies only to settled settings pages.</p>"
    return main, control


def historical_table():
    totals = defaultdict(list)
    with gzip.open(audit / "settled-s3-frames.csv.gz", "rt") as file:
        rows = list(csv.DictReader(file))
    if len(rows) != 944 or any(r["before_crc32"] != r["after_crc32"] for r in rows):
        raise ValueError("Expected 472 matched comparisons on each of two runs")
    for row in rows:
        run = int(row["run"])
        scenario = row["scene"]
        if run == 1:
            totals[scenario, 0].append(int(row["before_draw_us"]) / 1000)
        totals[scenario, run].append(int(row["after_draw_us"]) / 1000)
    data = []
    for key, name in {
        **PAGES,
        "ordinary_full": "Ordinary Home",
        "warning_full": "Warning Home",
    }.items():
        previous_split = (
            f"{mean(totals[key + '_split', 0]):.2f}" if key in PAGES else "—"
        )
        data.append(
            [
                name,
                f"{mean(totals[key, 0]):.2f}",
                previous_split,
                *[f"{mean(totals[key, k]):.2f}" for k in (1, 2)],
            ]
        )
    return table(
        [
            "Full redraw, mean ms",
            "Previous firmware",
            "Previous split control",
            "New run 1",
            "New run 2",
        ],
        data,
    )


def render():
    main, control = hardware_tables()
    section = (
        start
        + """<details id="settled-pages"><summary>Settled settings pages · full redraw</summary>
<p><strong>Full redraws on the four settled settings pages saved 15.55–16.10 ms (22.2–25.0%).</strong> Home skips painting its background when the opaque header and page cover it. The background paints normally wherever navigation exposes Home.</p>
<p><a href="settled-pages-transitions.mp4">Watch nested settings at 1×</a> · <a href="settled-pages-transition-pixels.png">Before, after and absolute RGB difference</a> · <a href="visual/index.html">40 design comparisons</a></p>
"""
    )
    section += main
    section += '<p>Both states used the same headless ESP32-S3 diagnostic, 240 MHz, 80 MHz PSRAM, 64 KiB data cache. Ten pairs per scene alternated the order of the original Home background paint and the new suppression. Each switch and one warmup draw occurred outside timing. Two draws per state per pair gave 20 measurements per state. The new path was faster in all 40 full-page pairs. All 800 framebuffer checksums matched the native reference and archived screen. <a href="audit/settled-s3-paired.csv.gz">Same-image draws and checksums</a></p>'
    section += (
        "<details><summary>Home and partial-redraw controls</summary>"
        + control
        + "</details>"
    )
    section += (
        "<details><summary>Comparison with the previous firmware</summary>"
        + historical_table()
    )
    section += '<p>The two earlier candidate diagnostic runs each matched the 472 archived frame checksums. The archived split control refreshed header and body separately on the previous image. Home timings also shifted between images. The main table isolates the change within a single executable. <a href="audit/settled-s3-frames.csv.gz">Cross-image timing and checksum pairs</a></p></details>'
    section += '<p>This run ended on diagnostic firmware <code>6c1fff8b</code> with the production Home callback active. Hardware tests 15, 14, 19, 20, 22 and 23 passed. Final health was OK with 48 KiB minimum internal RAM. Production firmware <code>c2a0396f</code> was built separately. <a href="audit/settled-s3-checks.txt">Firmware hashes and hardware checks</a></p>'
    section += (
        """<details><summary>Host pixel and redraw checks</summary><p><strong>All 1,069 host frames matched pixel for pixel.</strong> These include 40 stills, 573 flight and settings frames, and 456 nested transitions across both themes. In a separate full-redraw check, both themes restored every pixel after the framebuffer was overwritten with a test pattern. <a href="settled-pages-pixel-pairs.csv.gz">Frame comparisons</a></p>
<p>In ten paired host runs, a full redraw saved a median 8.96 µs on System and 10.25 µs on the short license detail. Home took 2.33 µs longer. After a theme change the corresponding differences were 5.88 µs saved, 10.97 µs saved, and 2.04 µs longer. The same pixels were flushed in each pair. <a href="audit/settled-host-frames.csv.gz">Host samples</a></p></details></details>"""
        + end
    )

    html = report.read_text()
    if start in html:
        left, rest = html.split(start, 1)
        _, right = rest.split(end, 1)
        html = left + section + right
    else:
        html = insert_once(
            html, "<details><summary>S3 comparisons for covered Home", section
        )
    row = "All 318 host navigation and update frames matched, including nested pages."
    jump = ' <a href="#settled-pages">Settled-page full redraws</a>'
    if row + jump not in html:
        if html.count(row + "</td>") != 1:
            raise ValueError("Missing covered-Home evidence row")
        html = html.replace(row + "</td>", row + jump + "</td>")
    old = "function openAuditFindings(){if(location.hash==='#audit'){tab('overview');const section=$('audit');section.open=true;section.scrollIntoView()}}"
    new = """function openAuditFindings() {
  const id = location.hash.slice(1);
  if (id === 'audit' || id === 'settled-pages') {
    tab('overview');
    $('audit').open = true;
    $(id).open = true;
    $(id).scrollIntoView();
  }
}"""
    if old in html:
        html = html.replace(old, new)
    elif new not in html:
        raise ValueError("Missing audit navigation")
    if html != report.read_text():
        report.write_text(html)


if __name__ == "__main__":
    render()
