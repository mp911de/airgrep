# Smooth radar motion: complexity cost

What it would take to move the radar between reports, read from the code as it is on 27 November 2026. Nothing here is built. Look and feel and the rendering cost are in the two documents beside this one.

Paths are relative to `firmware/`. A guess is marked as a guess.

## Summary

| Level | What the pilot sees | Work items | Rough size | Risk |
|---|---|---|---|---|
| A. Interpolate between the last two reports | Symbols glide. Everything is one report late, about 1 s. Nothing ever jumps back. | 1 to 7 below | About 450 lines, 2 new files, 6 changed | Low. No new data, no new maths. The lag is the cost. |
| B. Predict from the last report, correct on the next | Symbols glide at their true place. A report that disagrees shows as a small correction. | 1 to 10 | About 800 lines, 3 new files, 9 changed | Medium. Needs a time stamp through the seam, a correction rule, and float bearings. |
| C. As B, with turn rate, own ship prediction and a filter | Turning traffic follows its curve. The whole picture turns smoothly with the own track. | 1 to 13 | About 1,400 lines, 4 new files, 11 changed | High. The own ship moves every target at once, and a filter needs flight data to tune. |

Sizes are estimates from the functions named below, not measurements.

Three facts decide most of the cost:

1. The radar is one redraw unit. Any change repaints all of it (`components/display/ui/widgets/radar/radar.c:290-291`).
2. The radar keeps no memory between frames. Places, labels and dots are computed again inside every draw (`radar.c:350-357`).
3. On the real device nothing pushes a `ViewState` to a panel yet (`main/CMakeLists.txt:32-33`). The only complete producer is the simulator (`utility/remote/view.cpp:349-370`).

## 1. The data path today

### Reports

| Step | What happens | Where |
|---|---|---|
| Arrival | The ADSBee sends CSBEE lines. `#A:` is one Mode S aircraft, `#F:` one FLARM target, `#S:` the footer of a report round of 1 s. | `components/airgrep/traffic/traffic_protocol.hpp:6-8` |
| Feed | Each CSBEE line goes to `traffic::ingest` with the time the line was received. | `main/main.cpp:51-56` |
| Store | The decoded target replaces the previous report in its slot. `last_seen_us` is the local receive time. | `components/airgrep/traffic/traffic_table.cpp:52-54` |
| Batches | A second way in takes 1 to 32 targets with one receive time. USB uses it. | `traffic_table.cpp:86-94`, `main/usb/usb_components.cpp:95` |
| Expiry | A target leaves 60 s after its last line. The sweep runs every 1150 ms. | `components/airgrep/traffic/traffic.hpp:17-18`, `traffic.cpp:24-31` |
| History | Once a second every slot's present place is noted, 60 places deep. A place is `fresh` when its report is at most 1 s old, else `held`. | `traffic.hpp:19`, `traffic_table.cpp:123-151`, `traffic_table.cpp:10` |

What this means for timing:

- The code states the round of 1 s only in a comment (`traffic_protocol.hpp:8`). It measures no interval and allows for no jitter. The only tolerance is the 1 s that separates `fresh` from `held`.
- A whole round arrives as a burst of lines. Every target of a round gets nearly the same `last_seen_us`, whenever its position was really measured.
- The history clock and the report round are two free-running 1 s clocks. A sample can be taken just before or just after a report. So a tail place can be up to 1 s older than it looks.
- An ADS-B line carries no time of its position (`traffic_protocol.hpp:33-57`). A FLARM line carries the fix second of the target and the age of the last frame (`traffic_protocol.hpp:68-70`). Neither reaches the display.

### From table to ViewState

| Step | What happens | Where |
|---|---|---|
| Selection | The 60 targets nearest to the own position, each with its 60 past places. | `traffic_table.hpp:17`, `traffic_table.cpp:153-191` |
| Conflicts | The conflict engine runs once a second on the same selection. | `main/daidalus/scheduler.cpp:23`, `:49-66` |
| Relative place | Great circle distance and true bearing from the own position. | `main/display/display_model.cpp:334-345` |
| Ring side | Inside or beyond the outer ring, with a band of 0.2 NM so a target at the boundary keeps its side. | `display_model.hpp:91`, `display_model.cpp:295-298`, `:346-351` |
| Display target | Distance as float, bearing and track relative to the own track. | `display_model.cpp:178-183` |
| Tail | Each past place is turned into an offset from the present own position and own track. | `display_model.cpp:119-143` |
| Prediction inputs | `predicted` is set when the report has a course and a speed above the minimum. Then `speed_kt` and `turn_dps` are filled. | `display_model.cpp:144-150` |
| Turn rate | FLARM reports it. For others it comes from how the last 10 s of fresh places bend. Below 1 degree per second counts as straight. | `traffic_protocol.cpp:260-290`, `traffic_protocol.hpp:101-102` |
| Order | Sorted by level, then distance. The count inside the ring is returned. | `display_model.cpp:375-382` |

The seam type is `display::Target` (`components/display/include/display/view_state.hpp:64-93`). Three of its properties matter here:

- `bearing_deg` and `track_deg` are whole degrees in a `uint16_t` (`view_state.hpp:74-75`). At the outer ring one degree is about 3 pixels on the 800x480 display. Smooth motion needs fractions.
- `traffic` and the bands are valid during `display::update` only (`view_state.hpp:250`, `:256`). The display has to copy what it wants to keep.
- There is no time in a `Target` and none in the `ViewState`, apart from `conflict_in_s` (`view_state.hpp:90-92`).

### What `predicted`, `speed_kt` and `turn_dps` do today

They draw the dots ahead of a symbol and nothing else. `dots_of` turns speed into pixels per second and asks for up to five dots along the course and the turn (`radar.c:970-976`, `components/display/ui/widgets/radar/radar_track.h:65-73`). The symbol itself never moves on them.

So the data for a prediction is already at the radar. The code that walks a target along its course and turn exists too, as `radar_track_dots`.

### From ViewState to pixels

| Step | What happens | Where |
|---|---|---|
| Entry | `display::update` writes subjects, then calls `show_traffic`. | `components/display/ui/screen.cpp:1412-1450` |
| Radar gate | With generations, the radar is skipped when traffic, GNSS and conflict counters are unchanged. Without them every update refreshes it. | `screen.cpp:1271-1294`, `view_state.hpp:174-188` |
| Conversion | Each target becomes a `radar_target_t`, tail included. Bearing and track are cast to `int16_t`. | `screen.cpp:1132-1154` |
| Hand over | `radar_set_targets` copies up to 32 targets and compares them field by field. Any difference invalidates the whole radar. | `components/display/ui/widgets/radar/radar.h:13`, `radar.c:253-293` |
| Beyond | Bearings beyond the ring are merged into sections per level. | `radar.c:295-325` |
| Draw | One draw callback does everything, in this order: placement, bands, tapes, tails, grid, sections, ring labels, then per target outline, symbol, label and trend, then the own ship. | `radar.c:327-419` |

Recomputed on every draw:

- The pixel of every symbol, rounded once (`radar.c:616-632`).
- The dots of every target (`radar.c:639-644`).
- The label of every target. Each tries eight sides in a fixed order and takes the cheapest. The first target chooses first (`components/display/ui/widgets/radar/radar_labels.c:172-220`, `radar_labels.h:38-40`).
- Tail geometry and its coverage runs (`radar.c:778`, `radar_track.h:36-63`).

Cached:

- The grid as a sparse mask (`radar.c:460`, `radar.h:90-91`).
- Rotated symbol masks. A heading is rounded to one of 36 directions of 10 degrees (`components/display/ui/widgets/radar/radar_symbol_atlas.c:15`, `:263`).
- Recovery sectors of the bands (`radar.h:92-93`).
- The label text per target, formatted at hand over (`radar.c:286`).

Nothing is cached per target between frames. There is no previous place, no previous label side.

### Who calls `display::update`, and how often

| Caller | Rate | Where |
|---|---|---|
| Simulator | On every change the Utility receives. | `utility/remote/view.cpp:370` |
| P4 application | Only on a user action. Its model has no traffic. | `main/display/rpi_touch_display_2.cpp:330-369` |
| Real S3 device | Never. No display task exists. | `main/CMakeLists.txt:32-33` |
| Hardware tests and render study | Scripted. | `components/hwtest/render_benchmark.cpp:207`, `tools/render-study/` |

The display loop on the P4 runs LVGL every 1 to 20 ms (`rpi_touch_display_2.cpp:393`). The loop is there. The producer of a traffic `ViewState` on the device is not.

## 2. Own ship

- Position, ground speed and track come in the `#GNSS` frame of the ADSBee (`components/airgrep/adsbee/adsbee_protocol.hpp:42-48`, `:69`). The receive time is kept beside it (`adsbee_protocol.hpp:80`, `components/airgrep/adsbee/gnss_ingestion.cpp:39-40`).
- The rate of that frame is not stated anywhere in the code or in `docs/firmware.md`. A report older than `state_usable` allows counts as no fix (`adsbee_protocol.hpp:85-87`). Not established: the configured rate of the receiver.
- The frame carries a UTC second and an epoch in milliseconds (`adsbee_protocol.hpp:50-52`). So the own fix has a time. Target positions from ADS-B do not.

What a track up radar redoes when the own position or track changes:

| Thing | Why | Where |
|---|---|---|
| Every target's distance and bearing | Both are relative to the own position. | `display_model.cpp:337-339` |
| Every target's relative bearing and heading | Both subtract the own track. | `display_model.cpp:181-183` |
| All 60 tail places of every target | Each is an offset from the present own position along the present own track. | `display_model.cpp:133-135` |
| Sections on the ring, bands, the way out | All are angles from the own track. | `radar.c:295-325`, `radar.h:62-66` |
| Ring membership | Distance changed. | `display_model.cpp:346-351` |

Not redone: the grid and its labels. They do not depend on the track.

Consequence: one own ship report moves every pixel of traffic at once. If only targets are animated and the own ship is not, the whole picture still jumps once a second by the own movement. At 100 kt and 4 NM range that is about 1.3 pixels per second of translation, which is small. A turn is not small: at a standard rate of 3 degrees per second a target at the ring jumps about 10 pixels per second sideways. This arithmetic is mine, from the ring radius in the sketch, not from the code.

## 3. Time

| Clock | Used for | Where |
|---|---|---|
| `esp_timer_get_time`, monotonic microseconds | Receive time of lines, expiry, history, conflict timing | `traffic.cpp:25`, `:34`, `scheduler.cpp:40` |
| `monotonic_now_us` in `ViewInputs` | The one "now" of a mapping pass | `display_model.hpp:62` |
| `lv_tick_get`, milliseconds | Display side timers: blink, return to Home, startup | `screen.cpp:787`, `:821`, `:1407-1408` |
| System time from the ADSBee | The clock in the header | `components/airgrep/adsbee/adsbee_clock.hpp:9-10` |

What survives to the `ViewState`: nothing about when a report was taken. `last_seen_us` stops at the mapping (`display_model.cpp:325`).

What the display would need to place a target between reports:

| Need | Level A | Level B | Level C |
|---|---|---|---|
| The age of each target's place when the `ViewState` was built, or its receive time in a clock the display shares | yes | yes | yes |
| The previous place of the same target | yes | for the correction | for the correction |
| Speed over ground and course in fractions | no | yes | yes |
| Turn rate | no | no | yes |
| Own speed, track and turn, with their age | no | no | yes |
| An identity that survives reordering | yes | yes | yes |

Identity exists: address and source (`view_state.hpp:66-67`). The radar ignores it today and compares by index (`radar.c:277-281`). Since the list is sorted by level and distance (`display_model.cpp:375-382`), a target changes its index when it overtakes another. An animation keyed by index would swap two symbols.

## 4. What smooth motion would touch

### Where the logic should live

The brightness controller is the pattern to follow: a hardware free class with state, a time step as input, host tests, and one parameter struct (`components/airgrep/brightness/brightness.hpp:72-100`). A motion module of the same shape would take "these targets at this time" and answer "where is each at time t".

Two seams are possible.

| Seam | How it works | For | Against |
|---|---|---|---|
| The display animates. `ViewState` carries motion and a time. | One `ViewState` per report as today. The radar asks the motion module for places on its own timer. | The application stays at 1 Hz. The seam stays small. The simulator and the screen comparison keep working per report. | The display now changes what it shows without a new `ViewState`. |
| The application pushes a `ViewState` per frame. | The mapping runs 30 to 60 times a second. | The rule holds literally. | The mapping sorts, filters, runs great circles for 60 targets and 60 tail places each, and allocates a vector (`display_model.cpp:406`). It also rewrites every subject on each call (`screen.cpp:1413-1450`). Far too heavy per frame, and the generations gate would have to open every frame. |

Recommendation: the first seam. The rule "the display changes nothing itself: the answer is a new ViewState" (`view_state.hpp:262-264`) is about user actions. It can stay true if it is read as: the display decides nothing. It draws a `ViewState` at a time, and the `ViewState` says how its targets move. The blink of the alert bars and the startup ripple already work this way (`screen.cpp:1407`). This reading needs to be written into `view_state.hpp` and `state.md` as a decision, because it is a real change of the rule.

### Work items

| # | Item | Files | Size | Risk | Tests around it |
|---|---|---|---|---|---|
| 1 | A producer of traffic `ViewState` on the device. Without it nothing moves on a panel at all. | New display task or loop job in `main/`, `main/display/rpi_touch_display_2.cpp` | About 150 lines. Needed with or without animation. | Medium. Stack size, locking against the traffic table, and the two loops. | `utility/test/test_display_model.cpp` covers the mapping, not the task |
| 2 | Motion module, hardware free: keeps the last two places per target by address and source, answers a place for a time. | New `components/airgrep/motion/` or beside the radar, with a host test | About 150 lines and 150 of tests | Low | New |
| 3 | A time in the seam: age of each place, or one build time per `ViewState`. | `view_state.hpp`, `display_model.cpp:153-192`, `screen.cpp:1132-1154`, `radar.h:24-40` | About 30 lines | Low. Two clocks meet here: `esp_timer` microseconds and `lv_tick` milliseconds. | `test_display_model.cpp` |
| 4 | The radar keeps targets by identity, not by index. | `radar.h:24-40`, `radar.c:253-293`, `screen.cpp:1132-1177` | About 60 lines | Medium. Enter, leave and reorder each need a rule. | `tools/check-behaviour.py`, the pinned band test |
| 5 | A frame timer that invalidates the radar while something moves, and stops when nothing does. | `radar.c` or `screen.cpp` | About 40 lines | Medium. It is the whole rendering cost. See the rendering document. | `hwtest 20` counts radar draws (`tools/render-study/README.md:16`) |
| 6 | Sub-pixel or at least per-pixel placement that does not shimmer. The symbol is rounded to a pixel once today (`radar.c:616`, `:631-632`). | `radar.c:617-657`, `radar_symbol_atlas.c` | About 40 lines | Medium. Rounding a slow target gives a visible 1 pixel step every few frames. | `utility/test/test_radar_labels.cpp` |
| 7 | Label stability: a label keeps its side while it stays acceptable. | `radar_labels.c:172-220`, `radar_labels.h`, `radar.h` user data | About 80 lines | High for the look. See section 5. | `test_radar_labels.cpp`, 7 cases, none about time |
| 8 | Fractional bearing, track and speed through the seam. | `view_state.hpp:74-81`, `display_model.cpp:181-183`, `screen.cpp:1138-1139`, `radar.h:29-30`, table code that reads the same fields | About 50 lines | Medium. The table and the tests read the integer fields. | `test_display_model.cpp`, `test_render_defaults.cpp` |
| 9 | Forward prediction and the correction when a report disagrees. | Motion module | About 120 lines and tests | Medium. The correction rule is the feel. | New |
| 10 | Stale data rule: how long a target is carried forward without a report, and what it looks like then. | Motion module, `radar.c` | About 40 lines | Medium. A `held` place must not keep flying (`traffic_table.cpp:147-149`). | New |
| 11 | Turn in the prediction. The walk along a turn exists for the dots. | `radar_track.c` (`radar_track_dots`), motion module | About 60 lines | Medium. The turn of ADS-B targets is an estimate over 10 s (`traffic_protocol.cpp:264-287`). | `utility/test/test_radar_track.cpp` |
| 12 | Own ship prediction: own speed, track and turn with their age, and the rotation of everything that hangs on the own track. | `view_state.hpp`, `display_model.cpp:119-151`, `:393-470`, `radar.c:295-325`, bands | About 250 lines | High. Tails are stored as offsets from one own position (`display_model.cpp:133-135`). They would have to be stored in a frame that does not move, or be transformed per frame. | `test_display_model.cpp`, `test_radar_bands.cpp`, `test_radar_sections.cpp` |
| 13 | A filter (alpha beta or similar) per target and for the own ship. | Motion module | About 150 lines and tests | High. Needs recorded flights to tune. | New, plus recorded data that does not exist |

Level A is items 1 to 7. Level B adds 8 to 10. Level C adds 11 to 13.

Item 1 is a cost of having a radar on the device at all. It is listed because the animation cannot be tried on a panel without it.

### The three levels against the seam

| | A | B | C |
|---|---|---|---|
| New fields in `Target` | age of the place | age, fractional track and speed | as B, turn already there |
| New fields in `ViewState` | build time | build time | own speed, track, turn and their age |
| State in the display | last two places per identity | last place, velocity, correction in progress | as B, plus own ship state |
| Where a wrong picture can come from | nowhere. Every drawn place lies between two reported ones. | a target that turned or stopped is drawn ahead of where it is for up to a round | as B, plus a wrong own turn swings the whole picture |
| What the pilot must know | the radar is about 1 s behind | nothing | nothing |

Level A is honest about data and dishonest about time: with a round of 1 s and the 1 s of interpolation, a drawn place is 1 to 2 s old. At 120 kt closing speed that is 60 to 120 m. Today it is 0 to 1 s old.

## 5. What gets harder

| Thing | Today | With motion | Where |
|---|---|---|---|
| Label placement | Each draw picks the cheapest of eight sides, from nothing. | A label would flip sides in the middle of a glide the moment another side becomes cheaper by one. It needs memory and a threshold, or the choice is made once per report and the label rides with the symbol. Riding is the cheap answer. | `radar_labels.c:194-212` |
| Label order | The first target chooses first. Order is by level and distance. | Two targets that swap rank swap who chooses first. Both labels can jump. | `radar_labels.h:38-40`, `display_model.cpp:375-382` |
| Ring boundary | Decided once per mapping with a band of 0.2 NM. | A predicted place can cross the ring between reports while the mapping still says inside. The motion module must clamp to the side the `ViewState` says, or the symbol leaves the ring before the table knows. | `display_model.cpp:295-298`, `:346-351` |
| Sections on the ring | Merged from whole degree bearings per report. | They would step while symbols glide. Animating them means animating merged ranges that split and join. Leave them stepping. | `radar.c:295-325`, `utility/test/test_radar_sections.cpp` |
| Tails | History, sampled once a second, the newest second first. Drawn from the symbol backwards. | The newest tail place is the last report. If the symbol runs ahead of it (B, C), the tail has to be stretched to the symbol, or a gap opens and closes every second. In A the symbol sits between tail places 0 and 1, so the tail has to be cut short instead. | `display_model.cpp:125-143`, `radar_track.h:36-43` |
| Dots ahead | Start at the nose of the symbol, from the reported place. | They ride with the symbol. In B and C they are the same curve the symbol flies along, so the symbol eats its own dots. That reads well, but the dot spacing is in seconds, so the nearest dot must slide away as a new one would appear. | `radar_track.h:13-21`, `radar.c:970-976` |
| Symbol heading | One of 36 directions. | A turning symbol snaps in steps of 10 degrees while its place glides. Finer steps multiply the cached masks. | `radar_symbol_atlas.c:15`, `:263` |
| Alert bars | Blink on a timer of their own. | No change. They must not share the frame timer, or a slow frame changes the blink. | `screen.cpp:1407` |
| Table | Values change at once. Order is frozen while a finger is down. | The table stays at the report rate. Then radar and table disagree by design for up to a round: the row says 1.4 NM while the symbol has moved on. This is a design decision, not a bug. | `docs/ui-design/design-language.md:129`, `docs/ui-design/interaction.md:93` |
| Design rule on motion | "Values and table rows change at once. No fades, no counting, no animated reorder." Zoom changes "at once, without animation". | Gliding symbols are a new kind of motion. The design language has to say why this one earns it. | `design-language.md:129`, `interaction.md:79` |
| Freeze rules | The table freezes order while touched. The radar has none. | Not harder for the radar. Do not freeze it: a frozen radar under a finger hides traffic. | `interaction.md:93` |
| Zoom | Range changes at once. | A range change during a glide must not animate from the old scale. The motion state is in nautical miles, so this is free if places are kept in NM and scaled at draw. | `radar.c:182-188`, `radar.c:629` |
| Simulator | Builds a `ViewState` per change and pushes it. | It needs to drive display time, or two runs differ. | `utility/remote/view.cpp:349-370` |
| Fixtures and screen comparison | A picture is one `ViewState`, rendered once. | Pictures need a defined instant. The simplest rule: a fixture renders at the report time, where animation offset is zero. Then all 45 design pictures stay valid. | `tools/check-screens.py`, `utility/device/fixtures.cpp` |
| Pinned band test | Sums what a band draws on empty radar. | Unaffected if bands keep stepping. | `utility/test/test_render_defaults.cpp` |
| Render study gates | "Skip unchanged widget invalidation" and the generations gate avoid radar redraws. | A frame timer bypasses both by intent. They stay useful when nothing moves. | `tools/render-study/README.md:44-45`, `screen.cpp:1271-1294` |
| Two displays | The radar works in pixels from the widget size. | Motion state in NM is display free. Placement rounding is per display. The Touch Display 2 has no LVGL variant yet. | `radar.c:150`, `radar.c:629` |
| Radar capacity | 32 targets inside the ring, each with 60 tail places. | Per frame work scales with both. Tail geometry is the expensive part per target. | `radar.h:13-14`, `radar.c:371-375` |

## 6. A staged path

Each stage can ship and be the last.

| Stage | What is built | What the pilot sees | Measure before the next |
|---|---|---|---|
| 0 | Item 1: a traffic `ViewState` reaches a panel once per report. No animation. | Today's picture, on the device. | How jumpy it really is on the panel, per range. The real interval and jitter of report rounds and of `#GNSS` frames, logged. Whether a round's burst and the history sample drift against each other. |
| 1 | Items 2 to 6, level A for the symbol only. Labels ride with the symbol, chosen once per report. Tails, dots, sections and the table step as today. | Symbols glide, one round late. | Frame time with the frame timer on, at 1, 12 and 32 targets (`hwtest 22` gives the baseline). Whether the 1 s lag is visible against the table. Whether riding labels collide. |
| 2 | Item 7, and tails and dots follow the symbol. | The whole target moves as one thing. | Whether tails that are cut or stretched look right in a turn. Cost of tail geometry per frame. |
| 3 | Items 8 to 10, level B. | Symbols at their true place. Small corrections on some reports. | The size of corrections on recorded traffic: how often above 2 pixels, how large in a turn. This decides whether C is needed. |
| 4 | Item 11. | Turning traffic follows its curve. | The error of the estimated turn for ADS-B targets against the next reports. |
| 5 | Item 12. | The picture turns with the own ship. | The own turn rate noise at low speed, and what a wrong own turn does to the picture. |
| 6 | Item 13. | Fewer corrections. | Needs recorded flights first. |

Stage 0 has no animation in it and is the largest unknown. Stage 1 answers the question "does it feel smooth" for the least code. Stage 3 is where the picture becomes right in time.

## Not established

- The real interval and jitter of report rounds. The code only says 1 s in a comment.
- The rate of the `#GNSS` frame and the configured rate of the receiver.
- How old a position is inside an ADS-B line when the ADSBee sends it. The line has no field for it.
- Whether FLARM's fix second and frame age are good enough to time a FLARM place. They are decoded and then unused.
- Frame times on the P4. All measurements in `tools/render-study/` are from the S3.
- The line counts above. They are estimates from reading, not from a prototype.
