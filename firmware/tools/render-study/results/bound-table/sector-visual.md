# Recovery outline image checks

The comparison uses RGB565 output from the 800×480 host renderer. Reference mask 99329 keeps the production 10° aircraft icons and recovery drawing. Each variant rendered 422 frames across 35 UI fixtures, 180 moving frames, 16 stress frames, 82 sector frames, 21 moving32 layouts and 88 mixed32 comparisons. All 134 dirty redraws matched their corresponding forced full redraws for every variant. The prepared-spoke build also reproduced all 334 earlier captures for each of the eight existing control configurations.

| Recovery renderer | Largest change per frame | Largest tolerant score loss | Strict 0.15% | Tolerant 5 pp |
|---|---:|---:|---|---|
| [Temporary mask per dash](sector-visual-99333.csv) | 0 pixels | 0 pp | Pass | Pass |
| [Native lines](sector-visual-99337.csv) | 14,093 pixels, 3.6701% | 0.0253 pp | Fail | Pass |
| [Fixed-phase octants](sector-visual-361473.csv) | 16,644 pixels, 4.3344% | 4.1346 pp | Fail | Pass |
| [Exact tiled masks](sector-visual-1147905.csv) | 0 pixels | 0 pp | Pass | Pass |
| [Packed flash octants](sector-visual-2196481.csv) | 16,644 pixels, 4.3344% | 4.1346 pp | Fail | Pass |
| [Packed flash octants with per-wedge return phase](sector-visual-4293633.csv) | 16,644 pixels, 4.3344% | 4.1346 pp | Fail | Pass |
| [Fast tiled masks preserving perimeter phase](sector-visual-8487937.csv) | 255 pixels, 0.0664% | 0 pp | Pass | Pass |
| [Prepared spokes preserving perimeter phase](sector-visual-16876545.csv) | 247 pixels, 0.0643% | 0 pp | Pass | Pass |
| [Packed flash octants with seven return phases](sector-visual-33653761.csv) | 16,644 pixels, 4.3344% | 4.1346 pp | Fail | Pass |
| [Seven return phases with clipped drawing and clearing](sector-visual-cropping.csv) | 16,644 pixels, 4.3344% | 4.1346 pp | Fail | Pass |
| [Prepared spokes with clipped drawing and clearing](sector-visual-cropping.csv) | 247 pixels, 0.0643% | 0 pp | Pass | Pass |

The final build reproduced every pixel in all 422 saved frames for the aligned prepared-spoke renderer (16876545) and the seven-bank renderer (33653761). Cropping the draw and clear rectangles to the radar disk produced identical frames for both the seven-bank (67208193) and prepared-spoke (83985409) variants. The comparisons include the first draw, reuse, resizing and dense-to-sparse transitions. [Counts and image hashes for every comparison](sector-visual-cropping.csv)

The fixed-phase full circle matched production exactly. On the most fragmented screen, the sector renderer aligns the radial dashes across neighbouring boundaries. Concentric bands become visible around the centre. The maximum tolerant loss among the 215 ordinary UI and moving frames was 0.5615 pp. [Fragmented frame, reference, prototype and differences](sector-visual-worst.png)

Across the 21 stock-size moving32 frames, giving the returning spoke its own phase reduced the maximum loss from 0.4880 to 0.2654 pp and the maximum raw change from 8,652 to 5,373 pixels. The three flash variants share the dynamic fixed-phase fallback at the resized radius of 166 px. That fallback produced their common 4.1346 pp worst case. The fast tiled masks preserved the original dash pattern at both sizes and changed at most 10 pixels per frame across the 215 ordinary UI and moving frames. [Production and the two return-spoke treatments, moving32 frame 15](sector-visual-phase.png)

The mixed32 fixture advances 32 independently changing sectors through 22 layouts at both 176 and 166 px radius. The first dirty draw at each size starts with zero recovery cache bytes. It uses the selected mask and must match the immediate warm full redraw. At stock size the worst tolerant loss was 3.0086 pp with one outward phase, 0.2458 pp with fractional return phase, 0.2534 pp with seven return phases and 0 pp with prepared spokes preserving perimeter phase. The latter changed 210 pixels on the cold stock draw and at most 247 pixels across all layouts and sizes. [Both sizes, first draws, cache bytes and frame comparisons](sector-visual-mixed.csv) · [Four renderers on mixed32 frame 18 at 2× magnification](sector-visual-mixed.png)

The sector fixture checks the empty radar plus nine starts crossed with nine widths, including 1°, 2°, 44°, 45°, 46°, 90°, 180°, 359° and 360°. For all 81 fixed-phase cases, both spokes appeared in every radial quarter where required, and every tested 24 px arc interval contained a dash. Every painted pixel lay within 3 px of its intended arc or spoke. Arc pixels beyond 10 px from either endpoint matched the fixed full-circle texture inside the sector and the empty radar outside. Only the fixed-phase variant promises this last invariant. The 16 stress captures also exercised resizing, recoloring, GNSS loss, indicator toggling, deletion and 32 moving traffic targets. [Geometry checks](../../stress/sector-geometry.py) · [Source and image hashes](sector-visual-provenance.json)

To reproduce the geometry check, run these commands from the firmware directory. The fixture prints the centre and outer radius used by the last command.

```sh
python3 tools/render-study/build-visual.py --stress /tmp/sector-bin
mkdir -p /tmp/sector-frames
AIRGREP_RENDER_MASK=361473 /tmp/sector-bin/recovery-stress /tmp/sector-frames --sectors
python3 tools/render-study/stress/sector-geometry.py /tmp/sector-frames /tmp/sector-geometry.csv 280 216 176 --check-fixed-phase
mkdir -p /tmp/sector-moving32
AIRGREP_RENDER_MASK=4293633 /tmp/sector-bin/recovery-stress /tmp/sector-moving32 --moving32
python3 tools/render-study/stress/verify-mixed.py /tmp/sector-bin/recovery-stress /tmp/sector-mixed 99329 16876545 33653761
```
