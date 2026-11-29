# Radar motion between reports

An exploration, nothing is implemented. Set aside on 27 November 2026 with the specification decided: prediction with a damped correction, placement on quarter pixels for symbols, tails, dots and labels, headings in steps of 1 degree. The cost on the device is not measured. Traffic reports arrive about once a second, so the radar hops. The question was what a smooth radar would look like, what it costs to build and what it costs to draw.

| Open | When |
|---|---|
| `prototype.html` | To feel it. Two radars from the same simulated traffic, today's and the smoothed one, drawn at the panel's pixels, with every choice as a dial. `#batch=steps` and its siblings rerun the measurements. |
| [motion.md](motion.md) | For the design view: what moves, what must not, honesty about guessed positions, what the FAA says. |
| [complexity.md](complexity.md) | For the cost to build, from the code as it is, in three levels and a staged path. |
| [render-cost.md](render-cost.md) | For the cost to draw on the S3 and the P4, and the experiments that would settle the unknowns. |

## What the three studies found

| Question | Finding | Source |
|---|---|---|
| Where does the hop come from? | Mostly from the own ship. A turn at 3 degrees a second moves a Target on the ring by 9.2 px a second at every range. Traffic itself moves 1.2 px a second at 4 NM and 100 kt. | `render-cost.md`, `motion.md` |
| Does prediction help? | In the simulation the mean error falls from 6.1 px to 0.4 px in a fast crossing and from 2.7 px to 0.4 px in an own-ship turn. Predicting traffic without predicting the own ship is worse than today. | `motion.md` |
| Does interpolation help? | No. Gliding between the last two reports is smooth but a second late, and as wrong as today. | `motion.md`, `complexity.md` |
| Is the frame rate the limit? | No. Symbols sit on whole pixels, so a slow Target ticks one pixel at a time: 1.4 ticks a second at 100 kt and 4 NM, 4.8 per symbol in a turn. Placement decides smoothness. | `render-cost.md`, `motion.md` |
| Which placement is enough? | A quarter of a pixel is the first without a tick. The largest step is 0.35 px for slow traffic and 0.56 px in a turn at 30 frames a second. Half pixels tick twice as often. An eighth buys little. | `motion.md` |
| Do rotations already give it? | Inside a mask, yes: LVGL samples the source in 256ths of a pixel. The centre is pinned to whole pixels. A centre between pixels needs a rasteriser that takes an offset, about 60 lines, not written. | `motion.md` |
| What does it cost in masks? | 7.2 MB only if every kind is seen at every heading and offset. A frame draws 66 masks, 59 kB. A cache of 512 masks is 0.46 MB. The price moves to time: in a turn the S3 cannot rasterise the new masks fast enough. The P4 is not measured. | `motion.md`, `render-cost.md` |
| Can the picture learn from its own errors? | Partly. It is a tracking filter with a short memory, not AI. It finds the beat of late reports (1.29 to 0.62 px), an old track in a turn (heading error 17.8 to 1.5 degrees) and a missing rate of turn (13.5 to 0.6 degrees). | `motion.md` |
| What can it not learn? | The age of a place when it is the same in every report. That is the largest error in rough data: 3.06 px at 400 ms, whatever is learned, and 0.22 px when the report says its time. | `motion.md` |
| Where does learning hurt? | A learned turn with a 2 s memory wags a straight Target by up to 17 degrees. Differences taken relative to the own ship turn every symbol by 38 degrees on average in an own-ship turn. | `motion.md` |
| What can the boards draw? | The S3 redraws the radar in 45 to 84 ms, about 10 frames a second. No P4 measurement exists. 20 to 30 on the P4 is an estimate with low confidence. | `render-cost.md` |
| What does it cost to build? | About 450 lines for interpolation, 800 for prediction with correction, 1,400 with turn rate, own-ship prediction and a filter. Estimates from reading the code. | `complexity.md` |
| What makes it harder than it looks? | No traffic reaches a panel on the device yet. The radar redraws as one unit, has no memory of a Target between frames, and places labels from nothing each frame. No report time and no fraction of a degree reach the display. | `complexity.md` |
| Is it allowed? | FAA AC 20-172B expects traffic to be estimated forward to the time of display and names jitter as a fault. It also warns against smoothing that adds lag or position error. Coast limits are in TSO-C195b, which was not read. | `motion.md` |

## What was proposed, not decided

- Predict place and heading with the rate of turn, the own ship as well.
- Correct with a critically damped follow, no overshoot, and jump only past 40 px.
- Stop predicting after 3 s without a report. The symbol then stands still and looks different. The 3 s are a proposal, not a cited value.
- The table, the levels and the side of the ring stay at once a second.
- Decided by Mark on the prototype: quarter pixels, and everything follows that placement, labels too. Headings in steps of 1 degree.
- A label between pixels needs its glyphs drawn at an offset in both directions. The fonts hold whole-pixel glyphs today, so this is a cost on the device that is not yet estimated.
- The time of a place from the report: use the FLARM age that already arrives, and ask the ADSBee line for the age of an ADS-B position. Until then find the beat per Target.
- Learn speed and track with a memory of 5 s. Learn a rate of turn only for a source that gives none, with 10 s.
- Take the differences in the world, on the application side, never relative to the own ship.
- Not proposed: half pixels, an eighth, a learned turn on top of FLARM's, a beat shared by a source whose Targets report at their own moments.
- This is a new kind of motion. `design-language.md` says values change at once, so the rule would need a written exception.

## Not verified

- Mark has seen the prototype move and recorded it. On whole pixels a symbol ticks one pixel at uneven moments, 75 to 330 ms apart for a fast Target, and its label jumps with it. On quarter pixels symbols glide in steps of a quarter pixel.
- The first quarter-pixel recording still showed labels hopping a whole pixel up and down, 1.2 times a second. That was the browser: it puts the baseline of canvas text on whole pixels. Labels are now drawn as pictures and move with their symbol within a third of a pixel. Measured frame by frame, not yet seen by Mark.
- The dials now start at Mark's choices. The tables in `motion.md` were measured with the values each batch names, so they still hold, but any number that relied on the old starting values was not re-measured.
- The rough reports of the second round (noise, grids, ages, late reports) use assumed values. No report was recorded from the air.
- The offset rasteriser and the bounded mask cache are described, not built or timed.
- Every P4 number is an estimate.
- The real interval and jitter of reports on the device are not measured.

## The cheapest next steps

1. Open `prototype.html` and judge whether quarter pixels read as smooth: "Placement resolution" against whole and exact, with "A panel pixel is shown as" at 2 or more.
2. On the host, rasterise one symbol at quarter-pixel offsets in the Utility with a copy of LVGL's A8 transform, and time it. That settles what a mask costs when it is not in the cache.
3. Record a minute of real CSBEE lines with their receive times. That replaces every assumed value of the rough reports, the age above all.
4. Measure a radar frame on the P4 with the existing benchmark.
