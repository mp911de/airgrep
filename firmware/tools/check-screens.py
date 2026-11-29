#!/usr/bin/env python3
"""Render every designed screen with test_render, through a fixture device, and compare it with its design image.

A screen is here because the design has a picture of it. A state that changes a value, a symbol or a text
has none: check-behaviour.py holds those cases.

The renders go to a folder of the display's name below utility/build/screens/, each with a -diff image that marks what misses the tolerance
and a -delta image, design minus render, that is black where the two agree. A screen that misses its target
gets one -compared image to look at: design, display and difference side by side, each named.
Exit code 1 when a screen misses the target. Needs Pillow.

--display names the display, the first one without it. Screens named after the options are the only ones compared.
"""

import argparse
from collections import namedtuple
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess
import sys

from PIL import Image, ImageDraw

FIRMWARE = Path(__file__).resolve().parents[1]
VARIANTS = FIRMWARE / "components/display/variants"
DISPLAYS = sorted(folder.name for folder in VARIANTS.iterdir() if (folder / "sources.cmake").exists())
# The stage of a display is 480 points high and as wide as that makes it.
STAGE_POINTS = 480
RENDER = FIRMWARE / "utility/build/test_render"
# A finger is placed in points. An x below zero counts from the right edge: the table and the right half of the
# header and of a page keep their distance to it when the stage is wider.
# The System page scrolls 360 points: this drag passes its end, so every run rests on the end.
TO_END = "drag:200,460,200,70"
# A tap on the left half of the header opens System, on the right half Wi-Fi and Battery.
SYSTEM, WIFI = ["--do", "tap:100,32"], ["--do", "tap:-100,32"]
TO_TIME_ZONE = [*SYSTEM, "--do", "tap:200,256"]
# System scrolled by 262 points, so that five rows of DISPLAY end at the edge. The finger stays down.
TO_DISPLAY = [*SYSTEM, "--do", "hold:200,460,200,198"]
# The Time zone row opens its page only for a zone chosen by hand.
BERLIN_BY_HAND = "normal zone=Europe/Berlin"
CONFLICT = "conflict tracks range=2"
Screen = namedtuple("Screen", "fixture options")
SCREENS = {
    "1-home": Screen("normal", []),
    "2-home-alert": Screen("alert", []),
    "3-home-no-gps-fix": Screen("no-fix", []),
    "4-system": Screen("normal", SYSTEM),
    "5-wifi-battery": Screen("normal", WIFI),
    # Past the end of the table. The finger stays down: the indicator shows only then.
    "6-home-scrolled": Screen("normal", ["--do", "hold:-200,440,-200,100"]),
    "7-home-swipe-mute": Screen("advisory", ["--do", "drag:-100,128,-260,128"]),
    "8-home-swipe-ownship": Screen("own-ship no-own-ship", ["--do", "drag:-300,128,-140,128"]),
    # Past the end of the sheet, so every run rests on the end.
    "9-system-info": Screen("normal", [*SYSTEM, "--do", "hold:200,460,200,70"]),
    "10-licenses": Screen("normal", [*SYSTEM, "--do", TO_END, "--do", "tap:200,448"]),
    "11-license-text": Screen("normal", [*SYSTEM, "--do", TO_END, "--do", "tap:200,448", "--do", "tap:200,192"]),
    "12-icao-address": Screen("normal", [*SYSTEM, "--do", "tap:-200,354"]),
    "13-callsign": Screen("normal", [*SYSTEM, "--do", "tap:-200,291"]),
    "14-startup": Screen("normal", ["--startup"]),
    "15-charger": Screen("charging", []),
    "16-time-zone": Screen(BERLIN_BY_HAND, TO_TIME_ZONE),
    # America, whose zones have the longest names, scrolled into them.
    "17-time-zone-america": Screen(BERLIN_BY_HAND, [*TO_TIME_ZONE, "--do", "tap:200,416", "--do", "hold:200,440,200,248"]),
    "18-home-tracks": Screen("normal tracks", []),
    "19-home-range-16-busy": Screen("busy tracks range=16", []),
    # A device that had a fix and lost it: the zone it detected holds. Screen 3 never had one and shows UTC.
    "20-system-causes": Screen("causes", ["--do", "gnss:normal", "--do", "gnss:causes", *SYSTEM]),
    "21-altitude": Screen("normal", [*SYSTEM, "--do", "tap:-200,192"]),
    "22-home-beyond": Screen("beyond tracks range=2", []),
    "23-home-conflict": Screen(CONFLICT, []),
    "24-home-simple": Screen("normal tracks simple-symbols", []),
    # A display with a backlight to dim and a light sensor.
    "25-system-brightness": Screen("normal light-sensor brightness=10", TO_DISPLAY),
    "26-system-brightness-auto": Screen("normal light-sensor auto-brightness=5", TO_DISPLAY),
    "27-system-brightness-dim": Screen("normal light-sensor auto-brightness=2", TO_DISPLAY),
    # Rows 1 and 3, D-EFGH of FLARM and N172SP of ADS-B: each swiped left, then a tap on Mute.
    "28-home-muted": Screen("normal", ["--do", "drag:-100,128,-260,128", "--do", "tap:-72,128",
                                       "--do", "drag:-100,256,-260,256", "--do", "tap:-72,256"]),
    # The Bands of the Conflict Indicator, docs/ui-design/guidance-bands.md. The design shows the Bands the sketch
    # states for each picture, the display those of the conflict engine. With the switch off Home shows none of them.
    "bands-0-off": Screen(CONFLICT, []),
    "bands-1-preventive": Screen("preventive tracks conflict-indicator", []),
    "bands-2-corrective": Screen("corrective tracks conflict-indicator", []),
    "bands-3-warning": Screen(f"{CONFLICT} conflict-indicator", []),
    "bands-4-recovery": Screen("recovery tracks conflict-indicator", []),
    # The switch in DISPLAY, on a display without a backlight to dim, and the same rows in German.
    "bands-5-settings": Screen("normal conflict-indicator", TO_DISPLAY),
    "bands-6-settings-de": Screen("normal conflict-indicator language=de", TO_DISPLAY),
}
# The themes differ in the values of their tokens and in nothing else. Home with an alert and System show every
# token in dark. The fill of a wedge is stronger in dark, so the Bands are compared in both themes.
DARK = ("2-home-alert", "4-system", "bands-0-off", "bands-1-preventive", "bands-2-corrective", "bands-3-warning",
        "bands-4-recovery", "bands-5-settings", "bands-6-settings-de", "28-home-muted")
# Charger mode is dark whatever the theme setting says, so it has no light design. Dimmed for the night is designed in
# dark alone.
DARK_ONLY = ("15-charger", "27-system-brightness-dim")


class Display:
    def __init__(self, name):
        self.name = name
        variant = (VARIANTS / name / "variant.hpp").read_text()
        self.width, self.height = (int(re.search(rf"{side} = (\d+);", variant).group(1)) for side in ("WIDTH", "HEIGHT"))
        self.scale = self.height / STAGE_POINTS
        self.design = FIRMWARE.parent / "docs/ui-design/screens" / name
        self.output = FIRMWARE / "utility/build/screens" / name
        self.library = FIRMWARE / "utility/build/airgrep Utility.app/Contents/Frameworks" / f"display-{name}.dylib"

    def pixels(self, asked):
        """What the display is asked to do, with each place of a finger in the pixels of this display."""
        gesture, colon, places = asked.partition(":")
        if gesture not in ("tap", "drag", "hold"):
            return asked
        points = [int(value) for value in places.split(",")]
        pixels = [round(value * self.scale) + (self.width if value < 0 and place % 2 == 0 else 0)
                  for place, value in enumerate(points)]
        return gesture + colon + ",".join(str(value) for value in pixels)

    def compared(self, theme, name):
        """One picture of a failed screen that says which part is which."""
        parts = (("1 DESIGN, from the sketch", self.design / f"{theme}-{name}.png"),
                 ("2 DISPLAY", self.output / f"{theme}-{name}.png"),
                 ("3 DIFFERENCE, in magenta", self.output / f"{theme}-{name}-diff.png"))
        images = [Image.open(path).convert("RGB") for _, path in parts]
        width, bar, gap = images[0].width, 28, 16
        sheet = Image.new("RGB", (len(images) * (width + gap) - gap, images[0].height + bar), "#202020")
        for place, ((label, _), image) in enumerate(zip(parts, images)):
            ImageDraw.Draw(sheet).text((place * (width + gap) + 8, 8), label, fill="white")
            sheet.paste(image, (place * (width + gap), bar))
        target = self.output / f"{theme}-{name}-compared.png"
        sheet.save(target)
        return target

    def check(self, theme, name):
        screen = SCREENS[name]
        render = self.output / f"{theme}-{name}.png"
        raw = render.with_suffix(".bgrx")
        rendered = subprocess.run([RENDER, self.library, screen.fixture + (" dark" if theme == "dark" else ""), raw,
                                   *(self.pixels(word) for word in screen.options)], capture_output=True, text=True)
        if rendered.returncode:
            print(f"{theme}-{name}: no render, {(rendered.stderr or rendered.stdout).strip()}")
            return False
        Image.frombuffer("RGB", (self.width, self.height), raw.read_bytes(), "raw", "BGRX").save(render)
        raw.unlink()
        compare = [FIRMWARE / "tools/compare-screens.py", self.design / f"{theme}-{name}.png", render,
                   "--diff", self.output / f"{theme}-{name}-diff.png", "--delta", self.output / f"{theme}-{name}-delta.png"]
        result = subprocess.run(compare, capture_output=True, text=True)
        look = f"\n  look at {self.compared(theme, name)}" if result.returncode == 1 else ""
        print(f"{theme}-{name}: {result.stdout.strip()}{look}")
        return result.returncode == 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--display", choices=DISPLAYS, default=DISPLAYS[0])
    parser.add_argument("screens", nargs="*", metavar="screen", help="compare these only, as 15-charger")
    args = parser.parse_args()
    if unknown := set(args.screens) - set(SCREENS):
        parser.error(f"no such screen: {', '.join(sorted(unknown))}")
    display = Display(args.display)
    display.output.mkdir(parents=True, exist_ok=True)
    names = [name for name in SCREENS if name in args.screens or not args.screens]
    checks = [("light", name) for name in names if name not in DARK_ONLY]
    checks += [("dark", name) for name in DARK + DARK_ONLY if name in names]
    with ThreadPoolExecutor(8) as pool:
        passed = list(pool.map(lambda entry: display.check(*entry), checks))
    left_out = f", {len(SCREENS) - len(names)} screens not asked for" if args.screens else ""
    print(f"{args.display}: {sum(passed)} of {len(passed)} pass{left_out}")
    return 0 if all(passed) else 1


if __name__ == "__main__":
    sys.exit(main())
