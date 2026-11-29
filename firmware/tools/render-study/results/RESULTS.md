# S3 800×480 render measurements

Measurements use the headless ESP32-S3 Plus at 240 MHz and LVGL 9.6.0. The framebuffer is RGB565 in octal PSRAM. A physical panel and its transfer time are outside this benchmark.

## Choosing a renderer

All four choices below gate the entire radar widget on input changes. Rates are measured full renders per second on the S3 at 80 MHz PSRAM with a 64-byte cache line. The p95 columns measure draw time only. The last two columns are maxima across 256 host screen states per choice.

| Render choice | Test mask | Traffic / recovery renders/s | Traffic / recovery draw p95 | Changed pixels | Score loss |
|---|---:|---:|---:|---:|---:|
| Exact geometry and headings | 34081 | 6.21 / 5.88 | 146.77 / 151.09 ms | 0% | 0 pp |
| Exact geometry, retained 10° symbols | 99617 | 8.31 / 8.34 | 100.61 / 104.53 ms | 1.710% | 0.0742 pp |
| Exact geometry, 32-slot 10° cache | 165153 | 8.02 / 7.96 | 143.83 / 148.94 ms | 1.710% | 0.0742 pp |
| Approximate trails, native dashes, retained 10° symbols | 99370 | 9.00 / 7.81 | 97.22 / 110.05 ms | 4.284% | 0.0755 pp |

For pixel-identical output choose 34081. For the 5-point allowance choose 99617 with lazy loading. Its only visual change is the aircraft icon heading, by up to 5°. It preserves exact track history and recovery dashes, and delivered the highest recovery throughput of these four. The 32-slot and retained variants produced identical images. [Periodic measurements](hardware-periodic.csv) · [Per-screen accuracy](atomic/summary.csv) · [Heading preview](atomic/symbol-headings.png)

On the stock 40 MHz / 32 B preset the exact stack delivered 4.99 / 4.77 full traffic / recovery renders/s. The retained 10° stack reached 6.47 / 6.25, bounded 10° reached 6.31 / 6.06, and approximate trails with native dashes reached 6.67 / 6.13. With retained 10° symbols the dirty traffic and recovery workloads reached 9.40 and 9.07 renders/s respectively.

## PSRAM configuration

Each cell gives measured periodic **full traffic / full recovery renders per second**. The three masks used identical work across all four configurations. Mask 1313 uses exact track geometry, changed table cells, whole-radar invalidation and cached exact recovery dashes. Mask 1194 uses approximate track geometry, native recovery dashes, changed table cells, whole-radar invalidation and 15° symbol caching.

| PSRAM / data-cache line | Baseline (0) | Pixel-identical (1313) | 15° aggressive (1194) |
|---|---:|---:|---:|
| 40 MHz / 32 B | 2.65 / 2.32 | 5.00 / 4.82 | 6.55 / 5.97 |
| 40 MHz / 64 B | 2.62 / 2.28 | 5.26 / 5.19 | 7.00 / 6.51 |
| 80 MHz / 32 B | 3.33 / 2.78 | 5.87 / 5.87 | 8.19 / 7.55 |
| 80 MHz / 64 B | 3.29 / 2.77 | 6.24 / 6.08 | 8.84 / 7.99 |

80 MHz improved both optimized bundles. The 64-byte line helped those bundles and slightly reduced unoptimized throughput. Corresponding frame checksums agreed across all four platform configurations.

## What consumed the frame

The original periodic run measured 2.70 full traffic renders/s and 2.36 full recovery renders/s. A full traffic frame spent 135.02 ms updating the model and UI and 221.40 ms drawing. In recovery the corresponding times were 135.16 ms and 276.05 ms.

The table isolates one change at a time at 40 MHz with a 32-byte data-cache line. Values are mean **update plus completed refresh**, in milliseconds. Each column uses 16 moving frames across two opposite-order sweeps. These times exclude the scheduled tick wait.

| Prototype | Mask | Traffic full | Recovery full | Moving recovery wedge full |
|---|---:|---:|---:|---:|
| Baseline | 0 | 364.43 | 419.56 | 426.87 |
| Exact track geometry | 1 | 318.07 | 364.56 | 373.99 |
| Approximate track geometry | 2 | 312.03 | 352.69 | 364.11 |
| Recovery dashes rendered as individual masks | 4 | 364.19 | 400.18 | 411.90 |
| Native rounded recovery dashes | 8 | 364.26 | 377.60 | 396.84 |
| Cache exact recovery dashes | 256 | 364.12 | 370.38 | 410.39 |
| Reuse unchanged traffic rows | 16 | 233.44 | 289.41 | 427.20 |
| Update changed traffic cells | 32 | 234.13 | 289.79 | 339.08 |
| Cache symbols at exact headings | 64 | 364.54 | 419.72 | 427.22 |
| Cache symbols at 15° headings | 128 | 328.31 | 383.86 | 390.01 |
| Skip unchanged radar invalidations | 1024 | 364.50 | 419.16 | 427.44 |

Cell updates saved time even when the 12 aircraft changed distance, altitude and conflict countdown every frame. Exact recovery masks paid off most when the wedge stayed fixed. Exact symbol caching saved little with continuously changing headings. The invalidation option targets dirty refreshes; test 17 deliberately invalidates the whole screen for the columns above.

Repeated label setters were the larger text cost. Updating changed cells reduced the model and UI update from about 138 to 4.4 ms on full traffic frames. Caching whole outlined text runs left the draw near 224 ms. Caching the grid brought it to about 222 ms. The proposed stacks preserve the existing font outlines. [Hardware samples](hardware-active.csv.gz)

The transition from zero to 12 aircraft has a separate cost. On the 40 MHz/32-byte build the first baseline traffic frame took 848 ms, including 618 ms of update work. The exact geometry and cell-update bundle (1057) took 803 ms on that transition and 189 ms on subsequent frames. The periodic rates describe steady traffic.

## Whole-radar updates

The radar remains a single 400×416 widget. The experimental Utility producer compares the traffic data, effective navigation inputs and DAIDALUS results that affect the radar. Each domain has a one-byte generation. A fourth byte holds a resync flag across wraparound until the UI accepts a snapshot. Range, theme, fix availability and display settings can also force a refresh. Other bindings and traffic-table updates continue independently.

The final host probes observed zero radar draws on repeat input, clock, battery and satellite-only updates. A change in traffic, navigation geometry or a conflict band triggered one complete radar redraw. Skipping 256 or 512 publications also produced one full redraw, then zero on the identical next update. Untagged models use the complete update path. The live producer in this checkout is the macOS Utility. The S3 uses controlled input publications in the hardware test.

The S3 confirmed zero radar draws over 16 status publications and exactly one per changed traffic, GNSS, DAIDALUS or wrap publication, with matching dirty and full checksums. The earlier widget-level check also skipped those status redraws. Adding source generations reduced status update work from 4.5 to 4.0 ms by skipping model preparation. [Hardware publication counts](hardware-publication.csv) · [Host draw counts](atomic/draws.csv)

## Why rounding helps

Each rotated symbol needs a fill and an outline. Caching exact headings has limited reuse in the 12-aircraft scene, where every track changes by 1° every frame. Quantizing only the painted heading lets consecutive frames use the same two masks, recolored for the current theme and threat. A 10° cache needs 36 orientations per target type, with the ownship drawn straight ahead. Seven target images, two ownship images and separate fills and outlines produce 508 usable masks. The full atlas holds 451,528 A8 pixel bytes before allocator and descriptor overhead. [Heading comparison](atomic/symbol-headings.png)

In the 80 MHz / 64 B replay, native symbols took 142.83 ms per draw, a bounded 10° cache took 116.58 ms, and the retained 10° cache took 98.63 ms. The retained cache served all 208 requests on replay after lazily loading 74 masks into 79,500 bytes of PSRAM. The 32-slot cache missed 76 times. Preloading all 508 masks used 483,988 bytes and took 960 ms. It reduced the first draw from 146 to 97 ms and delivered the same warm speed. Disabling each 10° cache returned its PSRAM allocation in full. All 360 integer headings matched native rendering at the chosen 10° angle. [All-heading test](atomic/atlas-stress.txt)

At 40 MHz / 32 B, lazy and prewarmed draws took 135.07 and 135.52 ms on replay. Full preload took 982 ms. [Cache trials](hardware-atlas.csv) · [Setup time](hardware-atlas-setup.csv) · [Memory release](hardware-atlas-release.csv)

## Accuracy and coverage

Each host configuration has 35 deterministic UI fixtures and 180 moving-frame snapshots. The stress runner adds 16 states including 32 labeled targets, history, predictions, and fragmented recovery wedges. The suite exercises light and dark themes, GNSS loss, alert transitions, scrolling and swipes. See the [screen scores](visual-summary.csv), [stress scores](stress-summary.csv), and [heading comparison](symbol-headings.png).

The final atomic-redraw suite adds 25 transition frames for 256 comparisons per choice. Replay after rebuilding the renderer reproduced all 4,864 captures across 19 configurations and cache states. The moderate limit allows 576 changed pixels per screen. The 10° choice reached 6,566 changed pixels on its worst screen and passed the separate 5-point score-loss limit on every screen. [Replay provenance](atomic/provenance.json) · [Frame scores](atomic/frame-scores.csv.gz)

On the physical S3, mask 1313 matched the board's baseline on all 18 frames. Mask 99617 changed at most 1,998 pixels (0.5203%) on the moving-band scene. Mask 1194 changed at most 4,511 pixels (1.1747%) on the recovery scene. Dirty and forced-full redraws were identical on every frame for all three choices. [On-board pixel comparisons](hardware-accuracy.csv.gz)

Direct rendering with the 15° bundle changed up to 4.583% of raw pixels under stress. Its largest tolerant score loss across the two suites was 0.235 percentage points. At 5° the corresponding extremes were 3.926% raw and 0.0253 points for mask 23594. These are worst cases per image, and the worst raw and tolerant differences can occur on different images.

The 16-row internal buffer is unsuitable for the current radar. Mask 512 took 2,069 ms for a full traffic draw and 3,300 ms for recovery, then reset on the changing recovery workload. The core dump identified the core 1 task watchdog and the dash rasterizer. Each tile can run the radar draw callback again. Direct PSRAM rendering passed those workloads. With native dashes, the tiled configuration also changed two recovery pixels between dirty and full redraws on both the host and the S3. The largest S3 channel deltas at step 1 were 8 red, 4 green and 8 blue on an 8-bit scale. For the full recovery ring the host and board baseline checksums differ. All accuracy comparisons use the original renderer on the same platform.

The board finished on the stock 40 MHz / 32 B configuration with experimental flags off. After reboot, `hwtest 15` passed in 229.50 ms and `uptime` reported healthy. [Board transcripts](hardware-console.log.gz) · [Firmware image hashes](hardware-images.csv)

