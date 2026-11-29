"""Run from firmware after building the 800x480 Utility and test_render with Ninja."""

import argparse
import json
from pathlib import Path
import shlex
import subprocess

firmware = Path(__file__).resolve().parents[5]
radar = firmware / "components/display/ui/widgets/radar"
hwtest = firmware / "components/hwtest"
study = firmware / "tools/render-study"


def compile_copy(suffix, source, out, includes=()):
    entry = next(
        row
        for row in database
        if row["file"].endswith(suffix)
        and (suffix.endswith("lv_mem.c") or "800x480-touch-objects" in row["command"])
    )
    args = shlex.split(entry["command"])
    args = args[: args.index("-o")] + ["-I" + str(p) for p in includes]
    subprocess.run([*args, "-o", out, "-c", source], cwd=build, check=True)


def insert(source, needle, value, count=1):
    if source.count(needle) != count:
        raise ValueError(f"Instrumentation point has changed: {needle}")
    return source.replace(needle, value)


def build_and_run(out):
    out.mkdir(parents=True, exist_ok=True)
    src = (radar / "radar.c").read_text()
    for label, buf in [("grid", "radar->grid_mask"), ("ribbon", "mask->draw_buf")]:
        flush = f"lv_draw_buf_flush_cache({buf}, NULL);"
        src = insert(
            src,
            flush,
            "extern void inspect_coverage(const char *, const lv_draw_buf_t *);\n"
            + f'inspect_coverage("{label}", {buf});\n'
            + flush,
        )
    (out / "radar.c").write_text(src)
    compile_copy("/radar/radar.c", out / "radar.c", out / "radar.o", [radar])
    original = Path(
        next(z["file"] for z in database if z["file"].endswith("/stdlib/lv_mem.c"))
    )
    src = insert(
        original.read_text(),
        "void * lv_malloc_core(size_t size);",
        "extern void audit_alloc(void *,size_t); extern void audit_free(void *);\n"
        "void * lv_malloc_core(size_t size);",
    )
    src = insert(
        src, "    return alloc;", "    audit_alloc(alloc,size); return alloc;", 2
    )
    src = insert(
        src, "    lv_free_core(data);", "    audit_free(data); lv_free_core(data);"
    )
    src = insert(
        src,
        "    return new_p;",
        "    audit_free(data_p); audit_alloc(new_p,new_size); return new_p;",
    )
    (out / "lv_mem.c").write_text(src)
    compile_copy("/stdlib/lv_mem.c", out / "lv_mem.c", out / "mem.o", [original.parent])

    includes = [
        radar,
        hwtest,
        hwtest / "include",
        firmware / "utility",
        firmware / "utility/test",
        study,
    ]
    probe = Path(__file__).with_name("probe.cpp")
    for src, obj in [(probe, "probe.o"), (hwtest / "render_profile.cpp", "prof.o")]:
        compile_copy("/touch/screen.cpp", src, out / obj, includes)

    recipe = subprocess.check_output(
        ["ninja", "-t", "commands", "display-800x480-touch"], cwd=build, text=True
    )
    line = shlex.split(recipe.splitlines()[-1])
    linker = line[2 : line.index("&&", 2)]
    objects = [
        o
        for o in linker
        if o.startswith("CMakeFiles/800x480-touch-objects.dir/")
        and o.endswith(".o")
        and not o.endswith(("/radar/radar.c.o", "/remote/view.cpp.o"))
    ]
    libs = [o for o in linker if o.endswith(".a")]
    subprocess.run(
        [
            linker[0],
            "-o",
            out / "probe",
            out / "probe.o",
            out / "prof.o",
            out / "radar.o",
            out / "mem.o",
            *objects,
            "CMakeFiles/test_render.dir/test/png.cpp.o",
            *libs,
            "-lz",
        ],
        cwd=build,
        check=True,
    )
    with (out / "measurements.log").open("w") as log:
        subprocess.run([out / "probe"], cwd=out, stdout=log, check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "output", type=Path, help="Directory for generated sources, log and screenshots"
    )
    parser.add_argument(
        "--build",
        type=Path,
        default=firmware / "utility/build",
        help="Existing Utility Ninja build",
    )
    args = parser.parse_args()
    build = args.build.resolve()
    database = json.loads((build / "compile_commands.json").read_text())
    build_and_run(args.output.resolve())
