# Bound table host verification

All five configurations matched their independent RGB565 references in all 315 captures. Every measured dirty refresh matched a forced full refresh. The table retained the same colors, outlines, arrow angles and text across the 41 widget transitions. [Summary](summary.csv) · [Every frame](frames.csv.gz)

Each configuration includes 35 Utility screenshots, 90 moving dirty/full pairs, nine warning dirty/full pairs, 25 generation transitions, 16 radar stress frames and 41 direct table transitions. Explicit zero uses the prior exact-angle renderer. The new production default, explicit 99329, 101377 with rings, and the prewarmed run use the prior 99617 renderer with identical 10° heading rounding. The directly exercised widget has its own frozen reference. Prewarming is exercised in full-screen paths. The focused table probe uses a cold atlas and virtual touch. [Reference digests](provenance.json)

For each direct table update, an LVGL display invalidate callback and flush callback count the union of pixels inside the table. The pointer press preserves aircraft identity while rows reorder. Action dispatch checks the target ID for mute, unmute and ownship. An identical row publication went from 153,600 flushed pixels to zero. A changed altitude flushed 5,488 pixels and a changed countdown flushed 1,290. Emptying the table clears the beyond-range divider and matches a full redraw. [Original events](reference-table-events.csv) · [Current events](table-events.csv)

The 1 MiB host LVGL heap had 10,768 fewer free bytes with four rows and 97,472 fewer with 32 rows on the third cycle. Draining the list returned it to 723,368 free bytes after each cycle. The largest block was 444,032 bytes after draining. [Heap samples](host-row-heap.csv) · [Capacity workload](../../table/capacity.cpp)

Replay on this checkout from the firmware directory. The ignored build directory preserves the pre-rework binaries and images. A clean checkout also requires the independently captured reference images. Changing the implementation under test cannot recreate those reference pixels.

```sh
old=build/render-study-visual/bound-table-reference
new=build/render-study-visual/bound-table
python3 tools/render-study/build-visual.py --stress "$new"
python3 tools/render-study/table/verify.py "$new" /tmp/airgrep-table-rerun "$old/screens" "$old/rows" "$old/warnings" /tmp/airgrep-table-report
"$new/table-capacity"
```
