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

## 3. Build the Application

From the project root, run:

```bash
mkdir -p build
```

Compile the application:

```bash
mpicxx -std=c++17 -O2 -fopenmp \
-Ithird_party -Isrc \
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

**Important:** Enter a complete output filename ending in `.png`. The output directory must already exist.

## 6. Available Input Images

The repository includes:

| Image                  | Dimensions  |
| ---------------------- | ----------- |
| `sample.png`           | 512 × 512   |
| `sample_1024x1024.png` | 1024 × 1024 |
| `sample_517x513.png`   | 517 × 513   |
| `sample_37x53.png`     | 37 × 53     |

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
