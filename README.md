# Parallel Low-Pass Filter

A C++17 image-blurring project implementing three approaches:

- Sequential
- OpenMP (shared-memory parallelism)
- MPI (distributed-memory parallelism)

Features include dynamic odd-sized kernels, adjustable blur strength (`alpha`), and border replication.

## 1. Get the Project

Clone the repository:

```bash
git clone https://github.com/AhmedZahrann/Parallel-Low-Pass-Filter-.git
cd Parallel-Low-Pass-Filter-
```

Open the project folder in your IDE or terminal.

## 2. Project Structure

```text
HPC-Project/
├── benchmarks/          # Benchmark programs and scripts
├── data/input/          # Sample input images
├── results/
│   ├── images/           # Generated output images
│   └── benchmarks/       # Benchmark CSV files
├── src/
│   ├── common/           # Image representation and I/O
│   ├── sequential/       # Sequential implementation
│   ├── openmp/           # OpenMP implementation
│   ├── mpi/              # MPI implementation
│   └── filter_app.cpp    # Interactive application
├── tests/                # Correctness tests
└── third_party/          # STB image libraries
```

## 3. Build, test and benchmark

### Windows PowerShell or macOS with Docker Desktop

Start Docker Desktop in Linux container mode. From the project root run:

```sh
docker compose build hpc
docker compose run --rm hpc make
docker compose run --rm hpc make test
docker compose run --rm hpc bash tests/examples.sh
docker compose run --rm hpc make benchmark
```

Launch the interactive application with one of these commands:

```sh
docker compose run --rm hpc ./build/filter_app
docker compose run --rm hpc mpiexec -n 4 ./build/filter_app
```

Enter project-relative paths such as `data/input/sample.png`. Files under `results/` persist on the host. Docker keeps Linux binaries in a separate volume so a native Mac build can use the same checkout. Allocate at least eight logical CPUs for the full benchmark when possible.

### Native macOS

Install Xcode Command Line Tools and Homebrew, then run:

```sh
brew install gcc open-mpi
make
```

The Makefile selects Homebrew's versioned GNU C++ compiler, sets the SDK path and uses the same compiler through Open MPI. To override it use, for example, `make CXX=g++-16` with your installed version. Avoid Apple's default clang++ with the GNU OpenMP flags. If Open MPI reports insufficient slots, use a machine with more available cores for timings. For correctness tests only, you can run `OMPI_MCA_rmaps_base_oversubscribe=1 make test`.

### Native Linux or Ubuntu under WSL

```sh
sudo apt update
sudo apt install build-essential mpich libmpich-dev
make
```

### Manual compilation

The original single-command build also works with a GCC-backed MPI wrapper. On macOS, set `export OMPI_CXX="$(brew --prefix gcc)/bin/g++-16"` using the version installed by Homebrew and `export SDKROOT="$(xcrun --sdk macosx --show-sdk-path)"` first.

From the project root, run:

```bash
mkdir -p build
```

Compile the application:

```bash
mpicxx -std=c++17 -O2 -fopenmp \
-Ithird_party -Isrc -Isrc/common \
src/filter_app.cpp \
src/common/image.cpp \
src/common/stb_implementation.cpp \
src/sequential/low_pass_filter.cpp \
src/openmp/low_pass_filter.cpp \
src/mpi/low_pass_filter.cpp \
-o build/filter_app
```

If compilation succeeds, the executable is:

```text
build/filter_app
```

You only need to compile again when source code changes.

### Native checks and experiments

```sh
make test
bash tests/examples.sh
make benchmark
```

The tests use scratch files under `build/check`. Examples compare the three application modes and save PNGs under `results/examples`. Each benchmark creates a separate timestamped directory under `results/benchmarks`, with raw and consolidated results for each strength. Existing CSVs remain available. The [full project report](report/Parallel_Low_Pass_Filter.pdf) uses the Mac measurements in `results/benchmarks/archive/performance_analysis_20261215_200156.csv` and the Docker measurements in `datasets_20261219_170451` and `datasets_20261219_172056`. The [benchmark summary](results/benchmarks/Team21_Benchmarks.csv) covers all 144 configurations at 3 × 3 and full strength. Compare times within the same study and input. The optional `python report/generate.py` command produces only a separate Docker summary using ReportLab.

For the original Mac-only workflow, `bash benchmarks/scripts/run_macos_original.sh` retains the script from commit 6ed018b unchanged. It requires Homebrew GCC 16 and Open MPI, archives and replaces the top-level benchmark files and prompts for the combined CSV path. Press Return for the default. The portable `make benchmark` keeps existing runs in place.

Run `bash tests/checker.sh` after building to compare the three methods on a transparent 257 x 193 image.

The commands below assume a native installation. Docker users can use the launch commands above instead.


## 4. Run the Application

The application is interactive. It asks you to select the implementation and enter the image settings.

### Sequential

```bash
./build/filter_app
```

Choose option `1`.

### OpenMP

```bash
./build/filter_app
```

Choose option `2`, then enter the number of threads.

### MPI

For example, run with 4 processes:

```bash
mpirun -np 4 ./build/filter_app
```

Choose option `3`.

Change `4` to use a different number of MPI processes.

## 5. Application Inputs

The application asks for:

| Prompt              | Example                        |
| ------------------- | ------------------------------ |
| Implementation      | `1`, `2`, or `3`               |
| Input image path    | `data/input/sample.png`        |
| Kernel size         | `3`, `5`, `7`, or `9`          |
| Alpha               | `0.5` or `1.0`                 |
| OpenMP thread count | `4` (OpenMP only)              |
| Output PNG path     | `results/images/my_output.png` |

### Alpha parameter

- `0.0` → Original image, no blur.
- `0.5` → Blend of original and blurred images.
- `1.0` → Fully blurred image.

Larger kernel sizes generally produce stronger blur.

**Important:** Enter a complete output filename ending in `.png`. The application creates missing parent directories.

## 6. Available Input Images

The repository includes:

| Image                  | Dimensions  |
| ---------------------- | ----------- |
| `sample.png`           | 512 × 512   |
| `sample_1024x1024.png` | 1024 × 1024 |
| `sample_517x513.png`   | 517 × 513   |
| `sample_37x53.png`     | 37 × 53     |
| `checker.png`          | 257 × 193   |
| `checker_512.png`      | 512 × 512   |
| `zone_512.png`         | 512 × 512   |
| `zone_1024.png`        | 1024 × 1024 |

### Real photographs

[Page 22 of the report](report/Parallel_Low_Pass_Filter.pdf) compares six additional photographs. See the [filtered PNGs](results/photos/) and [raw measurements](results/benchmarks/datasets_20261219_172056/).

| File in data/input | Pixels | Subject and credit |
|---|---|---|
| astronaut.png | 512 × 512 | Eileen Collins, NASA, public domain |
| coffee.png | 600 × 400 | Rachel Michetti, CC0 |
| camera.png | 512 × 512 | Lav Varshney, CC0 |
| chelsea.png | 451 × 300 | Chelsea the cat, Stefan van der Walt, CC0 |
| grass.png | 512 × 512 | Grass texture, DeviantArt via scikit-image, CC0 |
| hubble.png | 1000 × 872 | Hubble deep field, NASA, public domain |

[Source files](https://github.com/scikit-image/scikit-image/tree/v0.25.2/skimage/data) and [credits and reuse terms](https://scikit-image.org/docs/stable/api/skimage.data.html). The first five PNGs are unchanged. The project decoded hubble_deep_field.jpg and saved the full-resolution PNG using the identity filter.

Run `bash benchmarks/scripts/run_datasets.sh --photos-only` for the six photographs. Running the script without arguments includes all 14 inputs. After `make`, use `bash tests/photos.sh` to compare the PNGs from all three methods. For Docker, prefix each command with `docker compose run --rm hpc`.

### Kernel size at full strength

[Page 18 of the report](report/Parallel_Low_Pass_Filter.pdf) shows how the larger window softens the whiskers and fur. Sequential, OpenMP with four threads and MPI with four processes produced identical PNGs for each kernel.

| 3 × 3, strength 1 | 9 × 9, strength 1 |
|---|---|
| ![Chelsea with a 3 × 3 filter](results/photos/chelsea.png) | ![Chelsea with a 9 × 9 filter](results/photos/chelsea_9x9.png) |

### Multiple-dataset performance comparison

Run `bash benchmarks/scripts/run_datasets.sh` from the repository root, or use `docker compose run --rm hpc bash benchmarks/scripts/run_datasets.sh` after building the Docker image.

Page 21 of the [report](report/Parallel_Low_Pass_Filter.pdf) compares a portrait, transparent checker pattern and grayscale zone plate at 512 × 512, plus five additional inputs across these image families. Each of eight inputs uses the same 3 × 3 kernel at full strength, one serial baseline, and 1, 2, 4 and 8 workers for each parallel method. Each configuration has a warm-up and seven timed calls.

Each run creates `results/benchmarks/datasets_<timestamp>/` with one directory per input pair. The runner supplies the existing benchmark executables with two temporary symbolic links per pair. Use `inputs.txt` and the decoded width and height together to identify each image. Equal-sized inputs from different families have separate CSV files. The original strength sweep remains available through `make benchmark`.

Example input path:

```text
data/input/sample.png
```

You can also use your own PNG images.

## 7. Output Locations

Generated images should be saved under:

```text
results/images/
```

Benchmark CSV files are stored under:

```text
results/benchmarks/
```

## 8. Important Notes

- Run commands from the project root directory.
- Use positive odd numbers for kernel size.
- Alpha must be between 0 and 1.
- OpenMP thread count is selected when running OpenMP mode.
- MPI process count is selected using `mpirun -np`.
- The image I/O library is used only for reading and writing images; the filtering algorithms are implemented in C++.

## 9. Limits and interpretation

- OpenMP accepts 1 through the number of processors reported by its runtime.
- MPI requires no more processes than image rows. With multiple processes, floor(height / processes) must be at least floor(kernel / 2) for a single neighbor exchange. RGBA input bytes must fit an MPI signed integer count.
- Use practical odd kernels. Work grows quadratically with kernel width and large padding can exhaust memory.
- The shared CSV labels the sequential baseline REFERENCE. PASS means the parallel output matched the sequential output. The report reader still accepts earlier CSVs without a correctness column.
