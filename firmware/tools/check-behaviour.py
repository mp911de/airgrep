#!/usr/bin/env python3
"""Use the display of a fixture device and check what it does, not how it looks.

The cases are single behaviours: each names its gestures, the page in front at the end and the actions the
display must have asked for, exactly.

The page in front is read from a snapshot. check-screens.py compares the same pages with the design.
Needs Pillow.
"""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess
import sys

from PIL import Image, ImageChops

FIRMWARE = Path(__file__).resolve().parents[1]
DISPLAY = "800x480-touch"
RENDER = FIRMWARE / "utility/build/test_render"
DISPLAY_LIBRARY = FIRMWARE / f"utility/build/airgrep Utility.app/Contents/Frameworks/display-{DISPLAY}.dylib"
VARIANT = (FIRMWARE / "components/display/variants" / DISPLAY / "variant.hpp").read_text()
SIZE = tuple(int(re.search(rf"{side} = (\d+);", VARIANT).group(1)) for side in ("WIDTH", "HEIGHT"))
OUTPUT = FIRMWARE / "utility/build/behaviour"

LEFT, MIDDLE, RIGHT, BACK = "tap:100,32", "tap:400,32", "tap:700,32", "tap:30,96"
QNH, QFE, STD, SUGGESTED_QNH, SUGGESTED_QFE, UNIT = ("tap:472,188", "tap:596,188", "tap:719,188", "tap:472,256",
                                                     "tap:596,256", "tap:765,96")
AIRBORNE = "normal pressure=934.88 msl=2340"
GROUND = "normal pressure=972.56 msl=1260"
TO_INFO, LICENSES, FIRST_LICENSE = "drag:200,460,200,70", "tap:200,448", "tap:200,192"
DARK, TRACK_HISTORY, SIMPLE_SYMBOLS, CONFLICT_INDICATOR = "tap:735,453", "tap:745,157", "tap:745,221", "tap:745,285"
PLANE_SYMBOLS = "tap:640,221"
DIMMABLE, SENSOR = "normal backlight", "normal light-sensor"
AUTO_BRIGHTNESS, DIMMER, BRIGHTER, TRACK_HISTORY_BELOW = "tap:745,157", "tap:585,221", "tap:762,221", "tap:745,285"
TRACK, ZOOM_OUT, ZOOM_IN = "tap:344,104", "tap:56,440", "tap:344,440"
AUTOMATIC, TIME_ZONE, UTC_ROW, DETECTED_ROW, AFRICA, FIRST_ZONE = ("tap:340,192", "tap:200,256", "tap:200,192", "tap:200,256",
                                                                  "tap:200,352", "tap:200,192")
SWIPE_LEFT, TRAILING_ACTION = "drag:700,128,540,128", "tap:728,128"
SWIPE_RIGHT, LEADING_ACTION = "drag:500,128,660,128", "tap:470,128"
BELL, RADAR = "tap:500,144", "tap:200,300"
IDLE, IDLE_READING = "wait:12000", "wait:32000"
ALTITUDE_ROW, CALLSIGN_ROW, ICAO_ROW = "tap:600,192", "tap:600,291", "tap:600,354"
HEX = {key: f"tap:{x},{y}" for row, y in zip(("123ABC", "456DEF", "789", " 0"), (188, 268, 348, 428))
       for key, x in zip(row, (76, 204, 332, 468, 596, 724))}
HEX_DELETE, HEX_SAVE = "tap:332,428", "tap:596,428"
BEYOND_SWIPE_LEFT, BEYOND_TRAILING_ACTION = "drag:700,224,540,224", "tap:728,224"
LAST_ROW_FIRST, KEYBOARD_SAVE = "tap:49,428", "tap:712,428"

BAR = (0, 64, 400, 128)
PAGES = {
    "home": [],
    "system": [LEFT],
    "wifi": [RIGHT],
    "licenses": [LEFT, TO_INFO, LICENSES],
    "license": [LEFT, TO_INFO, LICENSES, FIRST_LICENSE],
    "icao": [LEFT, ICAO_ROW],
    "callsign": [LEFT, CALLSIGN_ROW],
    "altitude": [LEFT, ALTITUDE_ROW],
    "altimeter": [MIDDLE],
}


def typed(text):
    return [HEX[character] for character in text]


SAVED_QNH = [MIDDLE, QNH] + typed("1018") + [HEX_SAVE]


MUTE = [SWIPE_LEFT, TRAILING_ACTION]
CASES = [
    ("swipe and tap mutes", "advisory", MUTE, "home", ["mute DDE4A1"]),
    ("swipe alone mutes nothing", "advisory", [SWIPE_LEFT], "home", []),
    ("tap elsewhere closes the row", "advisory", [SWIPE_LEFT, RADAR, TRAILING_ACTION], "home", []),
    ("idle closes the row", "advisory", [SWIPE_LEFT, IDLE, TRAILING_ACTION], "home", []),
    ("bell ends the mute", "advisory", MUTE + [BELL], "home", ["mute DDE4A1", "unmute DDE4A1"]),
    ("swipe and tap ends the mute", "advisory", MUTE + [SWIPE_LEFT, TRAILING_ACTION], "home",
     ["mute DDE4A1", "unmute DDE4A1"]),
    ("swipe and tap sets own ship", "own-ship no-own-ship", [SWIPE_RIGHT, LEADING_ACTION], "home", ["set_own_ship 3D2A7F"]),
    ("no own ship on another target", "normal", [SWIPE_RIGHT, LEADING_ACTION], "home", []),
    ("theme", "normal", [LEFT, DARK], None, ["set_theme 1"]),
    ("track history", "normal", [LEFT, TO_INFO, TRACK_HISTORY], "system", ["set_track_history 1"]),
    ("simple symbols", "normal", [LEFT, TO_INFO, SIMPLE_SYMBOLS], "system", ["set_symbol_style 1"]),
    ("the chosen symbols again", "normal", [LEFT, TO_INFO, PLANE_SYMBOLS], "system", []),
    ("plane symbols", "normal simple-symbols", [LEFT, TO_INFO, PLANE_SYMBOLS], "system", ["set_symbol_style 0"]),
    ("conflict indicator", "normal", [LEFT, TO_INFO, CONFLICT_INDICATOR], "system", ["set_conflict_indicator 1"]),
    ("conflict indicator off", "normal conflict-indicator", [LEFT, TO_INFO, CONFLICT_INDICATOR], "system",
     ["set_conflict_indicator 0"]),
    ("brighter", f"{SENSOR} brightness=5", [LEFT, TO_INFO, BRIGHTER], "system", ["set_brightness_step 6"]),
    ("dimmer", f"{SENSOR} brightness=5", [LEFT, TO_INFO, DIMMER], "system", ["set_brightness_step 4"]),
    ("brighter stops at step 10", f"{SENSOR} brightness=9", [LEFT, TO_INFO, BRIGHTER, BRIGHTER], "system",
     ["set_brightness_step 10"]),
    ("dimmer stops at step 1", f"{SENSOR} brightness=2", [LEFT, TO_INFO, DIMMER, DIMMER], "system",
     ["set_brightness_step 1"]),
    ("the edge of the row is the plus", f"{SENSOR} brightness=5", [LEFT, TO_INFO, "tap:762,191"], "system",
     ["set_brightness_step 6"]),
    ("automatic brightness", f"{SENSOR} brightness=5", [LEFT, TO_INFO, AUTO_BRIGHTNESS], "system",
     ["set_brightness_mode 1"]),
    ("automatic brightness off", f"{SENSOR} auto-brightness=5", [LEFT, TO_INFO, AUTO_BRIGHTNESS], "system",
     ["set_brightness_mode 0"]),
    ("automatic is moved from its own step", f"{SENSOR} brightness=9 auto-brightness=5", [LEFT, TO_INFO, DIMMER], "system",
     ["set_brightness_step 4"]),
    ("no automatic row without a light sensor", f"{DIMMABLE} brightness=3", [LEFT, TO_INFO, "tap:762,157"], "system",
     ["set_brightness_step 4"]),
    ("track history below the brightness rows", SENSOR, [LEFT, TO_INFO, TRACK_HISTORY_BELOW], "system",
     ["set_track_history 1"]),
    ("track button", "normal", [TRACK], None, ["set_track_history 1"]),
    ("time zone row is display only", "normal", [LEFT, TIME_ZONE], "system", []),
    ("automatic off", "normal", [LEFT, AUTOMATIC], None, ["set_time_zone_automatic 0"]),
    ("automatic off and on", "normal", [LEFT, AUTOMATIC, AUTOMATIC], "system",
     ["set_time_zone_automatic 0", "set_time_zone_automatic 1"]),
    ("pick UTC", "normal", [LEFT, AUTOMATIC, TIME_ZONE, UTC_ROW], None, ["set_time_zone_automatic 0", "set_time_zone UTC"]),
    ("nothing detected takes no tap", "no-fix", [LEFT, AUTOMATIC, TIME_ZONE, DETECTED_ROW, BACK], None,
     ["set_time_zone_automatic 0"]),
    ("pick a zone of a region", "normal", [LEFT, AUTOMATIC, TIME_ZONE, AFRICA, FIRST_ZONE], None,
     ["set_time_zone_automatic 0", "set_time_zone Africa/Abidjan"]),
    ("region and back twice", "normal", [LEFT, AUTOMATIC, TIME_ZONE, AFRICA, BACK, BACK, AUTOMATIC], "system",
     ["set_time_zone_automatic 0", "set_time_zone_automatic 1"]),
    ("track button twice", "normal", [TRACK, TRACK], "home", ["set_track_history 1", "set_track_history 0"]),
    ("zoom out", "normal", [ZOOM_OUT], None, ["set_radar_range 8"]),
    ("zoom in stops at the nearest range", "normal", [ZOOM_IN, ZOOM_IN], None, ["set_radar_range 2"]),
    ("zoom out and in", "normal", [ZOOM_OUT, ZOOM_IN], "home", ["set_radar_range 8", "set_radar_range 4"]),
    ("header left from System returns home", "normal", [LEFT, LEFT], "home", []),
    ("header right from System returns home", "normal", [LEFT, RIGHT], "home", []),
    ("back from System returns home", "normal", [LEFT, BACK], "home", []),
    ("header right opens Wi-Fi and Battery", "normal", [RIGHT], "wifi", []),
    ("header left from Wi-Fi and Battery returns home", "normal", [RIGHT, LEFT], "home", []),
    ("header right from Wi-Fi and Battery returns home", "normal", [RIGHT, RIGHT], "home", []),
    ("back from Wi-Fi and Battery returns home", "normal", [RIGHT, BACK], "home", []),
    ("the radar under the back position opens nothing", "normal", [BACK, BACK], "home", []),
    ("header left opens System after a tap on the radar", "normal", [BACK, LEFT], "system", []),
    ("header right opens Wi-Fi and Battery after a tap on the radar", "normal", [BACK, RIGHT], "wifi", []),
    ("licenses and back", "normal", PAGES["licenses"] + [BACK], "system", []),
    ("licenses twice", "normal", PAGES["licenses"] + [BACK, LICENSES], "licenses", []),
    ("license and back", "normal", PAGES["license"] + [BACK], "licenses", []),
    ("license title goes back one level", "normal", PAGES["license"] + ["tap:100,96"], "licenses", []),
    ("wifi back row reaches the far edge", "normal", [RIGHT, "tap:799,96"], "home", []),
    ("altitude field goes back", "normal", PAGES["altitude"] + ["tap:740,96"], "system", []),
    ("license twice", "normal", PAGES["license"] + [BACK, FIRST_LICENSE], "license", []),
    ("license and back to system", "normal", PAGES["license"] + [BACK, BACK], "system", []),
    ("license and back to home", "normal", PAGES["license"] + [BACK, BACK, BACK], "home", []),
    ("header left from license returns home", "normal", PAGES["license"] + [LEFT], "home", []),
    ("header right from license returns home", "normal", PAGES["license"] + [RIGHT], "home", []),
    ("header opens its page after the return", "normal", PAGES["license"] + [RIGHT, LEFT], "system", []),
    ("idle returns home", "normal", [LEFT, IDLE], "home", []),
    ("idle returns home from wifi", "normal", [RIGHT, IDLE], "home", []),
    ("licenses stay longer", "normal", PAGES["licenses"] + [IDLE], "licenses", []),
    ("idle returns home from licenses", "normal", PAGES["licenses"] + [IDLE_READING], "home", []),
    ("idle returns home from license", "normal", PAGES["license"] + [IDLE_READING], "home", []),
    ("address entry stays longer", "normal", PAGES["icao"] + [IDLE], "icao", []),
    ("idle returns home from address entry", "normal", PAGES["icao"] + [IDLE_READING], "home", []),
    ("idle returns home from callsign entry", "normal", PAGES["callsign"] + [IDLE_READING], "home", []),
    ("address typed and saved", "normal", PAGES["icao"] + typed("3C65A9") + [HEX_SAVE], "system", ["set_own_ship 3C65A9"]),
    ("back drops the address", "normal", PAGES["icao"] + typed("3C65A9") + [BACK], "system", []),
    ("five characters are not saved", "normal", PAGES["icao"] + typed("3C65A") + [HEX_SAVE], "icao", []),
    ("the stored address is not saved again", "normal", PAGES["icao"] + [HEX_SAVE], "icao", []),
    ("a seventh character is ignored", "normal", PAGES["icao"] + typed("3C65A91") + [HEX_SAVE], "system",
     ["set_own_ship 3C65A9"]),
    ("delete removes the last character", "normal", PAGES["icao"] + typed("3C65A9") + [HEX_DELETE] + typed("8") + [HEX_SAVE],
     "system", ["set_own_ship 3C65A8"]),
    ("delete first empties the field, save removes the address", "normal", PAGES["icao"] + [HEX_DELETE, HEX_SAVE], "system",
     ["set_own_ship none"]),
    ("nothing to remove without an address", "normal no-own-ship", PAGES["icao"] + [HEX_DELETE, HEX_SAVE], "icao", []),
    ("a draft does not survive back", "normal", PAGES["icao"] + typed("3C65A9") + [BACK, ICAO_ROW, HEX_SAVE], "icao", []),
    ("callsign typed and saved", "normal", PAGES["callsign"] + [LAST_ROW_FIRST, KEYBOARD_SAVE], "system",
     ["set_own_callsign Z"]),
    ("german keyboard", "normal language=de", PAGES["callsign"] + [LAST_ROW_FIRST, KEYBOARD_SAVE], "system",
     ["set_own_callsign Y"]),
    ("altitude typed and saved", "normal", PAGES["altitude"] + typed("2700") + [HEX_SAVE], "system", ["set_altitude_filter 2700"]),
    ("a fifth digit of the altitude is ignored", "normal", PAGES["altitude"] + typed("99991") + [HEX_SAVE], "system",
     ["set_altitude_filter 9999"]),
    ("zero switches the altitude filter off", "normal", PAGES["altitude"] + typed("0") + [HEX_SAVE], "system",
     ["set_altitude_filter 0"]),
    ("a number has no leading zero", "normal", PAGES["altitude"] + typed("0300") + [HEX_SAVE], "system",
     ["set_altitude_filter 300"]),
    ("zeros before the stored number are not saved", "normal altitude-filter=3000", PAGES["altitude"] + typed("003000") + [HEX_SAVE], "altitude", []),
    ("the stored number is not saved again", "normal", PAGES["altitude"] + [HEX_SAVE], "altitude", []),
    ("a number that was typed again is not saved", "normal altitude-filter=3000", PAGES["altitude"] + typed("3000") + [HEX_SAVE], "altitude", []),
    ("no number is not saved", "normal", PAGES["altitude"] + [HEX_DELETE, HEX_SAVE], "altitude", []),
    ("back drops the number", "normal", PAGES["altitude"] + typed("5") + [BACK], "system", []),
    ("number entry stays longer", "normal", PAGES["altitude"] + [IDLE], "altitude", []),
    ("idle returns home from number entry", "normal", PAGES["altitude"] + [IDLE_READING], "home", []),
    ("the middle of the header opens the Altimeter", "normal", [MIDDLE], "altimeter", []),
    ("the middle of the header opens it without a barometer", "normal no-barometer", [MIDDLE], "altimeter", []),
    ("header left from the Altimeter returns home", "normal", [MIDDLE, LEFT], "home", []),
    ("header middle from System returns home", "normal", [LEFT, MIDDLE], "home", []),
    ("back from the Altimeter returns home", "normal", [MIDDLE, BACK], "home", []),
    ("a setting typed and saved returns home", AIRBORNE, [MIDDLE, QNH] + typed("1018") + [HEX_SAVE], "home", ['set_altimeter 0 1018 0']),
    ("three digits in hPa are saved", AIRBORNE, [MIDDLE, QNH] + typed("990") + [HEX_SAVE], "home",
     ['set_altimeter 0 990 0']),
    ("a setting below 750 hPa is not saved", AIRBORNE, [MIDDLE, QNH] + typed("749") + [HEX_SAVE], "altimeter", []),
    ("a setting above 1099 hPa is not saved", AIRBORNE, [MIDDLE, QNH] + typed("1100") + [HEX_SAVE], "altimeter", []),
    ("two digits are not saved", AIRBORNE, [MIDDLE, QNH] + typed("99") + [HEX_SAVE], "altimeter", []),
    ("four digits in inHg are saved", f"{AIRBORNE} inhg", [MIDDLE, QNH] + typed("3006") + [HEX_SAVE], "home",
     ['set_altimeter 0 3006 1']),
    ("three digits in inHg are not saved", f"{AIRBORNE} inhg", [MIDDLE, QNH] + typed("300") + [HEX_SAVE], "altimeter",
     []),
    ("a setting below 22.15 inHg is not saved", f"{AIRBORNE} inhg", [MIDDLE, QNH] + typed("2214") + [HEX_SAVE],
     "altimeter", []),
    ("a setting above 32.50 inHg is not saved", f"{AIRBORNE} inhg", [MIDDLE, QNH] + typed("3251") + [HEX_SAVE],
     "altimeter", []),
    ("STD in use is saved again", AIRBORNE, [MIDDLE, STD, HEX_SAVE], "home", ['set_altimeter 2 none']),
    ("QNH without a setting is not saved", AIRBORNE, [MIDDLE, QNH, HEX_SAVE], "altimeter", []),
    ("a setting saved earlier saves at once", AIRBORNE, SAVED_QNH + [MIDDLE, HEX_SAVE], "home", ['set_altimeter 0 1018 0'] * 2),
    ("an invalid draft is not saved over a setting", AIRBORNE, SAVED_QNH + [MIDDLE] + typed("749") + [HEX_SAVE],
     "altimeter", ['set_altimeter 0 1018 0']),
    ("STD and Save return home", AIRBORNE, SAVED_QNH + [MIDDLE, STD, HEX_SAVE], "home",
     ['set_altimeter 0 1018 0', 'set_altimeter 2 1018 0']),
    ("a suggestion below 1000 hPa is saved", GROUND, [MIDDLE, QFE, SUGGESTED_QFE, HEX_SAVE], "home",
     ['set_altimeter 1 972 0']),
    ("a mode picks at once", AIRBORNE, [MIDDLE, QFE, STD, QNH], "altimeter", []),
    ("the unit switches to inHg", AIRBORNE, [MIDDLE, UNIT], "altimeter", ["set_pressure_unit 1"]),
    ("the unit switches back to hPa", f"{AIRBORNE} inhg", [MIDDLE, UNIT], "altimeter", ["set_pressure_unit 0"]),
    ("the Altimeter stays longer", AIRBORNE, [MIDDLE, IDLE], "altimeter", []),
    ("idle returns home from the Altimeter", AIRBORNE, [MIDDLE, IDLE_READING], "home", []),
    ("a row below the band mutes its target", "normal range=2", [BEYOND_SWIPE_LEFT, BEYOND_TRAILING_ACTION], None,
     ["mute DD9F31"]),
]

MANUAL = "normal zone=Europe/Berlin"
NEXT_SECOND = "device:1000"
SAME = [
    ("the track button shows the tracks", ("normal", [TRACK]), ("normal tracks", []), ("normal", [])),
    ("the track button hides the tracks", ("normal tracks", [TRACK]), ("normal", []), ("normal tracks", [])),
    ("the control shows the simple symbols", ("normal", [LEFT, TO_INFO, SIMPLE_SYMBOLS, BACK]),
     ("normal simple-symbols", []), ("normal", [])),
    ("the switch shows the Bands", ("preventive", [LEFT, TO_INFO, CONFLICT_INDICATOR, BACK, NEXT_SECOND]),
     ("preventive conflict-indicator", [NEXT_SECOND]), ("preventive", [NEXT_SECOND])),
    ("the switch hides the Bands", ("preventive conflict-indicator", [LEFT, TO_INFO, CONFLICT_INDICATOR, BACK]),
     ("preventive", []), ("preventive conflict-indicator", [])),
    ("plus shows the next step", (f"{SENSOR} brightness=5", [LEFT, TO_INFO, BRIGHTER]),
     (f"{SENSOR} brightness=6", [LEFT, TO_INFO]), (f"{SENSOR} brightness=5", [LEFT, TO_INFO])),
    ("the switch shows automatic at its own step", (f"{SENSOR} brightness=3", [LEFT, TO_INFO, AUTO_BRIGHTNESS]),
     (f"{SENSOR} auto-brightness=5", [LEFT, TO_INFO]), (f"{SENSOR} brightness=3", [LEFT, TO_INFO])),
    ("zoom in reaches 2 NM", ("normal tracks", [ZOOM_IN]), ("normal tracks range=2", []), ("normal tracks", [])),
    ("zoom out twice reaches 16 NM", ("busy tracks", [ZOOM_OUT, ZOOM_OUT]), ("busy tracks range=16", []),
     ("busy tracks", [])),
    ("zoom out stops at 32 NM", ("busy tracks range=32", [ZOOM_OUT]), ("busy tracks range=32", [])),
    ("swipe and tap shows the target muted", ("advisory", MUTE), ("advisory", MUTE + [BELL] + MUTE), ("advisory", [])),
    ("the bell shows the target as before", ("advisory", MUTE + [BELL]), ("advisory", []), ("advisory", MUTE)),
    ("automatic off keeps the zone in use", ("normal", [LEFT, AUTOMATIC]), (MANUAL, [LEFT]), ("normal", [LEFT])),
    ("automatic off holds over a restart of the device", ("normal", [LEFT, AUTOMATIC, "restart"]), (MANUAL, [LEFT]),
     ("normal", [LEFT])),
    ("time zone and back leaves System as it was", (MANUAL, [LEFT, TIME_ZONE, BACK]), (MANUAL, [LEFT])),
    ("altitude and back leaves System as it was", ("normal", PAGES["altitude"] + [BACK]), ("normal", [LEFT])),
    ("license and back twice rests where System was scrolled to", ("normal", PAGES["license"] + [BACK, BACK]),
     ("normal", [LEFT, TO_INFO])),
    ("a setting under a mode is typed", (AIRBORNE, [MIDDLE, QNH, SUGGESTED_QFE]),
     (AIRBORNE, [MIDDLE, QNH] + typed("934")), (AIRBORNE, [MIDDLE, QNH])),
    ("a suggestion below 1000 hPa fills three digits", (GROUND, [MIDDLE, QFE, SUGGESTED_QFE]),
     (GROUND, [MIDDLE, QFE] + typed("972")), (GROUND, [MIDDLE, QFE])),
    ("STD takes no key", (AIRBORNE, [MIDDLE] + typed("1018")), (AIRBORNE, [MIDDLE])),
    ("a draft holds over STD and back", (AIRBORNE, [MIDDLE, QNH] + typed("1018") + [STD, QNH]),
     (AIRBORNE, [MIDDLE, QNH] + typed("1018")), (AIRBORNE, [MIDDLE, QNH])),
    ("a draft holds over QFE and back", (AIRBORNE, [MIDDLE, QNH] + typed("1018") + [QFE, QNH]),
     (AIRBORNE, [MIDDLE, QNH] + typed("1018")), (AIRBORNE, [MIDDLE, QNH])),
    ("a setting holds over STD and back", (AIRBORNE, SAVED_QNH + [MIDDLE, STD, QNH]), (AIRBORNE, SAVED_QNH + [MIDDLE]),
     (AIRBORNE, [MIDDLE, QNH])),
    ("a setting switched to QFE is saved as QFE", (AIRBORNE, SAVED_QNH + [MIDDLE, QFE, HEX_SAVE]),
     (AIRBORNE, [MIDDLE, QFE] + typed("1018") + [HEX_SAVE]), (AIRBORNE, SAVED_QNH)),
    ("STD and Save show the flight level", (AIRBORNE, SAVED_QNH + [MIDDLE, STD, HEX_SAVE]), (AIRBORNE, []),
     (AIRBORNE, SAVED_QNH)),
    ("another unit keeps the setting", (AIRBORNE, SAVED_QNH + [MIDDLE, UNIT]),
     (f"{AIRBORNE} inhg", [MIDDLE, QNH] + typed("3006") + [HEX_SAVE, MIDDLE]),
     (AIRBORNE, SAVED_QNH + [MIDDLE])),
    ("a saved setting shows in the header", (AIRBORNE, [MIDDLE, QNH, SUGGESTED_QNH, HEX_SAVE]),
     (AIRBORNE, [MIDDLE, QNH] + typed("1018") + [HEX_SAVE]), (AIRBORNE, [])),
    ("the unit holds over a restart of the device", (AIRBORNE, [MIDDLE, UNIT, "restart"]),
     (f"{AIRBORNE} inhg", [MIDDLE]), (AIRBORNE, [MIDDLE])),
    ("System opens at its top", ("normal", [LEFT, TO_INFO, LEFT, LEFT]), ("normal", [LEFT]), ("normal", [LEFT, TO_INFO])),
]
STRIPS = ((0, 64, 16, 480), (384, 64, 400, 480))
RADAR_BOX = (16, 64, 384, 480)
WARNING = "conflict tracks range=2"


def run(name, gestures, fixture="normal"):
    """Picture after the gestures and the actions the display was asked for."""
    target = OUTPUT / f"{name.replace(' ', '-').replace(',', '')}.bgrx"
    options = [option for gesture in gestures for option in ("--do", gesture)]
    output = subprocess.run([RENDER, DISPLAY_LIBRARY, fixture, target, *options], check=True, capture_output=True,
                            text=True).stdout
    actions = [line.removeprefix("asked ") for line in output.splitlines() if line.startswith("asked ")]
    return Image.frombuffer("RGB", SIZE, target.read_bytes(), "raw", "BGRX"), actions


def same(a, b, box=None):
    return ImageChops.difference(a.crop(box), b.crop(box)).getbbox() is None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.parse_args()
    OUTPUT.mkdir(parents=True, exist_ok=True)
    reference = {page: run(page, gestures)[0] for page, gestures in PAGES.items()}

    def case(entry):
        name, fixture, gestures, page, actions = entry
        image, asked = run(name, gestures, fixture)
        front = [known for known in PAGES if same(image, reference[known], BAR)]
        wrong = []
        if page and front != [page]:
            wrong.append(f"expected {page}, in front {front or 'unknown'}")
        if asked != actions:
            wrong.append(f"expected actions {actions}, got {asked}")
        return name, ", ".join(wrong) or None

    def one_picture(entry):
        name, *ways = entry
        first, second, *before = (run(f"{name} {side}", gestures, fixture)[0]
                                  for side, (fixture, gestures) in zip("abc", ways))
        if not same(first, second):
            return name, "the two ways show two pictures"
        return name, "the state before shows the same picture" if before and same(first, before[0]) else None

    def bars_for_tapes():
        with_bands, without = (run(f"warning {side}", [], fixture)[0]
                               for side, fixture in (("bands", f"{WARNING} conflict-indicator"), ("bars", WARNING)))
        if not all(same(with_bands, without, strip) for strip in STRIPS):
            return "the strips differ from those of the warning without Bands"
        return "the wedges are gone" if same(with_bands, without, RADAR_BOX) else None

    with ThreadPoolExecutor(8) as pool:
        cases = list(pool.map(case, CASES))
        pictures = list(pool.map(one_picture, SAME))
    pictures.append(("an alert takes the place of the tapes alone", bars_for_tapes()))
    for name, wrong in cases + pictures:
        if wrong:
            print(f"FAIL {name}: {wrong}")
    print(f"cases: {sum(not wrong for _, wrong in cases)} of {len(cases)} behave as expected")
    print(f"same: {sum(not wrong for _, wrong in pictures)} of {len(pictures)} pairs of ways show one picture")
    return 1 if any(wrong for _, wrong in cases + pictures) else 0


if __name__ == "__main__":
    sys.exit(main())
