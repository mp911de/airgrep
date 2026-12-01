---
status: accepted
---
# Bound display memory and preserve paint order

Place the LVGL pool in PSRAM. Represent an entire time zone list by its scroll height and instantiate only the visible rows. America alone can have 144 rows. Warm the radar caches after LVGL has drawn the welcome frame so their preparation does not delay the first picture.

Keep exposed pages visible during a transition. Once the header and an opaque page cover Home, allow LVGL to skip painting the obscured layers. Text and masks referenced by deferred draw tasks must survive dispatch. Finish earlier work before drawing directly to a buffer. The software renderer and blocking PPA can finish in dispatch when no draw thread is configured.

The Touch Display 2 scans portrait rows while the UI renders in landscape. Account for aligned scan lines in both orientations. The PPA needs cache-line-aligned rows and buffers containing whole cache lines. Divide the 240 MHz source by three to avoid horizontal timing compensation. The panel MCU retains its backlight across a restart, so an install shutdown must keep it blank.

The display task owns the large traffic buffers in external memory. Event handlers mark their portions of the model dirty. The display task takes the flags, updates those portions and keeps only the first targets in display order when storage fills. The CPU and PPA use the same counterclockwise rotation convention. Paint the black frame before waking the panel and stop the display task before handing the device to the ROM.

The caller owns LVGL, the panel and input drivers. Invoke the display interface from the LVGL thread. Stop repainting a dark panel. Restore a black frame before bringing its backlight up.
