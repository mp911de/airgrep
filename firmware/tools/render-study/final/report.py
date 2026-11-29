"""Build the offline comparison from the two board captures and their PNG exports."""

import argparse
import base64
import csv
import io
import json
import re
import statistics
import struct
import zlib
from html import escape
from pathlib import Path

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[3]
KINDS = ("original", "current", "delta")
LABELS = ("Baseline", "Current", "Absolute difference")
SCENES = (
    ("Start", "Welcome screen"),
    ("Home, GPS fix", "Empty sky"),
    ("Three contacts", "No conflicts"),
    ("Three contacts, two conflicts", "One red and one yellow sector"),
    ("Three contacts, recovery", "360° recovery band"),
    ("Crowded Home", "32 contacts"),
    ("System settings", ""),
    ("Wi-Fi settings", ""),
    ("Licenses", ""),
    ("ICAO entry", "012AB, B held"),
)
SIZE = (800, 480)
PIXELS = SIZE[0] * SIZE[1]
BINS = ((0, 0), (1, 8), (9, 32), (33, 64), (65, 128), (129, 255))


def data_uri(mime, data):
    return f"data:{mime};base64,{base64.b64encode(data).decode('ascii')}"


def csv_rows(path):
    with path.open(newline="") as f:
        return list(csv.DictReader(f))


def format_int(n):
    return f"{n:,}"


def analyze_pictures(directory, visual, scene):
    images = []
    urls = []
    crcs = []
    for kind in KINDS:
        path = visual / kind / f"{scene}.png"
        picture = Image.open(path).convert("RGB")
        if picture.size != SIZE:
            raise ValueError(f"{path} has dimensions {picture.size}")
        images.append(picture)
        urls.append(data_uri("image/png", path.read_bytes()))
    for kind, picture in zip(KINDS[:2], images):
        path = directory / kind / "frames" / f"{scene}.rgb565"
        raw = path.read_bytes()
        if len(raw) != 2 * PIXELS:
            raise ValueError(f"Incomplete physical framebuffer {path}")
        crcs.append(f"{zlib.crc32(raw):08x}")
        rgb = picture.tobytes()
        for index, (word,) in enumerate(struct.iter_unpack("<H", raw)):
            r, g, b = rgb[3 * index : 3 * index + 3]
            if (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3) != word:
                raise ValueError(f"{path} differs from PNG at pixel {index}")
    delta = ImageChops.difference(*images[:2])
    if delta.tobytes() != images[2].tobytes():
        raise ValueError(f"Incorrect absolute difference in {scene}")
    r, g, b = delta.split()
    histogram = ImageChops.lighter(r, ImageChops.lighter(g, b)).histogram()
    bins = [sum(histogram[lo : hi + 1]) for lo, hi in BINS]
    peak = max(i for i, count in enumerate(histogram) if count)
    return urls, crcs, bins, peak


def timing_cell(values, label):
    return (
        f'<td class="timing" data-label="{label}"><b>{statistics.mean(values):.2f}</b>'
        f"<small>{min(values):.2f}–{max(values):.2f}</small></td>"
    )


CSS = """
:root{font-family:Inter,-apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;color:#22312c;background:#f4f5f1;font-synthesis:none;--muted:#53645b;--line:#d5dbd3;--green:#315b41}
*{box-sizing:border-box}body{margin:0;font-size:15px;line-height:1.45}main{width:min(1250px,100%);margin:auto;padding:42px clamp(16px,4vw,62px) 48px}
h1,h2,p,figure{margin:0}h1{font-size:clamp(29px,4vw,47px);letter-spacing:-.055em;line-height:1.06;font-weight:680}
.deck{color:var(--muted);font-size:16px;margin-top:10px;max-width:86ch}.intro{margin:22px 0 12px;display:flex;gap:14px;justify-content:space-between;align-items:end}.intro p{font-size:13px;color:var(--muted);max-width:76ch}
a{color:#254d38;text-underline-offset:3px}.download,.button{white-space:nowrap;border:1px solid #b8c4bb;border-radius:6px;color:#283d30;background:#f9faf7;text-decoration:none;padding:7px 11px;font:inherit;font-size:13px;font-weight:580;cursor:pointer}
a:focus-visible,button:focus-visible,select:focus-visible,summary:focus-visible{outline:3px solid #427d55;outline-offset:3px}.tablebox{background:#fff;border:1px solid var(--line);border-radius:10px;overflow:hidden}
table{width:100%;border-collapse:collapse;text-align:left}th,td{padding:10px 12px;border-bottom:1px solid #e1e5df;vertical-align:middle}thead th{background:#eaf0e8;color:#324638;font-size:12px;font-weight:650;line-height:1.25}tbody tr:last-child>*{border-bottom:0}tbody tr:hover{background:#f8faf6}tbody th{width:22%;font-size:15px;line-height:1.28;font-weight:650}
small{display:block;font-weight:400;color:var(--muted);font-size:11px;line-height:1.4}.scene-note{margin-top:3px;font-size:12px}.timing,.saved,.changed,.code{font-variant-numeric:tabular-nums}.timing,.saved,.changed{white-space:nowrap}.timing{width:13%}.timing b,.saved b{font-size:16px;font-weight:620}.saved{width:12%}.faster{color:#285b38}.slower{color:#893d2f}
.pics{min-width:172px}.strips{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:6px}.strips button{display:block;border:1px solid #8c9991;background:#fff;line-height:0;cursor:zoom-in;min-width:0;border-radius:4px;padding:0;overflow:hidden}.strips button:hover{outline:2px solid #446d52}.strips img{width:100%;height:auto;display:block}.strips .mobile-caption{display:none}.strips span{font-size:11px;font-weight:600}.changed{text-align:right;width:10%;font-size:14px}
details.method{margin-top:15px;font-size:13px;color:var(--muted)}summary{cursor:pointer;color:#304b39;font-weight:620}details p{margin-top:8px;max-width:92ch}.method dl{display:grid;grid-template-columns:minmax(115px,auto) 1fr;gap:4px 16px;margin:10px 0}.method dd{margin:0;overflow-wrap:anywhere}.method dt{font-weight:600}
dialog{width:min(880px,calc(100vw - 28px));max-height:94vh;padding:18px;border:1px solid #a8b7ab;border-radius:10px;color:#22312c;background:#f6f7f4}dialog::backdrop{background:#102018b8}.viewer-head,.controls,.viewer-foot{display:flex;align-items:center;justify-content:space-between;gap:12px}.viewer-head{align-items:start}dialog h2{font-size:22px;line-height:1.2;letter-spacing:-.035em}.controls{margin:14px 0 10px;justify-content:flex-start;flex-wrap:wrap;gap:5px}.controls [aria-pressed=true]{background:#324e3b;color:white;border-color:#324e3b}.viewer-image{width:100%;max-width:800px;display:block;height:auto;image-rendering:pixelated;outline:1px solid #c3cdc3;margin:auto}.viewer-foot{margin:8px 0 9px;flex-wrap:wrap;font-size:12px;color:var(--muted)}.histogram{display:grid;grid-template-columns:repeat(6,1fr);margin-top:8px;gap:5px}.bin{padding:6px 7px;background:#e6ece4;border-radius:3px;font-variant-numeric:tabular-nums}.bin b{display:block;font-weight:600}.bin small{font-size:11px}.hist-help{font-size:12px;color:var(--muted);margin-top:6px}footer,.attribution{margin:12px 0;font-size:13px;color:var(--muted)}
.changes{margin:24px 0}.changes h2{font-size:20px}.change-groups{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,360px),1fr));gap:0 28px}
.changes h3{font-size:15px;margin:12px 0 4px}.changes ul{margin:0;padding-left:20px}.changes li{margin:3px 0}
@media(min-width:950px){.strips{max-width:282px}.strips button{max-width:90px}}
@media(max-width:790px){main{padding:24px 14px}.intro{align-items:start;flex-wrap:wrap;gap:9px}.tablebox{border:0;background:transparent;overflow:visible}table,tbody{display:block}thead{position:absolute;width:1px;height:1px;overflow:hidden;clip-path:inset(50%)}tbody tr{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));background:#fff;border:1px solid var(--line);border-radius:8px;padding:11px 13px;margin-bottom:8px;align-items:center;gap:9px 6px}th,td{padding:0;border:0}tbody th{width:auto;grid-column:1/4;grid-row:1}.scene-note{display:inline;margin-left:6px}td[data-label]::before{content:attr(data-label);display:block;color:var(--muted);font-size:11px}.timing,.saved,.changed{width:auto}.timing,.saved{grid-row:2}.pics{grid-column:1/4;grid-row:3}.changed{grid-column:1/4;grid-row:4;text-align:left;font-size:12px}.changed small{display:inline;margin-left:4px}.strips button{max-width:none}.strips .mobile-caption{display:block;padding:3px 0;line-height:1.3;background:#f3f5f1;color:#344839}.changed::before{content:"Changed pixels · "}.histogram{grid-template-columns:repeat(3,1fr)}.viewer-head h2{font-size:18px}dialog{padding:11px}.method dl{display:block}.method dt{margin-top:5px}}
@media print{html,body{background:white}main{padding:0}.intro a,dialog,.method{display:none}.tablebox{border:none}tr{break-inside:avoid}.strips{max-width:150px}th,td{padding:5px}}
"""
JS = """
const scenes = JSON.parse(document.querySelector('#scene-data').textContent);
const dialog = document.querySelector('dialog');
const image = document.querySelector('#large');
const switches = Array.from(document.querySelectorAll('[data-variant]'));
const names = ['Baseline','Current','Absolute difference'];
const bins = ['0','1–8','9–32','33–64','65–128','129–255'];
let active = 0, variant = 0;
function showVariant(which) {
  variant = which;
  const scene = scenes[active];
  const source = document.querySelectorAll('#row-'+active+' .strips img')[variant];
  image.src = source.src; image.alt = scene.name+', '+names[variant];
  document.querySelector('#native-png').href = source.src;
  document.querySelector('#native-png').download = scene.id+'-'+['baseline','current','delta'][variant]+'.png';
  switches.forEach((b,i)=>b.setAttribute('aria-pressed',String(i===variant)));
}
function openImage(i,j) {
  active=i;
  const scene=scenes[i];
  document.querySelector('#viewer-title').textContent=scene.name;
  document.querySelector('#viewer-metric').textContent=scene.info;
  const hist=document.querySelector('.histogram'); hist.replaceChildren();
  scene.histogram.forEach((count,bin)=>{
    const el=document.createElement('div'); el.className='bin';
    const label=document.createElement('small');label.textContent=bins[bin];
    const n=document.createElement('b');n.textContent=count.toLocaleString('en-US');
    el.append(label,n);hist.append(el);
  });
  showVariant(j);
  document.querySelector('#hist').open=(j===2);
  dialog.showModal();switches[j].focus();
}
document.querySelectorAll('.strips button').forEach(b=>b.addEventListener('click',()=>openImage(Number(b.dataset.scene),Number(b.dataset.kind))));
switches.forEach((b,i)=>b.addEventListener('click',()=>showVariant(i)));
document.querySelector('#close').addEventListener('click',()=>dialog.close());
dialog.addEventListener('click',e=>{if(e.target===dialog){const r=dialog.getBoundingClientRect();if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)dialog.close();}});
dialog.addEventListener('keydown',e=>{if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();const next=(variant+(e.key==='ArrowLeft'?2:1))%3;showVariant(next);switches[next].focus();}});
"""

# Notes describe visible regions in the two measured images.
DIFFERENCES = {
    "03-home-traffic": "Differences follow the edges of two aircraft symbols. The traffic table is identical.",
    "04-home-conflicts": "Differences follow two aircraft symbols. The sector fills and warning rows match.",
    "05-home-recovery": "Two aircraft symbols differ. One additional pixel differs on the outer green recovery dash.",
    "06-home-crowded": "Differences cluster along radar symbols, including the round markers. The traffic table matches.",
}


def board_settings(path):
    pattern = r"final_config elf ([0-9a-f]{64}) cpu_mhz (\d+) psram_mhz (\d+) line_bytes (\d+) dcache_kib (\d+)"
    match = re.search(pattern, (path / "device.log").read_text())
    if not match:
        raise ValueError(f"Missing board configuration in {path}")
    digest, cpu, memory, line, cache = match.groups()
    if cpu != "240":
        raise ValueError(f"Unexpected CPU clock {cpu}")
    return {
        "elf": digest,
        "cpu": cpu,
        "memory": memory,
        "line": line,
        "cache": cache,
    }


def make_report(root, out):
    board = root / "board"
    visual = root / "visual"
    versions = KINDS[:2]
    configs = {v: board_settings(board / v) for v in versions}
    builds = {v: json.loads((board / v / "build.json").read_text()) for v in versions}
    if any(configs[v]["elf"] != builds[v]["airgrep.elf"] for v in versions):
        raise ValueError("Running firmware differs from its diagnostic build")
    if builds["original"]["scenes.hpp"] != builds["current"]["scenes.hpp"]:
        raise ValueError("Scene fixtures differ between benchmark images")
    samples = {v: csv_rows(board / v / "samples.csv") for v in versions}
    captured = {
        v: {r["scene"]: r["crc32"] for r in csv_rows(board / v / "frames.csv")}
        for v in versions
    }
    scores = {r["scene"]: r for r in csv_rows(visual / "scores.csv")}
    scenes = sorted(scores)
    if len(scenes) != len(SCENES) or any(
        set(captured[v]) != set(scenes) for v in versions
    ):
        raise ValueError("Expected ten matched scenes in both builds")
    csv_data = io.StringIO(newline="")
    writer = csv.writer(csv_data)
    writer.writerow(["scene", "renderer", "sample", "draw_us", "proof_rgb565_crc32"])
    rows = []
    metadata = []
    savings = []
    for index, (scene, (title, subtitle)) in enumerate(
        zip(scenes, SCENES, strict=True)
    ):
        times = []
        for v in versions:
            measurements = [r for r in samples[v] if r["scene"] == scene]
            if [int(r["step"]) for r in measurements] != list(range(1, 11)):
                raise ValueError(f"Missing samples for {v} / {scene}")
            times.append([int(r["draw_us"]) / 1000 for r in measurements])
            for r in measurements:
                writer.writerow([scene, v, r["step"], r["draw_us"], captured[v][scene]])
        urls, crcs, hist, peak = analyze_pictures(board, visual, scene)
        changed = PIXELS - hist[0]
        pct = changed / PIXELS * 100
        score = scores[scene]
        error = float(score["mean_abs_rgb"])
        if (
            int(score["changed_pixels"]) != changed
            or int(score["max_abs_rgb"]) != peak
            or crcs != [captured[v][scene] for v in versions]
        ):
            raise ValueError(f"Pixel statistics disagree in {scene}")
        a, b = map(statistics.mean, times)
        saving = a - b
        speed = a / b
        savings.append((saving, title, a, b))
        num = f"{pct:.3f}".rstrip("0").rstrip(".")
        delta = (
            f"{num}% changed ({format_int(changed)} of {format_int(PIXELS)} pixels). "
            f"Mean absolute channel error {error:.3f} / 255 ({error / 255 * 100:.4f}% full scale). Maximum {peak} / 255."
        )
        note = DIFFERENCES.get(scene)
        if note:
            delta += " " + note
        metadata.append({"id": scene, "name": title, "info": delta, "histogram": hist})
        thumbs = []
        for which, (url, label) in enumerate(zip(urls, LABELS, strict=True)):
            thumbs.append(
                f'<button type="button" data-scene="{index}" data-kind="{which}" '
                f'aria-label="Open {escape(title)}, {label.lower()} at full size" title="{label}">'
                f'<img width="800" height="480" alt="{escape(title)}, {label.lower()}" '
                f'loading="lazy" src="{url}"><span class="mobile-caption">{label}</span></button>'
            )
        note_html = (
            f'<small class="scene-note">{escape(subtitle)}</small>' if subtitle else ""
        )
        rows.append(
            f'<tr id="row-{index}"><th scope="row">{escape(title)}{note_html}</th>'
            + timing_cell(times[0], "Baseline ms")
            + timing_cell(times[1], "Current ms")
            + f'<td data-label="Saved ms" class="saved {"faster" if saving > 0 else "slower"}">'
            + f"<b>{saving:.2f}</b><small>{speed:.2f}× speed</small></td>"
            + '<td class="pics"><div class="strips">'
            + "".join(thumbs)
            + "</div></td>"
            + f'<td class="changed">{num}%<small>{error / 255 * 100:.4f}% mean error</small></td></tr>'
        )
    replay_notes = []
    for scene in scenes:
        r = scores[scene]
        for version, label in zip(versions, LABELS):
            count = int(r[f"{version}_host_vs_board_changed_pixels"])
            if count:
                word = "pixel" if count == 1 else "pixels"
                replay_notes.append(
                    f"{label.lower()} {SCENES[scenes.index(scene)][0].lower()} differed from its host replay by {count} {word}"
                )
    host_proof = (
        "Independent host replay matched "
        + f"{20 - len(replay_notes)} of 20 physical images exactly."
    )
    if replay_notes:
        host_proof += " " + ". ".join(replay_notes).capitalize() + "."
    method_rows = []
    for v, title in zip(versions, LABELS):
        conf = configs[v]
        method_rows.append(
            f"<dt>{title} memory</dt><dd>{conf['memory']} MHz octal PSRAM, "
            f"{conf['cache']} KiB data cache, {conf['line']}-byte cache lines</dd>"
            f'<dt>{title} renderer ELF</dt><dd class="code">{builds[v]["stock_airgrep.elf"]}</dd>'
            f'<dt>{title} test ELF</dt><dd class="code">{conf["elf"]}</dd>'
        )
    attribution = root / "attribution/scores.csv"
    ablations = csv_rows(attribution)
    for scene in scenes:
        modes = {r["removed"]: r for r in ablations if r["scene"] == scene}
        if int(modes["unsnapped"]["changed_pixels"]) or int(
            modes["reference-trail"]["vs_current_changed_pixels"]
        ):
            raise ValueError("Unexpected host ablation result for " + scene)
    attribution_uri = data_uri("text/csv", attribution.read_bytes())
    timing_uri = data_uri("text/csv", csv_data.getvalue().encode("utf-8"))
    saved, title, old, new = max(savings)
    matching = sum(r["histogram"][0] == PIXELS for r in metadata)
    summary = (
        f"{title} fell from {old:.2f} to {new:.2f} ms, saving {saved:.2f} ms per draw. "
        f"{matching} of 10 scenes matched pixel for pixel."
    )
    html = f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>800 × 480 render comparison | airgrep</title><style>{CSS}</style></head><body><main>
<header><h1>800 × 480 render comparison</h1><p class="deck">{escape(summary)}</p></header>
<div class="intro"><p>Same ESP32-S3 at 240 MHz. Baseline PSRAM ran at {configs["original"]["memory"]} MHz, current at {configs["current"]["memory"]} MHz. Each time is the mean of ten full RGB565 draws after warmup, with its observed range below.</p>
<a class="download" download="airgrep-render-times.csv" href="{timing_uri}">Download timings (CSV)</a></div>
<div class="tablebox"><table aria-label="Baseline and current draw times and captured pixels for ten scenes"><thead><tr>
<th scope="col">Scene</th><th scope="col">Baseline ms</th><th scope="col">Current ms</th><th scope="col">Saved ms</th>
<th scope="col"><div class="strips"><span>Baseline</span><span>Current</span><span>Difference</span></div></th>
<th class="changed" scope="col">Changed pixels</th></tr></thead><tbody>{"".join(rows)}</tbody></table></div>
<footer>Select a frame to view its 800 × 480 PNG. The difference is the absolute change in each RGB channel at its original brightness. Black pixels match.</footer>
<p class="attribution">On the host, disabling 10° symbol caching alone reproduced all ten baseline images. Switching only the trail renderer left every current pixel unchanged. The S3 recovery baseline also differed from its host replay at one outer-dash pixel. <a download="airgrep-symbol-controls.csv" href="{attribution_uri}">Control runs (CSV)</a></p>
<section class="changes" id="changes" aria-labelledby="changes-title"><h2 id="changes-title">What changed</h2>
<div class="change-groups"><div><h3>Drawing a frame</h3>
<ul>
<li>Doubled PSRAM speed to 80 MHz.</li>
<li>Doubled the data cache to 64 KiB.</li>
<li>Doubled cache-line width to 64 bytes.</li>
<li>Cached aircraft fills and outlines every 10°.</li>
<li>Drew radar rings from nonempty pixel spans.</li>
<li>Drew recovery dashes from seven precomputed phases.</li>
<li>Blended warning sectors with S3 SIMD instructions.</li>
<li>Checked radar label overlaps with S3 SIMD.</li>
<li>Rasterized track ribbons directly into opacity masks.</li>
<li>Stamped prediction dots at previously calculated positions.</li>
<li>Drew seven fonts directly from permanent glyph masks.</li>
<li>Skipped scratch buffers for upright glyphs.</li>
<li>Skipped Home widgets hidden behind settings pages.</li>
<li>Skipped background fills beneath fully opaque pages.</li>
</ul></div><div><h3>Preparing and updating the UI</h3>
<ul>
<li>Prewarmed aircraft symbols during the welcome screen.</li>
<li>Tracked traffic, GNSS and conflict input generations.</li>
<li>Skipped radar updates when inputs stayed unchanged.</li>
<li>Bound individual traffic fields to LVGL subjects.</li>
<li>Realigned countdown labels only when sources changed.</li>
<li>Skipped unchanged labels and theme updates.</li>
<li>Reused unchanged license lists and time-zone menus.</li>
<li>Rebuilt Wi-Fi QR codes only when credentials changed.</li>
<li>Projected histories only for displayed, eligible targets.</li>
<li>Skipped empty samples and reused repeated positions.</li>
</ul></div></div></section>
<details class="method"><summary>Measurement method and builds</summary>
<p>{METHOD}</p><dl>{"".join(method_rows)}</dl>
<p>Each scene received two untimed warmups, ten timed full draws and one additional framebuffer capture. Both firmwares checked full-screen flush bounds and verified that the final timed frame and the captured frame had the same CRC. The timer ran from <code>LV_EVENT_RENDER_START</code> to <code>LV_EVENT_RENDER_READY</code>. It excludes model publication, scheduling, USB capture and physical panel transfer. <a href="https://lvgl.io/docs/open/main-modules/display/display_events">LVGL display events</a>.</p>
<p>The pictures are lossless PNG exports of the two board framebuffers. {escape(host_proof)} A pixel counts as changed if any RGB565 channel differs. Mean error averages the absolute changes in all three 8-bit channels over every pixel, divided by 255. Speed is the baseline mean divided by the current mean.</p></details>
</main><dialog aria-labelledby="viewer-title"><div class="viewer-head"><h2 id="viewer-title"></h2><button id="close" class="button" type="button">Close</button></div>
<div class="controls" role="group" aria-label="Framebuffer shown">{"".join(f'<button type="button" class="button" data-variant="{i}" aria-pressed="false">{name}</button>' for i, name in enumerate(LABELS))}</div>
<img id="large" width="800" height="480" class="viewer-image" alt=""><div class="viewer-foot"><span id="viewer-metric"></span><a id="native-png">Save PNG</a></div>
<details id="hist"><summary>Pixel difference histogram</summary><p class="hist-help">Pixels grouped by their largest absolute channel change on a scale of 0 to 255.</p><div class="histogram"></div></details>
</dialog><script id="scene-data" type="application/json">{json.dumps(metadata, ensure_ascii=False).replace("<", "&lt;")}</script><script>{JS}</script></body></html>"""
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(html, encoding="utf-8")


METHOD = (
    "The baseline reconstructs the pre-optimization renderer from commit "
    "<code>e9c2392</code>. The historical image was built from a dirty worktree. "
    "The current renderer uses the production 800 × 480 defaults. The same diagnostic fixture "
    "ran on both builds, with matching target tracks, clock, settings and a fixed bright alert phase. The measured change includes firmware and the memory settings below."
)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "root", nargs="?", type=Path, default=ROOT / "build/final-comparison"
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=ROOT / "tools/render-study/results/final-comparison.html",
    )
    arguments = parser.parse_args()
    make_report(arguments.root, arguments.output)
