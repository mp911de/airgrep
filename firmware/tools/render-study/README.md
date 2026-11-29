# 800×480 render study

The S3 renders RGB565 into a 768,000-byte framebuffer without a display attached. The default mask, 167871489, uses exact track geometry, whole-radar change detection, retained 10° symbol masks, recovery sectors with seven dash phases and sparse radar rings. Mask 33653761 selects native rings with the same remaining options. Mask 99329 reproduces the original perimeter outline. A hardware test restores the previous selection on exit. An explicit mask of zero selects the reference drawing paths with the current traffic widget. [Radar ring measurements](results/bound-table/render-profile.html#sparse-grid) · [Recovery and glyph measurements](results/bound-table/render-profile.html#recovery-fonts)

The [bound-table benchmarks](results/bound-table/README.md) compare the current widget and radar with the frozen original renderer on the same S3.

## Reproduce

1. Flash the S3 with `cmake --workflow --preset s3+800x480-touch+hwtest-flash`.
2. Run `hwtest 17` for the comparison matrix or `hwtest 17 MASK` for a decimal mask. Each row warms up with a full frame, then measures eight successive updates and renders. The second sweep reverses the mask order. The final RGB565 checksum and memory readings are outside the timed interval.
3. Run `hwtest 14 MASK` for observed periodic throughput including timer and scheduling waits. It measures 20 renders for each combination of quiet, traffic, recovery and dirty or forced-full refresh. `hwtest 15` times one isolated full traffic draw.
4. From the firmware directory, run `python3 tools/render-study/build-visual.py /tmp/airgrep-study-bin`, then `python3 tools/render-study/verify.py /tmp/airgrep-study-bin /tmp/airgrep-study-scores --moderate 1 64 1024 --extreme 2 128 99329`. The macOS Utility build supplies the renderer and fixture runner. Pass additional masks for combinations. The verifier captures a reference with a fixed greeting seed. An independent pre-change capture can be supplied with `--reference`.

Use `hwtest 18 MASK` for a shorter timing run. It measures a quiet dirty frame, full traffic and recovery frames, a moving recovery band, and dirty frames with one and three turning contacts. `hwtest 19 MASK` checks pixels on the S3 itself. It compares 18 frames to the board's own reference, checks dirty redraws against full redraws, and frees its temporary 768,000-byte PSRAM reference buffer afterward.

`hwtest 20 MASK` counts radar draw callbacks for status-only updates, changes to traffic, GNSS or conflict inputs, and generation rollover. `hwtest 21 MASK` compares symbol-cache startup, warming and reuse.

`hwtest 22` measures dirty and full refreshes for quiet skies, one and three contacts, ordinary traffic, an active warning and recovery. It checks the final dirty frame against a full redraw and times a zoom change. Compare the default sparse rings with `hwtest 22 33653761` for native rings or `hwtest 22 33655809` for dense A8 rings.

Run `hwtest 14 33793` for exact headings, `hwtest 14 99329` for retained 10° symbols and `hwtest 14 101377` to add the original dense ring cache. Run `hwtest 21 33793` for the cold and warm symbol-cache comparison. These commands repeat the 256-screen accuracy check on the host.

```sh
python3 tools/render-study/build-visual.py --stress /tmp/airgrep-study-bin
python3 tools/render-study/atomic/verify.py /tmp/airgrep-study-bin /tmp/airgrep-final-screens 33793 99329 101377
```

The screen checks report changed RGB565 pixels, the percentage-point score loss against the baseline rendering, and the drop against the corresponding design fixture. The project score uses a 1.5-pixel Gaussian blur and a channel tolerance of 40. Moderate permits up to 576 changed pixels out of 384,000 on **each** screen. Extreme permits up to five percentage points of score loss per screen. The verifier also flags any dirty/full redraw mismatch separately from these thresholds. Interactions, geometry and alert details are checked separately because a small missing indicator could pass either whole-screen threshold.

In test 17, update time includes constructing the synthetic traffic model and applying it to the UI. Draw time spans LVGL's render-start and render-ready events. Total time also includes layout, invalidation and refresh housekeeping, and excludes the one-tick watchdog yield before each sample. Use test 14 for elapsed renders per second. A headless run includes no panel transfer or scanout.

## Options

Use `hwtest 23 MASK` to isolate the recovery outline. Each pair draws the same full frame twice, with and without the outline, alternating the order. Cases include a 1° sector, a full circle, a north crossing and 8 or 32 moving sectors. Times are signed on-minus-off draw costs. The p95 uses 20 pairs per case. The cold draw starts after releasing recovery caches, with the rest of the UI warm. Task counts and framebuffer comparisons run separately from timing.

Combine one choice per row by adding its decimal value.

| Component | Choices | Tradeoff tested |
|---|---|---|
| Track history | 1 exact, 2 approximate | Detect straight paths in linear time and restrict rasterization to the stroke. The approximation permits 0.75-pixel path error and approximates antialiased coverage. |
| Recovery dashes | 0 one drawing per dash, 33554432 sectors with seven dash phases (default) | The sectors reuse a fixed dash pattern on the rings and choose the closest of seven offsets for the returning spoke. The drawing per dash follows the original dash positions around the perimeter. |
| Aircraft symbols | 64 exact, 16384 nearest 5°, 128 nearest 15°, 131072 nearest 10° with 32 slots, 65536 nearest 10° retained | Cache transformed fill and outline masks. With integral inputs the maximum displayed heading errors at 5°/10°/15° spacing are 2°/5°/7°. The reported track value retains its original precision. |
| Framebuffer | 512 internal scratch | Render into 16 internal rows (25,600 bytes), including the copy into the same PSRAM framebuffer in timing. Default renders directly into PSRAM. |
| Radar updates | 1024 skip unchanged widget invalidation | Avoid repainting unchanged radar content. |
| Radar publications | 32768 compare source generations | Three one-byte counters and a sticky resync flag gate updates to the complete radar. Header and traffic-table changes are processed independently. |
| Radar grid | 0 native, 2048 dense A8, 134217728 sparse A8 (default) | The sparse cache stores the visible runs of both antialiased rings. |
| Text outlines | 8192 cached text runs | Reuse outline masks across repeated labels. Preserve the native text fill. |

The archived measurements include the retired row and cell comparisons (16, 32), recovery dash cache (256), individual target invalidations (4096) and the retired recovery variants (4, 8, 262144, 1048576, 2097152, 4194304, 8388608, 16777216, 67108864). Current measurements use a single radar redraw unit.

The stress runner exercises 32 moving targets and fragmented recovery bands, movement, resizing, theme and GNSS transitions. Run `python3 tools/render-study/build-visual.py --stress /tmp/airgrep-study-bin` and `python3 tools/render-study/stress/verify.py /tmp/airgrep-study-bin /tmp/airgrep-stress --moderate 33793 --extreme 99329 101377`.

Run `/tmp/airgrep-study-bin/atlas-stress` to compare all 360 integer headings against the native LVGL rotation rounded to 10°. It exercises overlapping and clipped symbols, allocation failures and cache release. Prefill stores 36 orientations of each of seven traffic symbols and one north-up orientation of each of two ownship symbols. Their fill and outline occupy 508 tintable A8 masks.

## PSRAM builds

The `+800x480-touch` mixin selects 80 MHz octal PSRAM, a 64 KiB data cache and 64-byte cache lines. An existing `sdkconfig` can retain a previously selected size. To upgrade it while preserving other choices, run `cmake --build --preset s3+800x480-touch --target menuconfig`, search for `ESP32S3_DATA_CACHE_64KB`, select `64KB`, save and rebuild. The render tests print the compiled cache capacity and line size, PSRAM speed and image hash. The [earlier study](results/RESULTS.md) measured line size and PSRAM speed.

LVGL documents the draw and buffer behavior used here in its [draw pipeline](https://lvgl.io/docs/open/main-modules/draw), [display setup](https://lvgl.io/docs/open/main-modules/display/setup) and [refresh documentation](https://lvgl.io/docs/open/main-modules/display/refreshing).
