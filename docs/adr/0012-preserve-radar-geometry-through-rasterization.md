---
status: accepted
---
# Preserve radar geometry through rasterization

Keep true geometric lengths for comparisons and path traversal. Round a target to its pixel once so its symbol, history and range circle agree. Lay labels clear of other labels, symbols, dots and the radar edge. Overlap with one ring is less costly than overlap with two. A dot beside a digit can be mistaken for part of its number.

Choose a dash boundary at the ring label. Paint recovery dashes over the rings so a route along the outer ring stays visible. Start a band sweep where its severity changes, give the most severe overlap priority, and represent a band crossing north as one wedge. Keep fills faint enough that underlying traffic remains readable.

Rasterize curved tails with subpixel coverage. Combine meeting caps and self-crossings once, including across fade steps. Count prediction dots backward from the end so the endpoint stays visible. Keep RGB565 blending consistent with LVGL at byte-rounding boundaries. The eight-lane Xtensa label test requires the coordinate, clearance and label extent together to fit a signed 16-bit lane.

Fade each tail segment according to age. Use the strongest coverage where strokes meet so a turn or self-intersection does not darken. Place the symbol's prediction clear of its nose along the curved path and end it exactly at the prediction horizon.

Use the own aircraft track as the radar axis. The tape centre always represents its current value. Use the accent colour for preventive guidance because grey already denotes other traffic and an empty tape. Tint the cached round-dot coverage when drawing to share it across levels and themes.

For a monotone major coordinate, keeping every sample within e of a candidate line bounds deviation from a prefix chord by 2e. Allow for floating-point rounding when replacing such a run by its endpoints. Scan a tail strip across its short axis, where both long edges have slope at most one. Reproduce the original float calculations at byte-rounding boundaries. Apply LVGL's mask-opacity combination only for masked rows.
