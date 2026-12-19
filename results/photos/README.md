# Real photographs and filtered outputs

Each output in the table uses a full-strength 3 × 3 mean. The sequential, four-thread OpenMP and four-process MPI applications produced identical PNGs. Times are medians of seven calls in milliseconds. Parentheses show the fastest tested worker count for each parallel method.

[Report, page 22](../../report/Parallel_Low_Pass_Filter.pdf) · [Raw measurements](../benchmarks/datasets_20261219_172056/) · [Photo credits](../../README.md#real-photographs)

| Input | Output | Serial | OpenMP | MPI |
|---|---|---:|---:|---:|
| ![astronaut.png](../../data/input/astronaut.png) astronaut.png | ![Filtered astronaut.png](astronaut.png) | 11.0109 | 3.5404 (4) | 3.5401 (8) |
| ![coffee.png](../../data/input/coffee.png) coffee.png | ![Filtered coffee.png](coffee.png) | 9.0625 | 2.6949 (4) | 3.1095 (4) |
| ![camera.png](../../data/input/camera.png) camera.png | ![Filtered camera.png](camera.png) | 11.5400 | 3.9280 (4) | 3.2495 (8) |
| ![chelsea.png](../../data/input/chelsea.png) chelsea.png | ![Filtered chelsea.png](chelsea.png) | 5.2604 | 1.9614 (4) | 1.6172 (8) |
| ![grass.png](../../data/input/grass.png) grass.png | ![Filtered grass.png](grass.png) | 10.6581 | 3.4474 (4) | 3.2077 (8) |
| ![hubble.png](../../data/input/hubble.png) hubble.png | ![Filtered hubble.png](hubble.png) | 36.1587 | 12.1476 (4) | 10.5074 (8) |

Compare the [3 × 3 output](chelsea.png) with the [9 × 9 output](chelsea_9x9.png) at full strength. The timing table uses 3 × 3 throughout.
