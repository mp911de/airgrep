# Radar animation: rendering and runtime cost

What it would cost to move the radar picture continuously between the 1 Hz position updates. Nothing here is built. No board was flashed or measured for this document.

"Study" means `firmware/tools/render-study/`, and `results/` is its results folder. Other short paths are under `firmware/`, radar files under `firmware/components/display/ui/widgets/radar/`.

## What looks sustainable

| Board and picture | Scene | Frame rate that looks sustainable | What limits it | Confidence |
|---|---|---|---|---|
| S3, 800x480 | 6 targets | 10 per second | The radar redraws as one unit, 45 to 50 ms per frame. Panel transfer is unmeasured. | Medium. Draw time is measured, headless. |
| S3, 800x480 | 32 targets | Below 10, about 8 | 81 to 84 ms draw per frame | Medium |
| P4, 800x480 in the middle of the Touch Display 2 | 6 targets | 20, perhaps 30 | No P4 measurement exists. Tiled rendering and the flush on the CPU are unknown. | Low |
| P4, 800x480 in the middle of the Touch Display 2 | 32 targets | 10 to 20 | Same | Low |
| P4, native 1280x720 | 6 targets | 10 to 20 | 2.55 times the radar pixels. No LVGL variant exists. | Low. Scaled estimate. |
| P4, native 1280x720 | 32 targets | About 10 | Same | Low |
| Any | Any | 60 is out of reach | The panel refreshes at 57.6 Hz, LVGL is set to a 33 ms period, a frame would have 17.4 ms in total | High |

The frame rate is not the first limit on smoothness. A 100 kt target at 4 NM moves 1.2 pixels per second. On whole pixels that is one step every 0.8 s at any frame rate. See "Where smoothness is lost".

## What has been measured

Every measurement in the repository is from the ESP32-S3 at 240 MHz, headless, drawing RGB565 straight into a framebuffer in PSRAM. Source: `firmware/tools/render-study/results/RESULTS.md` and `results/bound-table/`.

| Kind | Exists |
|---|---|
| S3 on hardware, headless | Yes, all tables below |
| S3 with a panel attached | No. "A physical panel and its transfer time are outside this benchmark" (`results/RESULTS.md`). The S3 application drives no panel (`firmware/main/CMakeLists.txt:32`). |
| P4 on hardware | No. The benchmark builds for the P4 (`hwtest` in preset `p4+rpi-1280x720-touch`, `final/board_study.inc:58`, `final/board_measure.py:18`), but no result file holds a P4 number. |
| Host | Pixel comparisons and draw counts only. No host timing is used here. |

### A frame that moves every target, S3

A "dirty" frame in the study is already an animation frame: every contact turns and changes distance on each publication, and the radar redraws as a whole.

| Scene | Draw, mean ms | Source |
|---|---|---|
| Quiet, clock only, radar not redrawn | 6.0 | `results/bound-table/render-profile.html`, Partial home redraw |
| 1 turning contact | 33.8 to 37.5 | `results/bound-table/periodic.csv`, mask 99329, older image |
| 3 turning contacts | 44.9 | `render-profile.html`, Partial home redraw |
| 12 contacts | 55.0 | Same |
| 32 contacts | 81.1 to 83.9 | Same |
| 12 contacts, warning | 64.2 to 67.5 | Same |
| 32 contacts, wide warning | 100.3 to 112.0 | Same |
| 12 contacts, recovery band | 55.5 | `results/bound-table/recovery-fonts-periodic.csv` |

Around the draw, per frame:

| Part | ms | Source |
|---|---|---|
| Publishing the model to the UI | 3.2 to 4.0, 9.3 with a warning | `periodic.csv`, `mean_update_ms` |
| Refresh housekeeping | 2.5 to 4.7 | `periodic.csv`, `mean_other_ms` |

Observed rates with the timer and the scheduler included: 15.5 to 16.0 renders per second with 3 contacts, 12.3 to 13.5 with 12 (`periodic.csv`, `labels-wedges-release-render.csv`).

### A full 800x480 frame, S3

| Scene | Full draw, mean ms | Source |
|---|---|---|
| Home, empty sky | 39.3 | `results/final-comparison.html` |
| Home, 3 contacts | 58.3 | Same |
| Home, 3 contacts, two conflicts | 70.2 | Same |
| Home, 3 contacts, recovery | 61.5 | Same |
| Home, 32 contacts | 109.1 | Same |
| Home, 12 contacts | 80.0 to 85.1 | `recovery-fonts-periodic.csv`, `labels-wedges-release-render.csv` |

### By element, S3

| Element | Cost | Source |
|---|---|---|
| Track history, 12 contacts | 19.1 ms | `results/bound-table/README.md`, Baseline drawing costs |
| Track history and dots, 32 contacts | 39.6 ms | Same, Track histories |
| Range rings | 4.4 ms saved by the cache | Same |
| Radar text outlines | 2.0 ms | Same |
| Warning sector | 4.2 ms, 10.0 ms for a wide one | Same, Radar label placement |
| Label placement search, 32 contacts | 0.81 ms | Same |
| Symbols drawn at exact headings instead of the 10 degree cache | 44 ms more for 12 contacts | `results/RESULTS.md`: 142.83 ms native against 98.63 ms retained |
| Software blending, share of a 94 ms frame | 38.9 ms | `results/bound-table/README.md` |
| Traffic table when only the bearings change | 7.9 ms | Same, Traffic table drawing |

### What one moving target dirties, S3

| Scene | Flushed pixels | Source |
|---|---|---|
| Quiet | 3,696 | `results/bound-table/damage.csv` |
| 1 contact | 173,750 | Same |
| 12 contacts | 192,020 | Same |

The radar is 400 x 416, 166,400 pixels (`firmware/components/display/ui/widgets/radar/radar.xml:9`). The rest is table cells.

## How a radar frame is drawn today

- **One redraw unit.** Every setter ends in `lv_obj_invalidate(radar)` (`widgets/radar/radar.c:188` to `:323`). One moved target repaints all 166,400 pixels. Per-target invalidation was tried and retired (study `README.md:49`, the patch is `sparse-damage.patch`).
- **Unchanged input draws nothing.** With the study's invalidation flag the setters compare and return early (`radar.c:212`, `:244`, `:275`, `:299`). The S3 confirmed zero radar draws on status-only updates (`results/RESULTS.md`).
- **Cached:** the two rings as sparse spans (`radar_grid.c`), rotated symbol masks every 10 degrees, 508 masks and 451,528 bytes when full (`radar_symbol_atlas.c:15`, `results/RESULTS.md`), recovery dashes in seven phases.
- **Not cached:** tails, prediction dots, labels and their outlines, warning sectors. In a turn every tail mask is rebuilt (`results/bound-table/README.md`, Track histories).
- **Whole numbers at the input.** A target's bearing is an `int16_t` in degrees (`radar.h:29`). Symbols are rounded to a pixel once (`radar.c:617` to `:632`). The drawn heading is the nearest 10 degrees.

| Setting | S3 | P4 |
|---|---|---|
| CPU | 240 MHz (`sdkconfig.board.s3`) | 400 MHz (`sdkconfig.board.p4`) |
| Draw buffer in the study | Direct, 800x480 RGB565 in PSRAM, 768,000 bytes (study `README.md`) | Same when headless |
| Draw buffer with the panel | No panel | Partial, 800 x 32 rows, 51,200 bytes, internal RAM first (`main/display/rpi_touch_display_2.cpp:310` to `:320`) |
| Flush | None | CPU loop: rotates by 90 degrees and turns RGB565 into RGB888 pixel by pixel into the panel's own framebuffer of 2,764,800 bytes (`rpi_touch_display_2.cpp:164` to `:180`) |
| LVGL refresh period | 33 ms (`build/s3+800x480-touch+hwtest/sdkconfig`) | 33 ms (`build/p4+rpi5-brightness/sdkconfig:3675`) |
| RTOS tick | 10 ms | 10 ms (`sdkconfig:2262`) |
| Draw units | One, no OS (`CONFIG_LV_USE_OS=0`) | One, plus the PPA |
| Panel refresh | No panel | 57.61 Hz: 80 MHz over 937 x 1482 (`rpi_touch_display_2.cpp:274` to `:284`) |
| Synchronised to the refresh | No | No. One framebuffer (`:287`), no frame callback is registered. |

- **The PPA does not help the radar.** It takes only opaque fills without radius and unrotated, unscaled, unrecoloured RGB565 or RGB888 images (`firmware/managed_components/lvgl__lvgl/src/draw/espressif/ppa/lv_draw_ppa.c:89` to `:140`). Radar symbols are recoloured A8 masks, text is glyphs, rings are arcs.
- **Tiles call the radar again.** In partial mode LVGL renders the radar in 32-row tiles, 13 for its 416 rows, and each tile runs the radar's draw callback again. On the S3 a 16-row buffer took 2,069 ms for a traffic frame and tripped the watchdog (`results/RESULTS.md`, Accuracy and coverage). The renderer has changed since. How the P4 fares with 32 rows is not measured.

## A model for continuous motion

Assumptions, stated once:

1. The radar stays one redraw unit. A frame costs what a "dirty" frame costs today.
2. Per frame the picture needs a publish (3.5 ms on the S3) and housekeeping (3.5 ms).
3. The table does not animate. It keeps its 1 Hz updates.
4. A turn of the own ship moves everything inside the radar. Since the radar already redraws as a whole, a turn costs the same area. It costs more time only through rebuilt tails.
5. S3 draw time by contact count is a straight line through the measured points: 41.5 ms plus 1.12 ms per contact up to 12, 1.30 ms per contact beyond (fit of 44.87, 54.99 and 81.07 ms).

### Area per frame

| | 800x480 | Touch Display 2, native |
|---|---|---|
| Radar, whole | 166,400 px | 424,320 px (680 x 624, scaled from the sketch, no LVGL variant exists) |
| One target with label and tail, old and new place | About 13,500 px. Estimate: a 63 px symbol box with outline, a 72 px tail (`radar_track.h:10`), a label of about 60 x 25 px. | About 30,000 px, times 2.25 |
| 6 targets, damaged one by one | About 81,000 px before overlap, half the radar | About 182,000 px |
| 32 targets, damaged one by one | More than the radar | More than the radar |
| Own-ship turn | The whole radar | The whole radar |

Damaging targets one by one could at best halve the area at 6 targets. It gains nothing at 32 or in a turn, and a moved target can move another target's label.

### Time per frame

S3, measured draw plus 7 ms:

| Targets | Frame, ms | Highest rate | 10 | 20 | 30 | 60 |
|---|---|---|---|---|---|---|
| 6 | 55 (48.2 estimated draw) | 18 | Yes | No | No | No |
| 12 | 62 (55.0 measured draw) | 16 | Yes | No | No | No |
| 32 | 88 to 91 (81 to 84 measured draw) | 11 | Barely | No | No | No |

These are headless. A panel adds its transfer. The measured rates with timer waits are 12 to 16 per second, so 10 is the honest class.

P4, no measurement. Formula: frame = S3 draw / k + flush + 7 / k, where k is how much faster the P4 draws and flush = dirty pixels x c.

| | k = 1.67 (clock ratio 400 / 240 only) | k = 3 (assumption, for illustration) |
|---|---|---|
| 6 targets, draw | 29 ms | 16 ms |
| 12 targets, draw | 33 ms | 18 ms |
| 32 targets, draw | 49 ms | 27 ms |
| Flush of 166,400 px at c = 25 ns (assumption) | 4 ms | 4 ms |
| Flush of 166,400 px at c = 100 ns (assumption) | 17 ms | 17 ms |
| 6 targets, frame | 37 to 50 ms, 20 to 27 per second | 22 to 35 ms, 28 to 45 per second |
| 32 targets, frame | 57 to 70 ms, 14 to 17 per second | 33 to 46 ms, 22 to 30 per second |

Neither k nor c is known. The tile overhead is not in the formula at all. At native 1280x720 the draw and the flush grow by about 2.55, which puts 6 targets at 15 to 25 frames per second for k = 3 and near 10 for k = 1.67.

### Caps and pacing on the P4

- The panel shows 57.61 frames per second, one every 17.36 ms.
- LVGL refreshes every 33 ms at most. The display loop then sleeps `pdMS_TO_TICKS(ms) + 1` ticks of 10 ms (`rpi_touch_display_2.cpp:82` and `:390`), so frame intervals come in steps of 10 ms.
- 30 frames per second is not a divisor of 57.61. Frames are shown for one or two refreshes in an uneven pattern.

### Load and power

| Board | What else runs | Source |
|---|---|---|
| S3 | ADSBee link task at priority 10. Conflict engine once per second on the event loop. USB control at priority 5. | `components/airgrep/adsbee/adsbee_link.cpp:489`, `main/daidalus/scheduler.cpp:23`, `main/usb/usb_device.cpp:435` |
| P4 with the panel | Display task at priority 5, not pinned. Maintenance console. No traffic, no conflict engine: the panel application shows a fixed model. | `main/display/rpi_touch_display_2.cpp:396` |

- **S3 load, estimate:** at 1 Hz a 12-contact frame keeps one core busy 62 ms in each second, 6 %. At 10 Hz it is 620 ms, 62 %. With 32 contacts 10 Hz takes about 90 % of a core. The conflict engine's own time per second is not recorded anywhere in the repository.
- **Power:** no current measurement exists for either board. Qualitatively the S3 goes from mostly idle to mostly busy on one core, on a battery device. The P4 board has no battery in this project.

## Where smoothness is lost even with enough compute

### How far a target moves

A 100 kt target, pixels per second. Formula: 100 / 3600 NM per second x ring radius in pixels / range. Ring radius is 176 px at 800x480 (`radar.c:27` and `:152`) and 264 px at 1.5.

| Range to the outer ring | 800x480 | Touch Display 2 |
|---|---|---|
| 2 NM | 2.44 | 3.67 |
| 4 NM | 1.22 | 1.83 |
| 8 NM | 0.61 | 0.92 |
| 16 NM | 0.31 | 0.46 |
| 32 NM | 0.15 | 0.23 |

For comparison, an own-ship turn at 3 degrees per second moves a target on the ring by 9.2 px per second at 800x480 and 13.8 on the Touch Display 2. One degree of bearing is 3.1 px and 4.6 px on the ring.

What follows:

- **Translation is slower than a pixel per frame at every range.** At 30 frames per second the fastest row above is 0.12 px per frame. On whole pixels a 100 kt target at 4 NM steps once every 0.8 s, animated or not.
- **Sub-pixel drawing decides, not frame rate.** LVGL places a glyph at whole pixels (`firmware/managed_components/lvgl__lvgl/src/draw/lv_draw_label.c:668` to `:672`), and image and label areas are whole numbers (`lv_area_t`). A symbol can only move between pixels if its mask is rasterised at a fractional offset.
- **That multiplies the symbol cache.** The atlas holds 36 headings per kind. With 4 x 4 fractional offsets it would hold 16 times as much, about 7.2 MB when full (451,528 bytes x 16). The P4 has the PSRAM, the S3 does not. Without the cache each symbol costs about 3.7 ms on the S3 (44 ms for 12).
- **Labels stay on whole pixels,** so a label steps while its symbol glides. At 1 to 4 px per second that is one step every 0.3 to 1 s.
- **Useful frame rate is bounded by speed.** At 2.44 px per second and quarter-pixel positions there are about 10 distinct pictures per second. More frames repeat the same picture. Only turns, at 9 to 14 px per second, use 30.

### What else jumps

| Source | Today | Effect when animated |
|---|---|---|
| Bearing in whole degrees | `radar.h:29` | 3 to 5 px steps along the ring, larger than the motion being smoothed |
| Heading in 10 degree steps | Atlas, error up to 5 degrees (`results/RESULTS.md`) | A turning symbol snaps 10 degrees at a time |
| Label placement | Chosen fresh on every draw from candidate positions, with no memory of the last place (`radar_labels.c`) | A label can hop to the other side of its symbol between two frames |
| Tail | 60 samples, one per second (`radar.h:14`) | The head of the tail must grow between samples or the symbol leaves its tail |

### Frame pacing and tearing

- **Tearing:** one framebuffer is written while the panel reads it. The picture is rotated by 90 degrees, so a tear runs top to bottom through the landscape picture.
- **The driver could avoid it.** It offers a second framebuffer and a frame callback (`esp_lcd_mipi_dsi.h:95` and `:201` to `:205`). Each framebuffer is 2,764,800 bytes. Not tried.
- **Uneven frame times:** 10 ms tick steps, a 33 ms LVGL period and a 17.36 ms panel period do not line up.

## What to measure on the boards before anyone commits

| Experiment | How | What it decides |
|---|---|---|
| P4 draw speed | Flash `p4+rpi-1280x720-touch`, run `hwtest 22` and `hwtest 14` as the study README describes | k. Every P4 row of this document. |
| Tiles against a full buffer on the P4 | The same scenes with the 32-row partial buffer and with a direct 800x480 buffer, on the panel build with the statistics overlay (`p4+rpi5+debug`, `main/display/stats_overlay.cpp`) | Whether the panel build must leave partial mode before animating |
| Flush cost | Time `flush()` for a full radar area on the panel | c, and whether the rotation needs the PPA or a rotated draw buffer |
| Radar alone by contact count | A benchmark scene that moves 0, 1, 6, 12 and 32 targets and leaves the table alone, on both boards | The base cost of a radar frame, which today's scenes do not isolate |
| Tearing and pacing | A bar that crosses the radar, filmed in slow motion. Then two framebuffers and the frame callback. | Whether motion is clean at all on this panel, and at which rate |
| Sub-pixel symbols | Host only, in the Utility: one symbol at quarter-pixel offsets moving at 1.2 px per second, at 10, 20 and 30 frames per second | Whether sub-pixel masks are needed and which frame rate is enough. Cheapest of all, no board. |
| S3 current | Battery gauge readings with the radar redrawing at 1 Hz and at 10 Hz (`hwtest 14` loop) | Whether the battery device animates at all |
| Conflict engine time | Time the 1 Hz conflict run on the S3 with 12 and 32 targets | How much of a core is left for drawing |

## Not established

- Any P4 timing. All P4 figures are formulas with unknown k and c.
- Panel transfer and scan-out cost on either board. The S3 has no panel driver.
- The cost of tiled rendering with the current renderer.
- Current draw at any frame rate.
- The conflict engine's run time.
- Whether a real 1280x720 LVGL variant scales by area as assumed.
- The radar's own cost with zero targets. The study's quiet scene does not redraw it.
