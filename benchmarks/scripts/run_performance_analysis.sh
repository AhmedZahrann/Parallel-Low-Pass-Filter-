#!/usr/bin/env bash
set -euo pipefail

# Run from the project root regardless of the caller's current directory.
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
cd "${PROJECT_ROOT}"

GXX="$(command -v g++-16 || true)"
MPICXX="$(command -v mpicxx || true)"
if [[ -z "${GXX}" ]]; then
    echo "ERROR: g++-16 was not found. Install GCC 16 with Homebrew first."
    exit 1
fi
if [[ -z "${MPICXX}" ]]; then
    echo "ERROR: mpicxx was not found. Install Open MPI first."
    exit 1
fi

SDK_PATH="$(xcrun --sdk macosx --show-sdk-path)"
if [[ -z "${SDK_PATH}" ]]; then
    echo "ERROR: Could not locate the macOS SDK."
    exit 1
fi

mkdir -p build results/benchmarks/archive

# Ensure the report generator and both benchmark executables are built
# from the current project sources before taking any measurements.
echo
echo "=============================================="
echo "  0/4: Compile benchmark and report programs"
echo "=============================================="

"${GXX}" -std=c++17 -O2 -Wall -Wextra -fopenmp \
    -isysroot "${SDK_PATH}" \
    -Ithird_party -Isrc/common -Isrc \
    src/common/image.cpp \
    src/common/stb_implementation.cpp \
    src/sequential/low_pass_filter.cpp \
    src/openmp/low_pass_filter.cpp \
    benchmarks/shared_benchmark.cpp \
    -o build/shared_benchmark

OMPI_CXX="${GXX}" "${MPICXX}" -std=c++17 -O2 -Wall -Wextra \
    -isysroot "${SDK_PATH}" \
    -Ithird_party -Isrc/common -Isrc \
    src/common/image.cpp \
    src/common/stb_implementation.cpp \
    src/sequential/low_pass_filter.cpp \
    src/mpi/low_pass_filter.cpp \
    benchmarks/mpi_benchmark.cpp \
    -o build/mpi_benchmark

"${GXX}" -std=c++17 -O2 -Wall -Wextra \
    -isysroot "${SDK_PATH}" \
    benchmarks/performance_report.cpp \
    -o build/performance_report

# Confirm the benchmark datasets exist before replacing any current CSVs.
for IMAGE in data/input/sample.png data/input/sample_1024x1024.png; do
    if [[ ! -f "${IMAGE}" ]]; then
        echo "ERROR: Required benchmark image is missing: ${IMAGE}"
        exit 1
    fi
done

STAMP="$(date +%Y%m%d_%H%M%S)"
for FILE in \
    results/benchmarks/shared_benchmark.csv \
    results/benchmarks/mpi_benchmark.csv \
    results/benchmarks/performance_analysis.csv; do
    if [[ -f "${FILE}" ]]; then
        BASE="$(basename "${FILE}" .csv)"
        cp "${FILE}" "results/benchmarks/archive/${BASE}_${STAMP}.csv"
    fi
done

rm -f results/benchmarks/shared_benchmark.csv \
      results/benchmarks/mpi_benchmark.csv

echo
echo "=============================================="
echo "  1/4: Sequential and OpenMP benchmarks"
echo "=============================================="
"./build/shared_benchmark"

echo
echo "=============================================="
echo "  2/4: MPI benchmarks (1, 2, 4, 8 processes)"
echo "=============================================="
for PROCESSES in 1 2 4 8; do
    echo
echo "Running MPI with ${PROCESSES} process(es)..."
    mpirun -np "${PROCESSES}" ./build/mpi_benchmark
done

echo
echo "=============================================="
echo "  3/4: Validate benchmark CSVs"
echo "=============================================="
SHARED_ROWS="$(($(wc -l < results/benchmarks/shared_benchmark.csv) - 1))"
MPI_ROWS="$(($(wc -l < results/benchmarks/mpi_benchmark.csv) - 1))"
echo "Shared benchmark data rows: ${SHARED_ROWS} (expected 10)"
echo "MPI benchmark data rows: ${MPI_ROWS} (expected 8)"
if [[ "${SHARED_ROWS}" -ne 10 || "${MPI_ROWS}" -ne 8 ]]; then
    echo "ERROR: Benchmark CSV row counts are incomplete. Report was not generated."
    exit 1
fi

echo
echo "=============================================="
echo "  4/4: Generate consolidated performance CSV"
echo "=============================================="
"./build/performance_report"

echo
echo "All benchmark runs and report generation completed."
echo "Combined report: results/benchmarks/performance_analysis.csv"
echo "Archived previous CSV files: results/benchmarks/archive/"
