# Radar motion between reports: look and feel

An exploration, nothing is built in the firmware. The question: traffic reports once a second, so the radar hops once a second. What does it look like if symbols move between reports?

| Open | When |
|---|---|
| [prototype.html](prototype.html) | To feel it. Open the file in Chrome. Left is today, right is smoothed, the dials are below. |
| This file | For the reasoning, the numbers, the sources and the open questions. |

The prototype is throwaway. It copies geometry, colours and symbol paths from `../sketch/index.html` and simulates the traffic. It is not the design and not the firmware. Two other documents in this folder cover the code path and the rendering cost.

## How much actually moves

A symbol moves by speed times scale. The outer ring is 176 points at every range, so the scale halves with every range step.

| Relative speed | 2 NM | 4 NM | 8 NM | 16 NM | 32 NM |
|---|---|---|---|---|---|
| 100 kt | 2.4 px/s | 1.2 | 0.6 | 0.3 | 0.15 |
| 200 kt, two light aircraft head on | 4.9 | 2.4 | 1.2 | 0.6 | 0.3 |
| 250 kt | 6.1 | 3.1 | 1.5 | 0.8 | 0.4 |
| 450 kt | 11.0 | 5.5 | 2.8 | 1.4 | 0.7 |
| Own ship in a standard rate turn, a Target at the ring | 9.2 | 9.2 | 9.2 | 9.2 | 9.2 |
| The same, a Target half way out | 4.6 | 4.6 | 4.6 | 4.6 | 4.6 |

Values are for 800x480. The Touch Display 2 draws a point with 1.5 pixels, so its numbers are 1.5 times these.

What this says:

- The radar is track up. A turn of the own ship rotates the whole picture, 3 degrees a second. That is the largest hop on the radar, and it is the same at every range.
- Traffic itself hops visibly only at 2 and 4 NM, or when it is fast.
- From 8 NM up almost nothing moves a pixel a second. Smoothing changes nothing there, except in a turn.
- All of this is slow. The fastest case in the table is 11 px/s. Motion this slow is a drift, not an animation.

## Does it earn its place

The design language says: "Motion pulls attention, so each use has to earn it." And: "Values and table rows change at once. No fades, no counting, no animated reorder."

My reading: yes, on the radar and nowhere else, under the limits below.

- Today the radar is not still. It hops once a second. In a turn every symbol near the ring hops 9 px at once, every second, for as long as the turn lasts. A rhythmic hop is closer to a blink than a drift is. The design language already found that out for the alert bars: faster rates "were tried and distracted".
- A symbol that drifts at its own constant speed carries information the hop hides: which way it goes and how fast, read directly, without comparing two pictures.
- The picture is also more right. A report is up to a second old when the next one arrives. The numbers are in "What the prototype measures".

What it must not do:

| Rule | Why |
|---|---|
| Constant speed only. No easing in or out. | Easing is a gesture. It says "look, I moved". |
| No overshoot, ever. | A symbol that passes its place and comes back reads as a twitch. |
| A correction is never faster than it needs to be and never a slide across the radar. | A long slide shows a path the aircraft never flew. |
| Nothing moves in the table. Rows, values and their order still change once a second. | The table is read, not watched. |
| Levels and colours change at once. | An alert is not delayed by a motion. |
| No fade for a stale Target. | "No blur, no transparency" stands. |
| The alert bars keep their own rhythm. | They are the one motion meant to pull attention. |

What would change in the written rules, if this is taken up:

- `design-language.md`, Motion: a new row. "Radar drift, no token. A Target with a track moves between its reports at the speed and turn it reported. The own ship does too, so the picture turns evenly. Constant speed, no easing."
- The sentence "Values and table rows change at once" stays. It gets one exception by name: the place of a symbol on the radar.
- `design-language.md`, Radar: what a stale Target looks like, and for how long a place is predicted.
- `interaction.md`: nothing. Touch does not change.

## Honesty: a predicted place is a guess

What the firmware does today, checked in the code:

| Fact | Where |
|---|---|
| A Target stays for 60 s after its last report, then it is removed. | `traffic::kMaxAgeMs`, `components/airgrep/traffic/traffic.hpp:17` |
| A position counts as fresh for 1 s, after that as held. | `kFreshPositionMaxAgeUs`, `traffic_table.cpp:10` and `:147` |
| A Target is `predicted` only with a valid track, a valid speed and a speed above the minimum. | `main/display/display_model.cpp:144` |
| The rate of turn comes from the report for FLARM, from the last 10 s of positions otherwise. A turn slower than 1 degree a second counts as straight. | `kTurnWindowS`, `kTurnDeadBandDps`, `components/airgrep/traffic/traffic_protocol.hpp` |
| A Target at the ring stays on its side until it is clearly across. | `RadarPosition` in `view_state.hpp` |

The proposal fits these:

- **Who is predicted.** Only a Target that is `predicted` today. One without a track stands still, as now. The 30 s dots already use the same speed and turn, so the drift and the dots agree.
- **For how long.** A place is predicted for 3 s past the last report, then the symbol stands still. 3 s is a dial in the prototype. It covers two missed reports. Longer is more right for an airliner on a straight track and more wrong for a glider.
- **What a stale Target looks like.** It stands still, it loses its dots, and its symbol is hollow: the outline in its colour, the inside in the background. Shape still says the kind, colour still says the level. Standing still alone is not enough: a hovering helicopter also stands still.
- **Does a predicted symbol look different from a reported one.** No. Within the 3 s every symbol is predicted most of the time, so a mark would be on always and say nothing.
- **When the report returns.** If the difference is small the symbol follows it. Past 40 px it jumps. A slide over that distance would draw a flight that never happened.
- **The ring.** Inside or beyond is decided once a second, with the Target's report, as today. Otherwise a symbol could cross the ring on the radar while its row is still on the other side of the band in the table.
- **A Target in alert.** It drifts like any other. Its level, its colour and the alert bars change at once and come from the conflict engine, never from the drawn place.
- **The conflict engine never sees a drawn place.** It keeps working from reports.

Not solved: after 3 s a Target that still flies is drawn where it is not, and nothing but the hollow symbol says so. In the prototype a 100 kt aircraft that falls silent is 42 px off after 36 s at 4 NM. Today's radar is 46 px off in the same case and shows no sign at all.

## What the prototype measures

Error is the distance in panel pixels between a drawn symbol and the true place of its aircraft, sampled 60 times a second. A step is how far a symbol moves from one drawn frame to the next. 800x480, 30 frames a second, whole pixels, 120 simulated seconds each. The numbers come from the prototype's own batch runs (`prototype.html#batch=presets`), not from reasoning.

| Preset | Today: mean error | largest | largest step | Smoothed: mean error | largest | largest step |
|---|---|---|---|---|---|---|
| A straight crossing, 450 kt at 2 NM | 6.1 px | 22.6 | 22.8 | 0.4 px | 1.1 | 1.4 |
| A tight thermal circle, straight prediction | 1.7 | 5.2 | 5.1 | 0.4 | 0.9 | 1.4 |
| The same circle, turn known | 1.7 | 5.2 | 5.1 | 0.4 | 0.8 | 1.4 |
| A Target stops reporting | 5.0 | 75.1 | 5.0 | 3.6 | 70.2 | 1.4 |
| An own-ship turn, 3 degrees a second | 2.7 | 13.9 | 12.6 | 0.4 | 1.4 | 1.4 |
| The same turn, own ship not predicted | 2.7 | 13.9 | 12.6 | 4.0 | 10.8 | 1.4 |
| Late, jittery and missing reports | 14.9 | 59.2 | 47.1 | 2.7 | 16.7 | 2.2 |
| 32 Targets at 16 NM | 0.5 | 2.2 | 2.2 | 0.4 | 0.7 | 1.4 |
| 100 kt at 4 NM, own ship still | 1.1 | 2.9 | 3.0 | 0.4 | 0.7 | 1.4 |
| An own-ship turn on the Touch Display 2 | 4.0 | 20.8 | 18.4 | 0.4 | 1.7 | 1.4 |

These replace the first table of this document, which ran 40 s. Two things changed with the second round. A run is 120 s, so a silent Target drifts further and Targets leave and return more often. And a late report is now modelled as it happens: the place is taken on the beat of its source and the report arrives up to the jitter later, where the first round moved the moment of the place itself.

Reading it:

- A step of 1.4 px is one pixel diagonally. That is the floor on a panel that places symbols on whole pixels.
- The remaining 0.4 px of error is the same floor: rounding to a pixel.
- The thermal circle is 15 px across at 2 NM. Prediction error inside one second is a fraction of a pixel, with or without the turn. What the turn buys there is the heading: the glider symbol turns evenly, 20 degrees a second, where it otherwise snaps 20 degrees each second.
- At 16 NM today's error is half a pixel. There is nothing to smooth.

How the dials change the numbers:

| Change | Smoothed: mean error | largest step | What it means |
|---|---|---|---|
| No prediction, blend over 1000 ms (plain interpolation) | 8.4 px in the crossing | 1.4 | Smooth but always a second late. Worse than today's 6.1. |
| Own ship not predicted, traffic predicted | 4.0 in the turn | 1.4 | Worse than today. The traffic runs ahead of a picture that lags. |
| Correction: jump, rough reports | 2.7 | 13.2 | Right on average, but the symbol twitches when a report disagrees. |
| Correction: blend over 300 ms, rough reports | 2.7 | 2.2 | No twitch. The speed of the symbol steps at the start and at the end of every blend. |
| Correction: critically damped, stiffness 8 | 2.7 | 2.2 | No twitch and no step in speed. |
| Stiffness 16 | 2.7 | 3.2 | Corrects in 0.3 s, which starts to show as a nudge. |
| Stiffness 3 | 2.8 | 1.4 | Soft. Takes 1.6 s to settle, so two corrections overlap. |
| 10 frames a second, in the turn | 0.5 | 2.2 | Two pixel steps appear. |
| 20, 30 or 60 frames a second, in the turn | 0.4 | 1.4 | No difference in the numbers on whole pixels. |
| Quarter pixels, in the turn | 0.2 | 0.6 | See the next section. |
| Exact places, in the turn | 0.1 | 0.4 | The ideal. |

## Placement between pixels

Mark's reading after trying the prototype: it still feels steppy because nothing is placed between pixels, and a quarter of a pixel may be enough. The numbers agree.

The prototype now draws each radar at the pixels of its panel and shows one panel pixel as a whole number of screen pixels. A shape is rasterised at its place on a grid of 1, 1/2, 1/4 or 1/8 pixel, or at its exact place. That is the same picture as a coverage mask made at that offset and put on whole pixels. The browser resamples nothing.

### A measure of steppiness

Three numbers per symbol, in panel pixels, from one drawn frame to the next:

- The largest step.
- The typical step: the median over the frames in which the symbol moved.
- Ticks per symbol and second. A tick is a step of half a pixel or more with a still frame before and a still frame after it. That is the hop the eye catches: nothing, a jump, nothing. The half pixel is my threshold, not a cited one.

Smoothed radar, 30 frames a second, headings exact so that only the place steps, 120 s each (`#batch=steps`).

| Placement | 100 kt at 4 NM | 100 kt at 8 NM | 100 kt at 16 NM | Own-ship turn at 4 NM |
|---|---|---|---|---|
| Whole pixels | step 1.41, typical 1.00, 1.44 ticks | 1.41, 1.00, 0.72 | 1.41, 1.00, 0.37 | 1.41, 1.00, 4.75 |
| Half pixels | 0.71, 0.50, 2.73 | 0.71, 0.50, 1.45 | 0.71, 0.50, 0.74 | 0.71, 0.50, 6.53 |
| Quarter pixels | 0.35, 0.25, none | 0.35, 0.25, none | 0.35, 0.25, none | 0.56, 0.25, none |
| Eighth pixels | 0.18, 0.12, none | 0.18, 0.12, none | 0.18, 0.12, none | 0.53, 0.19, none |
| Exact | 0.04, 0.06, none | 0.02, below 0.06, none | 0.01, below 0.06, none | 0.43, 0.19, none |

The same on the Touch Display 2, where a point is 1.5 pixels:

| Placement | 100 kt at 4 NM | 100 kt at 8 NM | 100 kt at 16 NM | Own-ship turn at 4 NM |
|---|---|---|---|---|
| Whole pixels | 1.41, 1.00, 2.10 ticks | 1.41, 1.00, 1.07 | 1.00, 1.00, 0.56 | 1.41, 1.00, 5.93 |
| Half pixels | 0.71, 0.50, 2.42 | 0.71, 0.50, 1.33 | 0.71, 0.50, 0.65 | 1.12, 0.50, 3.10 |
| Quarter pixels | 0.35, 0.25, none | 0.35, 0.25, none | 0.35, 0.25, none | 0.90, 0.25, none |
| Eighth pixels | 0.18, 0.12, none | 0.18, 0.12, none | 0.18, 0.12, none | 0.73, 0.25, none |
| Exact | 0.06, 0.06, none | 0.03, below 0.06, none | 0.01, below 0.06, none | 0.65, 0.25, none |

Reading it:

- **Whole pixels tick.** A Target at 100 kt and 4 NM ticks 1.4 times a second, the picture in a turn 4.8 times a second per symbol. This is the steppiness Mark saw.
- **Half pixels do not help by this measure.** The ticks are half as large and twice as many.
- **A quarter pixel is the first resolution without a tick.** The largest step is 0.35 px, a quarter along each axis at once. In a turn the largest step is 0.56 px, and that is speed, not placement: 9.2 px a second is 0.31 px a frame at 30.
- **An eighth buys little.** In the turn the largest step goes from 0.56 to 0.53 px. For slow traffic it halves a step that is already below the tick threshold.
- **The mean error follows:** 0.35 px on whole pixels, 0.11 on quarters, 0.04 exact, for 100 kt at 4 NM.
- **So a quarter pixel is enough by the numbers.** Whether a quarter pixel step every fifth of a second reads as gliding is for the eye. The dial is there.

Frame rate at quarter pixels (`#batch=rates`):

| Frames a second | Slow traffic: largest step | Own-ship turn: largest step | Frames in which nothing moved, 100 kt at 4 NM |
|---|---|---|---|
| 10 | 0.35 px | 1.35 | 47 % |
| 20 | 0.35 | 0.79 | 72 % |
| 30 | 0.35 | 0.56 | 81 % |
| 60 | 0.35 | 0.35 | 90 % |

Slow traffic gains nothing from more frames: at 30 a second four frames of five repeat the picture before. The turn is what uses the frame rate. With quarter pixels 20 frames a second leave steps of 0.8 px in a turn, 30 leave 0.6.

### Headings step too

The atlas holds a symbol every 10 degrees (`radar_symbol_atlas.c:15`, `:263`). In an own-ship turn of 3 degrees a second every symbol snaps by 10 degrees every 3.3 s, in one frame. Placement between pixels does not touch that. The prototype has the dial: 10, 5, 1 degrees and exact. Measured largest turn of a symbol in one frame: 10, 5, 1 and 0.1 degrees (`#batch=headings`). Finer headings multiply the masks, see below.

### What the atlas does today, and what Mark's remark gets right

"With rotations we already get subpixel positioning" is right about the inside of a mask and wrong about its place.

| Step | What happens | Where |
|---|---|---|
| Heading | Rounded to the nearest of 36 steps of 10 degrees. | `radar_symbol_atlas.c:15`, `:263` |
| Rotation and scale | LVGL walks the mask's pixels and computes for each the place in the 64 px source, in 256ths of a source pixel. | `lv_draw_sw_transform.c:230-231`, `:250-255` |
| Sampling | Four source pixels are blended by that fraction. Antialiasing is on by default at 16 bit colour. | `lv_draw_sw_transform.c:373-396`, `lv_draw_image.c:54` |
| Centre | The pivot is a whole source pixel, the middle of the source. The atlas refuses anything else. | `lv_draw_sw_transform.c:160-161`, `radar_symbol_atlas.c:257`, `radar.c:607-608` |
| Place | The trimmed mask is put on whole panel pixels. | `radar_symbol_atlas.c:193`, `:270` |

So the edges of a rotated symbol already fall between pixels, with a precision of 1/256. Only the centre is pinned twice: to a whole source pixel and to a whole panel pixel. A centre between pixels is one added constant in the start of that walk (`x0_ups`, `y0_ups`). The descriptor cannot say it: the pivot is a pair of whole numbers, and one source pixel is 0.65 panel pixels at the radar's scale (167 of 256, `radar_outline.h:11`), so moving the pivot by one source pixel is not a quarter either.

What it would need:

- **A rasteriser that takes the offset.** Either a small change in LVGL's transform, or the A8 path copied into the atlas with two more parameters. I estimate about 60 lines. Not written.
- **The key of a mask grows** from kind, scale and heading to kind, scale, heading and one of 4 x 4 offsets.
- **`radar.c` keeps places as fractions** and hands the atlas the whole pixel and the quarter. Today a place is an `lv_point_t`.

Memory, from the measured atlas of today: 508 masks in 451,528 bytes when full (`render-cost.md`, from `results/RESULTS.md`), 889 bytes a mask on average.

| Atlas | Masks | 800x480 | Touch Display 2, masks 2.25 times as large (estimate) |
|---|---|---|---|
| Today, every heading, whole pixels | 508 | 0.45 MB | 1.0 MB |
| Every heading at 4 x 4 offsets, filled as needed | 8,128 | 7.2 MB | 16.3 MB |
| What one frame draws: 32 Targets and the own ship, symbol and outline | 66 | 59 kB | 132 kB |
| One Target flying straight: its heading at 16 offsets, symbol and outline | 32 | 28 kB | 64 kB |
| A cache bounded to 512 masks, least recently used first out | 512 | 0.46 MB | 1.0 MB |
| The same, outlines kept on whole pixels | 512 | 0.46 MB | 1.0 MB, twice the Targets served |

- **`render-cost.md` got its 7.2 MB by multiplying the full atlas by 16.** That is the size if every kind is seen at every heading at every offset. It is an upper bound, not what a flight needs.
- **Fewer entries do.** A frame draws 66 masks. A bounded cache the size of today's full atlas holds eight frames' worth. The file already has a bounded mode with 32 slots for the render study (`radar_symbol_atlas.c:15`, `:202`).
- **The price moves from memory to time.** A mask that is not in the cache is rasterised, about 3.7 ms a symbol on the S3 (`render-cost.md`). Slow traffic asks for a new offset about five times a second per Target until its 16 are in. An own-ship turn changes the heading step of every symbol every 3.3 s, and each new heading needs its offsets again: about 10 masks a second per Target with outline, 300 a second for 32 Targets. That is more than a second of S3 time per second. The S3 cannot do this in a turn. For the P4 no rasterising time is measured.
- **The outline does not need the quarter.** It is a 2 px halo in the background colour. On whole pixels it sits at most half a pixel off its symbol. That halves the misses. Not tried in the prototype.
- **Shifting a cached mask when it is drawn** (a blend of two neighbours per axis) needs no extra memory. It softens the mask by an amount that changes with the offset, so a slow symbol would breathe between sharp and soft. Not tried.
- **Memory on the boards:** the S3 has 8 MB of PSRAM (`README.adoc:22`), so the full 4 x 4 atlas does not fit beside everything else. The P4 module is named for 32 MB (`sdkconfig.board.p4:3`, from the part name, not checked against a datasheet).

### Labels

A label is glyphs, and LVGL places a glyph on whole pixels (`lv_draw_label.c:668-672`). When the symbol moves in quarters, the label can do three things. The dial "Labels" has them.

| Label | What it does | Label against symbol, px a frame | Label turns back, per symbol and minute, rough reports |
|---|---|---|---|
| Whole pixels, nearest to the symbol | Jumps one pixel when the symbol crosses a half. It is at most half a pixel off. | 0.10 at 4 NM, 0.34 in a turn | 0.3 for slow traffic, 2.3 in a turn |
| Whole pixels, moved after a full pixel | Waits until the symbol is a full pixel away, then follows. It is at most a pixel behind. | the same | 0.0 for slow traffic, 1.8 in a turn |
| Between pixels, as the symbol | Moves as one piece with the symbol. Needs glyph masks at offsets, which LVGL does not have. | 0 | 7.7 to 11.7, each a quarter pixel with the symbol |

- **The label cannot avoid moving against its symbol** unless its glyphs are drawn between pixels too. On whole pixels it shifts against the symbol by a tenth of a pixel a frame on average, in steps of one pixel.
- **What must not happen is flicker:** a label going back and forth while its symbol hovers at a boundary after a correction. The second choice removes that for slow traffic. I would take it.
- **Glyphs between pixels** would be a second font cache at offsets, for three characters and a trend mark per label. Not costed, and against how the fonts were just made to sit on whole pixels.

## Learning from the difference between prediction and report

Mark's idea: compare where the prediction put a Target with where the next report says it is, keep those differences for about 5 s, and correct the prediction from them. "Should we call it AI?"

No. It is a tracking filter with a short memory. The textbook name is an alpha-beta filter, here in the form of a residual estimator over a window: the last few differences are averaged and fed back. Nothing is trained and nothing is kept longer than the window. It is still a good idea in two places, and the experiment found one thing it cannot do.

### What it can learn, and what it cannot

Per Target the prototype keeps the differences of the window (2, 5 or 10 s), split into along the track and across it. Three things can be read from them, each a dial:

| Learned | From | Fed back as |
|---|---|---|
| Speed and track | The mean difference along the track per second, and across it per distance flown | A corrected speed and a corrected track |
| Rate of turn | The difference across the track, which grows with the square of the time in a turn | A rate of turn added to the reported one |
| The beat of the source | Arrival times. A source takes its places on a steady beat and delivers them late by varying amounts. The earliest arrivals of the window say where the beat lies. | The time a place is taken to be from |

What it cannot learn is the age of a place when that age is the same in every report. I expected the opposite when I wrote the brief for this round. A constant delay leaves no difference: each report is late by the same amount, so the next one lands exactly where the last one predicted. The picture is behind by speed times delay, and nothing in the stream says so.

Measured, one roughness at a time, quarter pixels, 120 s (`#batch=causes`). Mean error in panel pixels, heading error in degrees where it matters.

| Roughness | Scene | Nothing learned | Speed and track | Rate of turn | The beat | The report says its time |
|---|---|---|---|---|---|---|
| Every place 400 ms old | Crossing, 450 kt at 2 NM | 3.06 | 3.06 | 3.06 | 3.06 | 0.22 |
| ADS-B places older by up to a further 500 ms | Crossing | 2.02 | 2.03 | 2.02 | 2.02 | 0.22 |
| Reports late by up to 300 ms | Crossing | 1.29 | 1.30 | 1.29 | 0.62 | 0.22 |
| Track 1 s old | Thermal circle | 0.32, heading 17.8° | 0.17, 1.5° | 0.24, 8.4° | 0.32, 17.8° | 0.32, 17.7° |
| No rate of turn from the source | Thermal circle | 0.17, heading 13.5° | 0.12, 4.9° | 0.12, 0.6° | 0.17, 13.5° | 0.17, 13.5° |
| Noise of 5 m | Crossing | 0.37, heading 0.0° | 0.40, 0.5° | 0.38, 0.7° | 0.37 | 0.35 |
| Noise of 5 m | Thermal circle, FLARM gives the turn | 0.29, heading 0.5° | 0.32, 2.1° | 0.30, 3.1° | 0.29 | 0.29 |

All of it together, with the rough values of the prototype (`#batch=learn`):

| Scene | Nothing learned | All three learned | The report says its time | Both |
|---|---|---|---|---|
| Crossing, 450 kt at 2 NM | 4.46 | 4.26 | 0.31 | 0.36 |
| Thermal circle, straight prediction | 0.62 | 0.45 | 0.53 | 0.24 |
| Own-ship turn | 0.53 | 0.51 | 0.18 | 0.19 |
| 32 Targets at 16 NM | 0.23 | 0.22 | 0.10 | 0.10 |
| The normal scene at 4 NM | 0.64 | 0.61 | 0.13 | 0.15 |

Reading it:

- **The age of a place is the largest error in rough data, and learning does not see it.** 3.06 px with every place 400 ms old, whatever is learned. With the time of the place in the report it is 0.22.
- **The lever is data, not learning.** A FLARM line already carries the fix second of the Target and the age of the last frame (`traffic_protocol.hpp:68-70`), and nothing uses them. An ADS-B line carries no time (`complexity.md`, section 1). The ADSBee builds that line, so it could add the age of the place.
- **The beat is worth learning where reports arrive late by varying amounts:** 1.29 to 0.62 px in the crossing. It is also the cheapest of the three.
- **Speed and track earn their place in turns with an old track:** the heading error falls from 17.8 to 1.5 degrees. In straight flight they add a little noise and nothing else.
- **The rate of turn earns its place only where the source gives none:** heading error 13.5 to 0.6 degrees. Where FLARM gives it, learning it on top makes the heading six times worse under noise (0.5 to 3.1 degrees).
- **Position errors are small throughout.** Apart from the age, everything here is below a pixel. What the learning changes is mostly how true the heading of a symbol is.

### Where learning hurts

Each of these is a preset (`#batch=hurts`).

| Case | Without | With | What happens |
|---|---|---|---|
| Noise taken for a turn: 5 m of noise, 100 kt straight, rate of turn learned, memory 2 s | heading error 0.0°, largest 0° | 2.9°, largest 17° | Two noisy places look like a bend. The symbol wags. |
| The same with a memory of 5 s, and of 10 s | 0.0° | 1.5° and largest 9°, 0.6° and largest 4° | A longer memory averages the noise out, and answers a real turn later. |
| The same at 2 s, half of each difference believed, and a fifth | 0.0° | 1.4° and largest 9°, 0.4° and largest 3° | Believing less is the alpha and beta of the textbook filter. |
| Speed and track learned under the same noise, memory 2 s, 5 s, 10 s | 0.0°, error 0.29 px | 1.9° and 0.36 px, 1.0° and 0.32, 0.5° and 0.31 | Milder, but never a gain in straight flight. |
| Thermal circle, FLARM gives the turn, turn learned on top, memory 2 s, 5 s, 10 s | 0.5°, largest 1° | 5.6° and 28°, 3.1° and 16°, 1.9° and 11° | Learning what the source already knows only adds noise. |
| The own ship in every difference: differences taken relative to the own ship, own ship in S turns and not predicted | heading error 0.0° | 38°, largest 80° | The own ship's turn is read as every Target's change of track. Symbols point the wrong way. |
| The same frame, own ship predicted, 10 m of noise on its place | 0.1° | 2.6°, largest 10° | Every Target wobbles together with the own ship's noise. |
| A beat shared by a source, Targets each reporting at their own moment, 7 and 32 Targets | per Target: 0.15 and 0.13 px, largest 0.8 and 0.6 | shared: 0.19 and 0.19 px, largest 1.4 and 1.5 | One beat does not fit Targets that report at different moments. Still better than no beat on average (0.23 and 0.21), worse at its largest (1.2). |
| A beat shared by a source that delivers all its Targets at once | per Target 0.71 px | shared 0.47 | Here sharing is right and better: more arrivals to find the beat from. |
| Every place 400 ms old | 3.06 px | 3.06 px | Nothing is learned, nothing is harmed, the error stays. |

One more, found while building it: a learned rate of turn of nearly nothing (1e-13 degrees a second, left over from rounding) sent a symbol 25 px away for a frame. The circle formula divides by the rate. Anything that feeds a learned rate into a prediction needs the dead band first. The firmware has one of 1 degree a second for the reported rate (`traffic_protocol.hpp:101-102`).

### What it would cost in the firmware

| | |
|---|---|
| State per Target | The differences of the window: along, across, time between reports, speed. Five reports of four numbers are 80 bytes. The beat: five offsets and a reference, 28 bytes. About 110 bytes. |
| For how many | The table holds up to 512 Targets (`traffic.hpp:16`): 56 kB if all learn. The radar draws 32: 3.5 kB if only those do. |
| Work per report | One prediction from the report before (two sines and cosines), two products for along and across, sums over at most ten entries. Some 50 floating point operations. Not measured on a board. |
| Where | In the hardware-free motion module that `complexity.md` proposes, on the application side of the seam. It must see places in the world and the time a line was received. The display sees places relative to the own ship, and that is the case that went wrong above. |
| Against the levels of `complexity.md` | It is the "filter" of level C, now with a shape and a size. It replaces nothing in A or B. In the prototype it is 45 lines. With tests I estimate 150 to 200 in the firmware. |

The simulation behind these numbers, and what is assumed:

| Dial | Rough value | Where it comes from |
|---|---|---|
| ADS-B grid of a place | 5 m | The CSBEE line gives 5 decimals of a degree, 1.1 m (`components/airgrep/test/test_traffic.cpp:30`). Both sources are stored as `float` (`traffic_protocol.hpp:44`), whose step near 54° north is about 0.4 m (my arithmetic). The 5 m is the resolution of an airborne position in the ADS-B message itself, from memory, not checked. |
| FLARM grid of a place | 1 m | The line gives 7 decimals (`test_traffic.cpp:33`). What FLARM resolves over the air I did not find. Assumed. |
| Noise of a place | 3 m ADS-B, 2 m FLARM, 1 m own ship | Assumed. Drawn fresh for every report, where real GNSS error drifts slowly. That makes the simulation harsher on the learning than the air would be. |
| A place is older by | 300 ms ADS-B and up to 500 ms more, 200 ms FLARM | Assumed. Nothing in the code measures it (`complexity.md`, "Could not establish"). |
| A report arrives late by up to | 100 ms | Assumed. |
| Reports that go missing | 10 % | Assumed. |
| Track and speed are older by | 500 ms | Assumed. Speed is whole knots in the firmware (`traffic_protocol.hpp:47`). |
| Rate of turn | From FLARM, else from how 10 s of places bend | As the firmware does (`traffic_protocol.cpp:260-290`). The scenes have no turning ADS-B Target, so this path is hardly exercised. |

## The feel: what I would ship

| Dial | Value | Why |
|---|---|---|
| What is predicted | Place and heading, with the rate of turn | The firmware already has `turn_dps`. Straight alone leaves the heading snapping in a circle. |
| Own ship | Predicted the same way, place and track | This is the larger half of the gain, and without it the result is worse than today. |
| Correction | Critically damped follow, stiffness 8 per second | 95 % of a difference is gone in 0.6 s, before the next report. The symbol never passes its place, and its speed has no step. |
| Jump instead of follow | Past 40 px | No slide across the radar. |
| Predict for at most | 3 s, then hollow and still, no dots | Two missed reports are bridged, a silent Target is marked. |
| Frame rate cap | 30 | On quarter pixels 30 leaves steps of 0.6 px in a turn, 20 leaves 0.8. Slow traffic needs neither. |
| Symbols, tails, dots | On quarter pixels | The first resolution without a tick. An eighth buys little. See "Placement between pixels". |
| Labels | On whole pixels, moved after a full pixel | No flicker. Glyphs between pixels are a second font cache. |
| Headings | Finer than 10 degrees if the mask cache allows | A 10 degree snap every 3.3 s in a turn is the step that is left. |
| Time of a place | From the report, once the ADSBee line carries it. Until then the beat per Target. | The age of a place is the largest error and cannot be learned. |
| Speed and track | Learned, memory 5 s | Fixes an old track in a turn. Costs about 1 degree of heading noise in straight flight. |
| Rate of turn | Learned only for a source that gives none, memory 10 s | Where the source gives it, learning adds noise. |
| Differences | Taken in the world, on the application side | Relative to the own ship they turn every symbol the wrong way. |
| Labels move | With their symbol, not only when a report arrives | See below. |
| Tails and dots | Tail ends at the drawn symbol. Dots start from it. | Otherwise the symbol leaves its own tail. |
| Table, levels, ring side | Once a second, as today | Read, not watched. |

What is clunky, and why, in terms of motion. I derive this from the model and the numbers. I could not watch it move, see "Not verified".

- **Plain interpolation.** The symbol glides to where the aircraft was a second ago. It is smooth and it is late, and a pilot comparing it with the window sees traffic ahead of its symbol.
- **Traffic predicted, own ship not.** In a turn the traffic moves on while the frame waits, then the frame catches up. Everything swims against the rings.
- **Jump corrections.** Most of the time nothing shows, because the prediction is right to a fraction of a pixel. With late or missing reports a symbol twitches by up to 11 px, at random moments. A rare twitch draws the eye more than the regular hop did.
- **Blend at constant speed.** Every correction adds a second speed on top of the drift for 300 ms and then removes it. The symbol surges and settles once a second.
- **High stiffness.** The same surge, shorter and sharper.
- **Labels that move only with a report.** The symbol drifts away from its own label and the label then jumps after it. In a turn they separate by up to 9 px. The label swims.
- **Whole pixels at slow speeds.** A symbol that moves 1.2 px a second does not glide. It ticks one pixel every 0.8 s. Mark saw this as steppy, and the tick count agrees: 1.4 ticks a second per symbol on whole pixels, none on quarters. Set "Placement resolution" to compare.
- **Half pixels.** Twice as many ticks, each half as large. Not a step towards smooth.
- **A learned rate of turn with a short memory.** The symbol wags by up to 17 degrees on straight traffic. It reads as nervous.
- **Label side.** The sketch chooses the side of each label so labels do not collide, once per picture. If that choice ran every frame, labels would flip sides while symbols pass each other. The prototype keeps one fixed side and does not show this. The choice should stay at report rate.

## What established traffic displays do

One primary source, read in full text: FAA Advisory Circular 20-172B, "Airworthiness Approval for ADS-B In Systems and Applications", 20 May 2015, https://www.faa.gov/documentLibrary/media/Advisory_Circular/AC20-172B.pdf. airgrep is not certified equipment, so this is a reference for good practice, not a requirement. I did not check whether a later revision exists.

| Passage | Quote | What it means here |
|---|---|---|
| 2-8.c(2) | "The total latency to receive, process, and display traffic data must be less than 3.5 seconds. The traffic time of applicability must be within 1 second of the time of display." | Certified displays are expected to draw traffic where it is now, not where it was. |
| Appendix A, 4 | "Demonstrate by analysis that the traffic displayed to the flight crew has been estimated forward to be within 1 second of the time of display." And: "The actual estimate for each individual piece of traffic will vary as the received ADS-B messages arrive asynchronously." | Estimating forward is the normal case, per Target, each with its own age. |
| 3-3.a(9)(a) | "Movement of displayed target information should not result in objectionable jitter, jerkiness, or ratcheting effects." | The 1 Hz hop at close range and in a turn is what this names. |
| 3-3.a(9)(b) | "Movement of displayed target information should not blur, shimmer, or produce unintended dynamic effects such that the information becomes distracting or difficult to interpret." | The limit on the other side: no effects. |
| 3-3.a(9)(c) | "Filtering or coasting of data intended to smooth the movement of CDTI displayed target information should not introduce significant positioning errors or create system lag that makes it difficult to perform the intended task." | Smoothing by lagging is named as the thing to avoid. That is the plain interpolation above. |
| 2-8.c(2) | "They do not address data age issues while the system is waiting to receive the next position report for an existing track. Data age and timeout requirements are handled separately for each application in TSO-C195b compliant equipment." | How long a track may coast is defined elsewhere. I do not have that number. |
| Glossary | "Extrapolation. The process of predicting a track's state forward in time based on the track's last kinematic state." "Coast Interval. The elapsed time since a report from any source has been correlated with the track." | The words for what this document calls prediction and age. |

What I could not find:

| Looked for | Result |
|---|---|
| RTCA DO-317B or TSO-C195b: data age limits and timeouts per application | Not free to read. No number found. The AC points there. |
| TCAS II (DO-185): how long a track coasts before it leaves the display | Only a patent that mentions dropping a track after "six surveillance periods". That is one implementation, not the standard. Not used. |
| Garmin: whether a symbol moves between updates | Not found. A search result quotes a G3X pilot's guide: "traffic position updates typically occur every three to thirteen seconds. Therefore, TIS-B traffic may be displayed with degraded positional accuracy." I saw the snippet only and did not open the page. |
| ForeFlight: the same | Nothing found. |
| A stated number for a coast limit on a display | Nothing found. The 3 s here is my proposal, not a cited value. |

## Open questions for Mark

1. Whole pixels: answered by Mark, it reads as steppy. Open now: is a quarter pixel enough to the eye, as it is by the tick count? Set "Placement resolution" to quarter, eighth and exact and compare, at "A panel pixel is shown as" 2 or more.
2. The coast limit: 3 s, or longer for Targets that fly straight?
3. The stale look: is a hollow symbol right, and is it worth a second mask per kind of symbol?
4. Should the drift exist at every range, or only at 2 and 4 NM and in turns, where it shows?
5. The own ship: its position and track come from the GNSS receiver once a second. Is predicting the own track acceptable when the turn has just begun or ended? The first second of a turn is then drawn straight.
6. Does the tail stay the real past path, with only its last piece attached to the moving symbol, as in the prototype?
7. Is the 40 px jump limit right, or should a returning Target always jump?
8. The time of a place: can the ADSBee line carry the age of an ADS-B position, and should the FLARM age that already arrives be used? This is worth more than any learning.
9. Labels: is a label that waits a full pixel before it follows acceptable, or must it sit as tight as half a pixel?
10. Headings: is the 10 degree snap of a symbol in a turn acceptable once places are smooth?

## Not verified

- I did not see it move, in either round. I loaded the prototype in headless Chrome, ran its batches (`#batch=steps`, `rates`, `headings`, `labels`, `presets`, `dials`, `learn`, `causes`, `hurts`), read the numbers and looked at stills. The console showed no errors. Whether a quarter pixel reads as smooth is Mark's to judge in a real browser.
- The presets of the first round are ideal: no noise, exact speed and track, the rate of turn known at once. The second round adds noise, grids, ages, late reports and an old track as dials. Their rough values are assumptions, listed with the learning. No report was recorded from the air.
- The tick threshold of half a pixel is mine. A different threshold moves the line between half and quarter pixels in the tables, not the order.
- Placement between pixels is drawn by the browser's rasteriser at the panel's pixels. The firmware's mask comes from a 64 px source through a four pixel blend and is a little softer. The steps are the same, the edges are not.
- The offset rasteriser, the bounded cache, the outline on whole pixels and the shifted mask are described, not built. Their times on a board are not measured.
- The scenes have no turning ADS-B Target, so the turn read from 10 s of places is hardly tested.
- Noise is drawn fresh for each report. Real GNSS error drifts, which would be kinder to the learning.
- The own ship reports on the same second as the traffic picture. Real GNSS and traffic timing are not aligned.
- Label placement is one fixed side, not the sketch's collision rule. Symbols overlap in the 32 Target scene.
- The dots follow a simplified form of the sketch's rule.
- Canvas in a browser is not LVGL. Frame pacing, tearing and the cost of redrawing are the other two documents' subject.
- AC 20-172B was read as extracted text. Paragraph numbers are from its headings, page numbers were not checked.
