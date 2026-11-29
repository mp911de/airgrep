#!/usr/bin/env python3
"""One display per image: a build holds the fonts and the images of its own display and of no other.

    tools/check-one-display.py                  the display libraries of utility/build
    tools/check-one-display.py --build DIR      a firmware build, as build/p4+rpi-1280x720-touch

What a build compiled comes from its compile_commands.json, which names every source by its path. What a file is
comes from its content, not from the folder that the build put it in:

  font    its pixel size is the point size in the name of its font file times the pixels of a point on this
          display, and the font file is made for that pixel size
  image   as wide and as high as the PNG that globals.xml names for the target of this display, and as the box
          that images/manifest.json holds for this display

A firmware build has a map, which names what was linked: every font and image of the target of its display. A display
without the LVGL project, or a build without a display, compiles and links no font and no image of any display.
Exit code 1 on a finding.
"""

import argparse
import json
from pathlib import Path
import re
import struct
import sys

FIRMWARE = Path(__file__).resolve().parents[1]
DISPLAY = FIRMWARE / "components/display"
UI = DISPLAY / "ui"
# Points in the height of every stage.
STAGE_POINTS = 480
# Font units of one pixel in a font file of fonts/tabular.py.
PIXEL = 64
DATA_SOURCE = {kind: re.compile(rf"/{kind}/([^/]+/)?[^/]+_data\.c$") for kind in ("fonts", "images")}
# The sections of a map that take room in the image. The others are for a debugger.
IMAGE_SECTIONS = (".rodata", ".srodata", ".text", ".literal", ".data", ".sdata")


def variants():
    """Each display with a user interface: its target in ui/project.xml and the pixels of a point."""
    found = {}
    for folder in sorted((DISPLAY / "variants").iterdir()):
        sources = folder / "sources.cmake"
        target = re.search(r"set\(ui_target (\w+)\)", sources.read_text()) if sources.exists() else None
        if target:
            height = int(re.search(r"HEIGHT = (\d+);", (folder / "variant.hpp").read_text()).group(1))
            found[folder.name] = (target.group(1), height / STAGE_POINTS)
    return found


def blocks(target, kind, tag):
    """The attributes of every <tag> in the <kind> blocks of this target in globals.xml, by name."""
    entries = {}
    for targets, body in re.findall(rf'<{kind} if_target="([^"]+)">(.*?)</{kind}>', (UI / "globals.xml").read_text(), re.S):
        if target in targets.split("|"):
            for attributes in re.findall(rf"<{tag} ([^>]*)>", body):
                field = dict(re.findall(r'(\w+)="([^"]*)"', attributes))
                entries.setdefault(field["name"], field)
    return entries


def units_per_em(font):
    data = font.read_bytes()
    for record in range(struct.unpack_from(">H", data, 4)[0]):
        tag, _, offset, _ = struct.unpack_from(">4sIII", data, 12 + 16 * record)
        if tag == b"head":
            return struct.unpack_from(">H", data, offset + 18)[0]
    raise ValueError(f"{font} has no head table")


def png_size(png):
    return struct.unpack_from(">II", png.read_bytes(), 16)


def compiled(build):
    """The compile commands of each display in this build, and the chip it is built for, or host."""
    commands = json.loads((build / "compile_commands.json").read_text())
    for command in commands:
        command["path"] = Path(command["directory"], command["file"]).resolve()
        command["object"] = Path(command["directory"], command["output"])
    config = build / "sdkconfig"
    if not config.exists():
        return "host", {display: [command for command in commands
                                  if f"/CMakeFiles/{display}-objects.dir/" in str(command["object"])]
                        for display in sorted(path.name for path in (DISPLAY / "variants").iterdir() if path.is_dir())}
    text = config.read_text()
    display = re.search(r'^CONFIG_AIRGREP_DISPLAY="([^"]*)"', text, re.M).group(1)
    chip = re.search(r'^CONFIG_IDF_TARGET="([^"]*)"', text, re.M).group(1)
    return chip, {display: [command for command in commands if "/esp-idf/display/" in str(command["object"])]}


def check_without_interface(name, commands, build, platform):
    """A display without the LVGL project: nothing of the project is compiled for it, and what is linked holds no
    font and no image of any display."""
    print(f"{name or 'no display'} on {platform}, without the LVGL project")
    findings = []
    for command in commands:
        if UI in command["path"].parents or any(kind.search(str(command["path"])) for kind in DATA_SOURCE.values()):
            findings.append(f"sources: {command['path']} is compiled, and is of the LVGL project")
        elif "-DAIRGREP_UI_COMPILE_TARGET=" in command["command"]:
            findings.append(f"sources: {command['path']} is compiled for a target of the LVGL project")
    if platform != "host":
        data = {asset for target, _ in variants().values()
                for kind, tag in (("fonts", "bin"), ("images", "data")) for asset in blocks(target, kind, tag)}
        if not (build / "airgrep.map").exists():
            findings.append("linked: the build has no airgrep.map, it did not link")
        else:
            placed = (build / "airgrep.map").read_text().split("Linker script and memory map", 1)[1]
            for asset in sorted(data & set(re.findall(r"\((\w+)_data\.c\.obj\)", placed))):
                findings.append(f"linked: {asset} of a display is linked")
    for finding in findings:
        print(f"  FAIL     {finding}")
    if not findings:
        subject = "a display without the LVGL project" if name else "a build without a display"
        print(f"  ok       {subject} links no font and no image of any display")
    return not findings


def linked(build):
    """The objects of the display library that the map of a firmware build puts into the image."""
    objects, section = set(), ""
    placed = (build / "airgrep.map").read_text().split("Linker script and memory map", 1)[1]
    for line in placed.splitlines():
        if name := re.fullmatch(r" (\.\S+)", line):
            section = name.group(1)
            continue
        if entry := re.match(r" (\.\S+)?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+) \S*libdisplay\.a\((\S+)\.obj\)", line):
            section = entry.group(1) or section
            if int(entry.group(2), 16) and section.startswith(IMAGE_SECTIONS):
                objects.add(entry.group(4))
    return objects


class Display:
    def __init__(self, name, commands, build, platform):
        self.name, self.commands, self.build, self.platform = name, commands, build, platform
        self.target, self.scale = variants()[name]
        self.others = [other for other in (path.name for path in (DISPLAY / "variants").iterdir()) if other != name]
        self.findings = []

    def finding(self, text):
        self.findings.append(text)
        print(f"  FAIL     {text}")

    def sources(self, kind):
        """The fonts or images this display compiles from its own folder, by name. Any other is a finding."""
        own = {}
        for command in self.commands:
            if DATA_SOURCE[kind].search(str(command["path"])):
                if command["path"].parent == self.folder(kind):
                    own[command["path"].name.removesuffix("_data.c")] = command
                else:
                    self.finding(f"{kind}: {command['path']} is compiled, and is not in the {kind} folder of {self.name}")
        return own

    def folder(self, kind):
        """Images are made in the generated folder of the display, the data of a font lies beside its font file."""
        if kind == "images":
            return self.build_folder() / kind
        folders = {(UI / font["src_path"]).parent for font in blocks(self.target, "fonts", "bin").values()}
        assert len(folders) == 1, f"the fonts of {self.target} lie in {len(folders)} folders"
        return folders.pop()

    def check_paths(self, kind, expected):
        """The display compiles the fonts or images of its target and no other."""
        compiled_here = self.sources(kind)
        for name in sorted(expected.keys() - compiled_here.keys()):
            self.finding(f"{kind}: {name} of the target {self.target} is not compiled")
        for name in sorted(compiled_here.keys() - expected.keys()):
            self.finding(f"{kind}: {compiled_here[name]['path']} is compiled and no {kind[:-1]} of the target {self.target}")
        return {name: command for name, command in compiled_here.items() if name in expected}

    def build_folder(self):
        folder = self.build / ("generated" if self.platform == "host" else "esp-idf/display/generated")
        return (folder / self.name).resolve()

    def check_fonts(self):
        expected = blocks(self.target, "fonts", "bin")
        for name, command in self.check_paths("fonts", expected).items():
            options = re.search(r"Opts: --font (\S+) .*--size (\d+) ", command["path"].read_text()[:2000])
            font, size = UI / options.group(1), int(options.group(2))
            points = int(re.fullmatch(r"InterTabular-(\d+)-\d+\.ttf", font.name).group(1))
            if size != points * self.scale:
                self.finding(f"fonts: {name} is {size} px. {points} points are {points * self.scale:g} px on {self.name}")
            elif units_per_em(font) != size * PIXEL:
                self.finding(f"fonts: {font.relative_to(UI)} is made for {units_per_em(font) / PIXEL:g} px, {name} draws it at {size}")
        return expected

    def check_images(self):
        expected = blocks(self.target, "images", "data")
        manifest = json.loads((UI / "images/manifest.json").read_text())[self.name]
        for name, command in self.check_paths("images", expected).items():
            source = Path(expected[name]["src_path"])
            text = command["path"].read_text()
            size = tuple(int(re.search(rf"\.{side} = (\d+),", text).group(1)) for side in "wh")
            if size != png_size(UI / source):
                self.finding(f"images: {name} is {size[0]}x{size[1]}, {source} is "
                             f"{'x'.join(map(str, png_size(UI / source)))}")
            elif source.parent.name != self.name:
                self.finding(f"images: {name} is {source}, which is not in the folder of {self.name}")
            elif source.stem not in manifest or size != tuple(manifest[source.stem]["box"]):
                self.finding(f"images: {name} is {size[0]}x{size[1]}, images/manifest.json holds "
                             f"{manifest.get(source.stem, {}).get('box')} for {self.name}")
        return expected

    def check_sources(self):
        """Nothing of another display is compiled, and the user interface is compiled for this target alone."""
        wanted = f"-DAIRGREP_UI_COMPILE_TARGET=AIRGREP_UI_TARGET_{self.target.upper()}"
        for command in self.commands:
            for other in self.others:
                if other in command["path"].parts:
                    self.finding(f"sources: {command['path']} is of {other}")
            if UI in command["path"].parents or self.build_folder() in command["path"].parents:
                if wanted not in command["command"].split():
                    self.finding(f"sources: {command['path']} is not compiled with {wanted}")

    def check(self):
        print(f"{self.name} on {self.platform}, target {self.target}, {self.scale:g} px per point")
        if not self.commands:
            self.finding("sources: the build compiles nothing for this display")
            return False
        fonts, images = self.check_fonts(), self.check_images()
        self.check_sources()
        if self.platform != "host":
            if not (self.build / "airgrep.map").exists():
                self.finding("linked: the build has no airgrep.map, it did not link")
                return False
            objects = linked(self.build)
            for name in sorted(name for name in fonts | images if f"{name}_data.c" not in objects):
                self.finding(f"linked: {name} of the target {self.target} is not linked")
        if not self.findings:
            print(f"  ok       {len(fonts)} fonts and {len(images)} images of the target {self.target}, no finding")
        return not self.findings


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build", type=Path, default=FIRMWARE / "utility/build")
    args = parser.parse_args()
    if untargeted := re.findall(r"<(fonts|images)>", (UI / "globals.xml").read_text()):
        print(f"FAIL     globals.xml has a <{untargeted[0]}> block without if_target: every display links it")
        return 1
    build = args.build.resolve()
    if not (build / "compile_commands.json").exists():
        print(f"FAIL     {build} is not a configured build: it has no compile_commands.json")
        return 1
    platform, displays = compiled(build)
    passed = [Display(display, commands, build, platform).check() if display in variants()
              else check_without_interface(display, commands, build, platform)
              for display, commands in displays.items()]
    return 0 if all(passed) else 1


if __name__ == "__main__":
    sys.exit(main())
