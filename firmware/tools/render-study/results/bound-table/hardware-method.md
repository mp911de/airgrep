# S3 traffic table and ring measurements

The headless S3 Plus ran at 240 MHz, with 80 MHz octal PSRAM, 64-byte data-cache lines, and a direct 800×480 RGB565 framebuffer. All hardware measurements came from the same board.

The original comparator links the preserved display library and all other production libraries from the earlier 80 MHz extended image. Only the hardware test library was relinked to add the same warning and sparse trials. Mask 0 selects the original rendering path on that build. On the new build mask 0 retains the production row binding and disables the optional drawing variants. Mask 33793 adds exact tracks and whole-widget generation checks. Mask 99329 is the production default, with retained 10° symbols. Mask 101377 also caches the rings.

| Scene | Fixture |
|---|---|
| Quiet | Clock changes with zero targets and empty rows. |
| One or three targets | Turning contacts with predicted motion, changing distances and 60 history samples per contact. Bearings advance 10° per publication, so these sparse scenes land on atlas headings. The twelve-contact scenes advance 1° per publication. |
| Traffic | Twelve moving contacts with 60 history samples each, no conflicts. The ordinary traffic case from hardware test 14. |
| Warning | Twelve contacts. The closest has alert level, a changing distance and countdown, an active header alert, red track sectors, and altitude and speed warning tapes. |
| Recovery | Twelve ordinary contacts and a full-circle recovery band. The recovery case from hardware test 14. |

Hardware test 22 warms each scene for one frame, then times 20 timer-driven renders with dirty refresh and 20 with forced full refresh. The clock advances one minute per sample to invite a refresh even when traffic is quiet. The rate includes update, timer wait, draw, and refresh housekeeping. Draw p95 covers rendering only. These rates describe the cost of test publications and exclude panel transfer and scanout.

The first selected trial populates the lazy symbol cache. The next four selected trials run the ring comparison in off, on, on, off order. The two original trials measure a fresh initialization and repeat. The exact-heading and newly bound mask-zero trials serve as separate controls. See [periodic samples](periodic.csv).

Immediately after each timed scene, one additional frame records the actual LVGL flush regions and radar draw callbacks. The test compares its RGB565 CRC against a forced full redraw at the same model state. The bounds enclose all flushed regions, while the pixel count sums their individual areas. Each zoom trial changes the range for the same three contacts, times its first forced full render, then immediately repeats the full draw and checks the CRC. The production test also clears three rows with an active beyond-range divider and compares the dirty redraw to a full redraw. See [damage](damage.csv), [zoom](zoom.csv), and [divider checks](divider.csv).

Hardware test 19 compares RGB565 pixels at steps 1, 7 and 8 of seven scenes. Each full frame is also a reference for the same mask's dirty refresh. The original and new mask-zero CRCs can be compared across binaries. Hardware test 20 isolates status-only, traffic, navigation, band, and counter-wrap updates. The [raw transcript](hardware-console.log.gz) retains the commands, memory readings, and final reboot check.
