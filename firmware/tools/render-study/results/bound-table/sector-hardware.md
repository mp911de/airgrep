# Recovery outline measurements on the S3

The S3 Plus ran at 240 MHz with 80 MHz octal PSRAM, 64-byte data-cache lines and a direct 800×480 RGB565 framebuffer. Each measurement forces a complete redraw of the twelve-contact traffic scene. Frame timings exclude panel transfer. The console prints the firmware ELF digest for each test. [Device transcript](sector-hardware.txt)

`hwtest 23 MASK` toggles only the recovery outline between two draws at identical model state. The test alternates the draw order over 20 pairs. The reported p95 is the 19th sorted difference between outline-on and outline-off drawing time. Cold cost is one difference after releasing the recovery cache for that case. LVGL task counts and phase timers use separate frames. The submission timer can include software drawing executed synchronously inside LVGL. [Paired results](sector-hardware.csv)

The single-sector cases cover 1°, 45°, 180°, 359°, 360°, north crossing and a moving half circle. Fragmentation cases use eight or 32 sectors, stationary or moving. In `moving32`, 32 equal sectors advance by 3° per frame. In `mixed32`, 32 distinct sectors vary in position and width. The CSV compares the native RGB565 pixels of frame 20 with the production renderer at the same geometry. The phase probe captures frame 21. [Fixture and timing code](../../../../components/hwtest/render_benchmark.cpp)

The ELF and trial columns identify each physical pass. The first experimental image covers nine cases. The second adds moving eight-sector coverage. The third and fourth add static and independently changing 32-sector cases. Comparisons between final candidates use the same fourth ELF. Cache bytes measure retained recovery storage in the LVGL pool. Every run restores the previous renderer selection.

The 24 hardware sweeps completed 5,180 measured pairs across 12 masks and four firmware images. On the final image, masks 33653761, 67208193 and 83985409 each passed all 21 dirty versus full frame checks in `hwtest 19`. The final `hwtest 15` passed with the normal selection. Uptime reported healthy after 11 minutes with 143 KiB of free internal RAM and 5,598 KiB of free PSRAM.
