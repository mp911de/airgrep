# Bound traffic table on the 800×480 S3

The [countdown review](render-profile.html#countdown) measured source-change-only alignment on the S3. Ordinary traffic took 59.44 → 59.51 ms from publication through refresh, a moving warning took 70.12 → 66.99 ms, and moving bands with 12 timers took 132.56 → 107.52 ms. All 810 framebuffer comparisons matched. [Watch the countdown at normal speed](countdown/countdown.mp4)

The [12-finding rendering audit](render-profile.html#audit) includes the paired data-cache measurements, [40 design comparisons](visual/index.html), and [flight and settings video](visual/flight.mp4). With 64 KiB of data cache, warmed full traffic redraws averaged 78.54 ms versus 80.46 ms at 32 KiB. Minimum free internal memory fell by 31,996 bytes. [Settled-page redraws](render-profile.html#settled-pages) saved 15.55–16.10 ms on four full settings pages in a 240 MHz S3 A/B. All 800 device frame checksums and all 1,069 host frames matched.

The shipped S3 renderer uses uncropped seven-phase recovery and reads upright, static A8 glyphs directly. On the same board, mean full redraw time moved from 129.28 to 84.76 ms in recovery and from 84.54 to 79.96 ms in ordinary traffic. Twelve warmed redraws of the ordinary traffic-table region averaged 34.09 ms before and 32.24 ms after. [Seven-phase and font release comparison](render-profile.html#recovery-fonts)

## Original table study

| Workload | Original | Bound table and 10° symbols | Also cache range rings |
|---|---:|---:|---:|
| Quiet, clock update only | 17.87 / 14.29 | 25.62 / 16.68 | 25.80 / 19.06 |
| One turning contact | 12.52 / 11.11 | 20.01 / 14.28 | 20.01 / 14.29 |
| Three turning contacts | 8.31 / 7.70 | 15.95 / 11.11 | 16.48 / 12.50 |
| Twelve ordinary contacts | 3.33 / 3.23 | 12.47 / 8.95 | 12.54 / 9.09 |
| Active warning | 3.21 / 3.12 | 10.00 / 7.69 | 10.96 / 8.09 |
| Recovery | 2.83 / 2.77 | 7.69 / 6.25 | 8.34 / 6.44 |

Values are dirty / forced-full renders per second, averaged over two S3 runs for each configuration. All three columns use 80 MHz PSRAM and 64-byte data-cache lines. The ring comparison alternated off, on, on, off after warmup. With only the table rework, the warning workload reached 5.33 / 4.55, and all 21 reference frame checksums matched the original firmware. Adding exact trail geometry and whole-radar change detection brought it to 7.14 / 5.86, then retaining 10° symbol masks brought it to 10.00 / 7.69. [Hardware method](hardware-method.md) · [Per-variant results](hardware-comparison.csv)

The original dense range-ring mask saved about 4 ms each time the radar drew. Its largest dirty-rate gain in a warning was about one render/s. It consumed 124.5 KiB of the 1 MiB LVGL heap. Zooming to 32 NM took 76–79 ms for the first cached draw and 62–64 ms once warm, versus about 67 ms uncached. Production now uses sparse A8 rings. Run `hwtest 22 33655809` to measure the dense cache with the other current defaults. [Native, dense and sparse ring measurements](render-profile.html#sparse-grid)

The traffic widget subscribes to the values it displays for each live row. The screen publishes one row at a time. LVGL subjects suppress identical values, and an observer invalidates the two custom arrow cells when their angles change. The row retains its target ID during a swipe so action buttons act on the aircraft the user selected. The widget owns no second traffic listing. [Widget](../../../../components/display/ui/widgets/traffic_table/traffic_table.c) · [LVGL subjects](https://lvgl.io/docs/open/main-modules/data_binding/subjects)

The original table study used 80 MHz octal PSRAM, a 64-byte data-cache line and a direct RGB565 framebuffer. It kept exact trail geometry, redrew the radar as a unit, drew recovery dashes on demand and reused the rotated fill and outline for each 10° aircraft icon. These masks take their colors at draw time.

In the host widget test, publishing the same rows twice produced zero invalidations, zero flushed pixels and zero table draws. Changes to altitude, distance or bearing stayed inside the affected row. Removing the final row also clears the custom beyond-range divider. The final tests cover row reordering during swipes, action targeting, zoom, themes and translations.

All 1,575 table-study captures matched their frozen reference. Replaying its unset-mask column requires the historical perimeter-default build. At 32 live rows the subjects cost 97,472 additional bytes on the 64-bit host, recovered after each of three fill-and-drain cycles. On the S3 a clock-only update flushed 3,696 header pixels, down from 323,696 with the original renderer. [Host verification and memory](host-method.md) · [S3 redraw bounds](damage.csv)

The physical benchmark uses the same six workloads on the original and current renderers. A warning includes an alert-level target and a red conflict wedge. Recovery has its own workload. Each trial reports 20 completed renders after warmup. Headless rates exclude panel transfer time. [Periodic measurements](periodic.csv) · [Redraw bounds](damage.csv) · [Zoom transitions](zoom.csv)

The S3 completed 2,160 timed renders, 45 zoom changes and 168 pixel comparisons. All dirty frames matched forced full redraws, with identical pixels between rings on and off. Relative to exact headings the 10° symbols changed at most 2,289 pixels (0.596%) on the board's warning scene. The normal firmware remained installed and passed the isolated single-render check after reboot. The repository checks built firmware and passed 52/53 tests. The existing documentation-path check reports two missing documents. [On-board accuracy](accuracy.csv) · [Hardware transcript](hardware-console.log.gz)

## Baseline drawing costs

Three runs of `hwtest 16` on the same baseline image measured a warmed, fixed 12-contact full redraw. The table uses the medians of the uninstrumented measurements. The warning comparison comes from the moving, dirty-refresh workload in `hwtest 22`.

| Drawing cluster | Measured cost | Comparison |
|---|---:|---|
| Full-circle recovery band | +45.5 ms | 139.83 ms recovery versus 94.33 ms ordinary traffic |
| Track history | +19.1 ms | 94.33 ms with trails versus 75.28 ms without |
| Active warning | +12.7 ms drawing, +5.3 ms updating | Moving warning versus ordinary traffic, including alert presentation, changing range and countdown |
| Radar range rings | 4.4 ms saved | 63.57 ms ordinary traffic dirty draw versus 59.21 ms with cached rings |
| Radar text outlines | +2.0 ms | Six alternating on/off pairs per run with ordinary traffic |

The largest named LVGL operation in the instrumented traffic frame was software blending at 38.94 ms self time. Label drawing and letter handling accounted for 6.67 and 6.01 ms self time. Draw hooks increased the full traffic draw from 94.33 to 122.65 ms. These operation times span multiple widgets and overlap conceptually with the feature comparisons. The benchmark does not time every widget individually. [Board draw profile](draw-profile.txt) · [Per-stage hardware timings](hardware-comparison.csv)

## Track histories and prediction dots

For 32 moving contacts, writing opacity straight into each trail mask, using an edge lookup, sharing predicted positions and stamping a single 6 × 6 dot cut the history and dot draw from 72.28 to 39.59 ms. Full home redraws fell from 174.85 to 143.46 ms. For three contacts, full redraws fell from 73.74 to 69.77 ms. All 592 S3 frame checksums matched their references. The lookup uses 5,020 bytes of flash tables and keeps the original edge calculation near rounding boundaries. It remains a study prototype for the current 3-pixel stroke and five fade levels. [Stage timings and visual comparisons](render-profile.html#track-history) · [S3 frames in microseconds](trail-frames.csv) · [Lookup prototype](../../trails/lookup-mask.h)

Every moving target missed the retained-mask cache in the simultaneous-turn fixtures. On the host, one changing bearing among 12 targets left 440 of 480 successive masks reusable. In the separate 60-sample OFF/ON check, switching history back on matched all 384,000 pixels of a fresh ON screen. [Cache comparisons](host-trail-reuse.csv) · [OFF/ON check](host-history-toggle.txt)

The host oracle compares every opacity byte to the production implementation. Running 200,000 deterministic paths checked 4,011,078,342 bytes. From the firmware directory:

```sh
cc -std=gnu11 -O2 -Icomponents/display/ui/widgets/radar -Icomponents/display/include -Icomponents/airgrep tools/render-study/trails/verify.c -lm -o /tmp/airgrep-verify-trail
/tmp/airgrep-verify-trail 200000
/tmp/airgrep-verify-trail 200000 ribbon
```

### Trail ribbon

The ribbon raster improved moving Home redraws for three, 12 and 32 contacts while preserving the trail shape. It follows the longer axis of each segment and computes the coverage across its width, eliminating 5,020 bytes of lookup constants. In a fresh S3 comparison, mean full-frame time fell from 68.94 to 67.69 ms, 96.05 to 89.65 ms and 140.80 to 123.47 ms respectively. With histories off both modes performed zero trail work. [Comparisons, stage ranges and next acceleration experiments](render-profile.html#trail-ribbon) · [Production ribbon raster](../../../../components/display/ui/widgets/radar/radar_track.c)

All 256 S3 frames matched the lookup checksums. The 182 host frames matched pixel for pixel, including crossing trails, dark warnings and range changes. [S3 frames](ribbon-frames.csv) · [Host comparison counts](ribbon-host-images.csv)

The production ribbon matched all 4,011,078,342 reference opacity bytes across 200,000 paths. All 245 host screen captures matched the original at every RGB565 pixel. The 210 moving frames also matched a full redraw and a clipped redraw. The checks include history toggles at a fixed traffic generation and prediction, mute, speed and theme changes, and half-pixel dot placement. [Production screen comparisons](production-ribbon-images.csv)

### S3 acceleration with the production ribbon

On a 12-contact partial redraw, the production ribbon took 55.49 ms with stock blending and flash code. The wide masked blend (A) took 58.75 ms, opaque fill and copy (B) 56.14 ms, the ribbon in instruction RAM (C) 55.65 ms, and A+B+C 59.02 ms. At 32 contacts the corresponding means were 84.72, 90.63, 85.01, 83.53 and 89.91 ms. C used 1,488 bytes of instruction RAM. The numbers use 24 warmed draws per cell, retaining the initial eight in the raw data. [Means, ranges and kernel coverage](render-profile.html#s3-acceleration) · [Warmed and unfiltered summaries](s3-acceleration-summary.csv)

All 2,000 physical frame checksums matched. The 32-contact scalar and A+B+C buffers also matched at every RGB565 pixel when exported from the S3. The fifth eight-frame pass counted handled operations separately from timings. [Physical frames and counters](s3-acceleration-frames.csv) · [Heap readings](s3-acceleration-resources.csv)

In the isolated sweep, mixed opacity on an aligned 96 × 8 PSRAM buffer fell from 100.3 to 26.8 µs per call, and opaque fill fell from 3.7 to 1.8 µs. All four checksums matched for each of the 72 width, memory, layout and content combinations. [Isolated kernel timings](s3-acceleration-micro.csv)

### Radar label placement and warning-sector fills

The production 800 × 480 S3 selects packed SIMD label comparisons and SIMD warning-sector span blending at every traffic density. In a diagnostic build, the production renderer passed 576 framebuffer checks, 192 label-position checks and 36 partial-versus-full comparisons. The earlier release `a7b82f9f` passed the isolated draw and 120 periodic draws over USB without a panel. Traffic averaged 56.37 ms partial and 85.05 ms full. The comparisons below use the earlier study image. [Production renderer checks](labels-wedges-production-frames.csv) · [Earlier release timings](labels-wedges-release-render.csv)

At 32 contacts the existing position search took 3.77 ms. Packing obstacle boxes once reduced it to 2.46 ms with scalar comparisons or 0.81 ms with eight simultaneous comparisons. Full home time fell from 115.03 to 112.06 ms with SIMD. At three contacts the scalar original took 0.112 ms and the packed SIMD search took 0.156 ms. [Matched S3 frames and label positions](labels-wedges-frames.csv) · [Stage and branch counts](labels-wedges-counters.csv)

The ordinary translucent warning sector took 7.32 ms. Grouping consecutive covered pixels reduced that to 4.19 ms with scalar spans and 4.15 ms with SIMD spans. The 1,050 host comparisons of label, wedge and combined candidates matched every RGB565 pixel. [Timing tables, geometry sketches, rendered candidates and differences](render-profile.html#labels-wedges) · [Pixel comparisons](labels-wedges-host-images.csv) · [Label geometry checks](label-placement-host-geometry.csv)

With 32 contacts and a wide warning, the complete sector draw fell from 19.19 to 10.11 ms with scalar spans and 10.04 ms with SIMD. SIMD labels plus SIMD spans reduced the full Home draw from 141.58 to 129.33 ms and the partial draw from 112.03 to 100.30 ms. All 3,072 S3 frame checksums, 1,024 label-position checksums and 192 partial-versus-full comparisons matched. [S3 timing ranges](labels-wedges-summary.csv) · [Host-to-board checksums](labels-wedges-host-s3.csv)

## Traffic table drawing

Six rows fit on screen. With 12 ordinary contacts, a full redraw took 32.08 ms for the table body. The source badges and their rounded backgrounds took 7.65 ms, callsigns 6.02 ms, altitude 4.93 ms and distance 3.37 ms. Together these 24 label widgets used 68% of table time. The LVGL software text renderer accounted for 12.22 ms within those labels, including 3.54 ms blending 102 glyphs. Table text uses plain bitmap fonts.

The six bearing arrows took 3.44 ms. Row backgrounds, borders and trend indicators took 1.93 ms. The remaining 4.75 ms accrued outside those individual timers. With only the bearings changing, the table took 7.93 ms, including 2.98 ms for the arrows and zero glyph blends. The home-screen benchmark measured zero table time for an unchanged frame. The column header is measured separately. [Visual breakdown](render-profile.html#traffic-table)

The S3 ran eight warm frames per workload and redraw mode. All 32 profiled frame checksums matched the corresponding controls. A full warning table took 34.01 ms. On partial redraws LVGL can start at an opaque warning row and skip the table's start event, so the warning table total undercounts and its residual is unusable. The glyph bitmap accessor probe missed LVGL's internal path, so its zero count provides no timing for bitmap access. [Raw timings in microseconds and call counts](table-draw-frames.csv)

### Covered pages and repeated updates

All nine settings pages repainted covered Home widgets during a full redraw. Splitting the header and page body produced identical pixels on every host and S3 fixture. Time zones in America took 218.0 ms for one full rectangle and 50.4 ms for the two areas. The report gives the timings for each page. [Page-by-page report](render-profile.html#covered-pages) · [Host label counts](host-covered-page-draws.csv) · [Seven additional S3 pages](seven-page-frames.csv)

On ordinary updates, a 1° bearing change for 12 contacts damaged 188,324 pixels behind every open page. The visible screen stayed identical. Hiding the covered Home widgets after navigation removed that damage. S3 mean draw time fell from 41.72 to 0 ms on System and from 62.35 to 11.87 ms on Callsign. [S3 frame measurements](background-frames.csv) · [Host updates](host-covered-live.csv)

The firmware now skips redundant label writes on Startup, Charger and the ICAO, callsign and altitude editors. Across 35 host checks, all 16 updates without a visible change flushed zero pixels and all 19 visible changes rendered. Every result matched a forced full redraw. The S3 timings above predate this fix. [Updated firmware checks](host-label-updates.csv) · [Original editor comparison](host-entry-change-guard.csv) · [Original Startup and Charger checks](host-power-repeat.csv)

### Fonts and badge caching

The largest cost on the settled System and MIT license pages was repainting covered widgets. The page begins 64 pixels below the top of the screen. When LVGL receives one 800×480 invalidation, the page cannot cover that whole rectangle. LVGL draws the radar and traffic table before painting over them. On the license detail page it also draws System and the license list underneath. Asking LVGL to refresh the header and page as two rectangles let it select the visible widgets for each. A full System draw dropped from 135.39 to 64.29 ms and MIT from 223.99 to 61.22 ms. Adding both font changes brought them to 59.37 and 55.92 ms. All 224 frames covered 384,000 pixels and matched the reference checksum for their page. These tests used settled pages, stock fonts for the redraw comparison, and a headless framebuffer. [On-board draw counters and timings](covered-page-frames.csv) · [Page bounds](../../../../components/display/ui/components/page.xml#L17) · [LVGL cover check](../../../../managed_components/lvgl__lvgl/src/core/lv_refr.c#L470)

The S3 and macOS Utility builds now expose permanent, uncompressed A8 masks directly to LVGL for all seven UI fonts. Upright text using the software glyph callback skips its unused scratch buffer. Other callbacks and transforms retain the normal LVGL path. The generated font assets stay unchanged. [Production build rules](../../../../tools/lvgl-glyphs.py)

The S3 draws each glyph from an 8-bit opacity mask. The software renderer positions and clips each glyph, then blends its foreground color into the RGB565 framebuffer. All seven compiled UI fonts store uncompressed, permanent masks. In the original image their descriptors omitted `static_bitmap`, so LVGL copied each mask into a temporary buffer. LVGL's upright software text path can blend from the original mask when the flag is set. It still sizes a scratch buffer before invoking the drawing callback. The second prototype skips that work only when this software path uses the original A8 mask. [LVGL fonts](https://lvgl.io/docs/open/main-modules/fonts/overview) · [Software renderer](../../../../managed_components/lvgl__lvgl/src/draw/sw/lv_draw_sw_letter.c#L144) · [Scratch allocation](../../../../managed_components/lvgl__lvgl/src/draw/lv_draw_label.c#L683)

| Warm S3 draw, mean ms | Original | Direct glyphs | Direct glyphs, unused scratch skipped | Also cache badges |
|---|---:|---:|---:|---:|
| Traffic table body, six visible rows | 28.96 | 26.94 | 24.95 | 24.22 |
| Whole home screen, 12 ordinary contacts | 100.97 | 98.17 | 94.89 | 94.31 |
| Whole home screen, warning | 113.06 | 110.69 | 106.49 | 106.37 |
| System | 136.10 | 130.20 | 124.02 | |
| MIT license | 223.73 | 212.52 | 205.82 | |
| Apache license | 215.35 | 207.26 | 200.27 | |

The badge-only prototype saved 1.41 ms on the ordinary table compared with the original. After the font changes, caching all six badges saved a further 0.58 ms on the whole home screen and 0.12 ms during a warning. The bearing-only update never drew a badge. Each distinct badge appearance in these fixtures needed 3,124 bytes of RGB565 pixels. The prototype seeded tiles after a native draw against a known background. Production use would need to account for source, attention, theme and background changes. [Frame measurements](font-and-badge-frames.csv)

In the ordinary full draw, LVGL spent 12.03 ms drawing text in the table. Blending 102 glyphs took 3.22 ms, fetching and copying their masks took 2.45 ms, line breaking and alignment took 2.10 ms, and managing scratch buffers took 1.10 ms. Glyph metrics took 0.50 ms and the remaining text loop took 2.65 ms. The radar took 2.91 ms across 14 foreground text draws, including 0.70 ms to blend 42 glyphs. Its custom outline has a separate draw path. [Exclusive timings in CPU cycles](font-stages.csv) · [Visual breakdown](render-profile.html#font-cost)

Direct glyphs reduced the table's software text time from 12.03 to 9.95 ms. Skipping unused scratch brought it to 8.26 ms. The two changes reduced software text on the MIT license screen from 54.37 to 39.73 ms. All 35 host screen fixtures matched pixel for pixel with the static font flag, and all 1,001 nonempty glyphs matched byte for byte. All 696 S3 frame checksums matched across the 24 comparison and profiling runs. The table above compares variants within one study image. The previous 32.08 ms table study used more per-widget instrumentation. Whole-frame controls here disabled the step timers.

## Recovery dash drawing

The native grid draws one outer arc and line segments for the inner ring. Full-circle recovery adds two dashed outlines. The original perimeter renderer emitted a rectangle per horizontal run of equal pixel coverage. The traffic frame submitted 75 rectangles, the recovery frame 2,385. The earlier 4.4 ms grid figure measures the saving from caching both grid rings. [Draw profile](draw-profile.txt) · [Recovery drawing](../../../../components/display/ui/widgets/radar/radar.c#L668)

| Uncached recovery renderer | Mask | Full circle, mean draw | Moving wedge, mean draw | Largest change from the original renderer across 16 host stress frames |
|---|---:|---:|---:|---:|
| Rectangle per coverage run, original | 99329 | 140.00 ms | 141.15 ms | Reference |
| One temporary A8 coverage mask per dash | 99333 | 120.02 ms | 125.72 ms | 0 pixels |
| Native LVGL lines with round caps | 99337 | 107.69 ms | 115.66 ms | 13,716 pixels (3.57%), 0.0253 percentage points of score |

The S3 ran hardware test 18 on the same image and memory settings in the order 99329, 99337, 99333, 99329. Each test ran two eight-frame sweeps. The native line version rounds dash endpoints to integer pixels. Both alternatives keep the 10° symbol atlas and redraw recovery on demand. [Dash comparison](recovery-native-dashes.png)

The temporary-mask version reproduced all 21 production frame checksums in hardware test 19. Both alternatives matched dirty redraws to forced full redraws on all 21 frames. [Board timings and checksums](recovery-dash-comparison.txt)

## Recovery outline measurements

Mask 33653761 selected uncropped seven-phase recovery in this study. The current default, 167871489, also enables sparse radar rings. The stock 176 px radius uses the compiled atlas, other radii use the runtime sector renderer, and allocation failure falls back to the original perimeter. The shared atlas contributes 284,993 bytes in both the S3 binary and the Utility display module.

The uncropped seven-phase renderer met the 20 ms p95 budget on all twelve workloads in both final S3 sweeps and kept sector boundaries at 1° resolution. The table gives the higher p95 from the two final sweeps for each candidate. The original perimeter renderer ran once on the same image.

| Recovery renderer | Full circle p95 | 32 rotating sectors p95 | 32 changing widths p95 | Worst raw pixel change across 422 host frames |
|---|---:|---:|---:|---:|
| Original perimeter | 45.47 ms | 324.32 ms | 323.82 ms | Reference |
| Prepared spokes following the original perimeter, cropped | 5.63 ms | 25.05 ms | 25.92 ms | 0.0643% |
| Seven return-spoke phases | 6.02 ms | 18.25 ms | 17.93 ms | 4.3344% |
| Seven return-spoke phases, cropped | 5.74 ms | 18.74 ms | 18.22 ms | 4.3344% |

The seven-phase renderer keeps the 1° boundaries and can move a return dash by up to 1 px relative to the continuous return-phase atlas. The two arc dash patterns are fixed. On the stock radar the largest tolerant loss in the changing-width stress sequence was 0.2534 percentage points. The largest loss over all frames was 4.1346 points on the resized radar, which uses the runtime fallback. The prepared-spoke renderer had zero tolerant score loss. Both cropped renderers matched their uncropped equivalents on every host frame. [Side-by-side crops](sector-visual-mixed.png) · [All image checks](sector-visual.md)

The study selected the seven-phase renderer with `hwtest 23 33653761`. In a dense frame it submits one tinted A8 image. Cropping that image into 13 draws gave the same pixels and similar timings. An earlier image measured 20.16 ms p95 on one rotating 32-sector run, so these results describe the tested firmware and workload. Use `hwtest 23 83985409` for the strict visual candidate. The seven-phase renderer retained about 127 KiB of LVGL heap at stock size in the trial. The 206,349-byte estimate was for seven-phase-only assets. The older benchmark image included 450,157 bytes of assets shared by all selectable experiments. The original baseline used mask 99329. [Hardware runs and conditions](sector-hardware.md)

The budget is 10–20 ms for the added outline. The earlier 120.02 ms and 107.69 ms figures include ordinary traffic. Hardware test 23 isolates the overlay by drawing the same RGB565 frame twice with traffic, tapes and widget state fixed. Only the recovery outline changes. Each warm p95 is the nineteenth of 20 sorted, signed on-minus-off times. Cold measures the first recovery draw after releasing its caches, with the rest of the UI warm. [On-board timing and pixels](sector-hardware.csv) · [Console transcript](sector-hardware.txt)

The sector renderers fix dash positions on the inner and outer rings. They index the eight octants at 1° resolution and mirror 46 spoke directions to cover all integer bearings. They apply the current theme color when drawing. A partial sector has two borders, a full circle has none. The seven-phase variant chooses one of seven dash offsets for the returning spoke. The prepared-ray alternative follows the original perimeter at both corners and on both arcs. [Geometry checks and visual comparison](sector-visual.md)

The twelve final cases cover a 1° sliver, exact octant boundaries, 359°, a full circle, a north crossing, fixed and moving partial sectors, and 32 separate sectors with independently changing widths and positions. Every candidate keeps the radar as one LVGL redraw unit. The 800×480 S3 test uses 80 MHz PSRAM, a 64-byte cache line and a headless framebuffer. The earlier experiments show why both dimensions matter. Exact tiles cut the full circle to 4.74 ms p95 but still took 82.41 ms for 32 moving sectors. Precomputing fixed dashes in flash brought that moving case down to 16.83 and 17.81 ms on two runs. [Measurement procedure](../../README.md)

The later A8-to-RGB565 SIMD study measured eligible spans and end-to-end draw time on the S3. [Acceleration results](render-profile.html#s3-acceleration)
