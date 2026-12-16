#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD
out="$root/results/benchmarks/run_$(date +%Y%m%d_%H%M%S)"
mkdir -p "$out"
export OMP_DYNAMIC=FALSE
for a in 0.25 0.50 0.75 1.00; do
    make "build/shared_$a" "build/mpi_$a" build/performance_report
    work=$(mktemp -d "$root/build/run.XXXXXXXX")
    ln -s "$root/data" "$work/data"
    (
        cd "$work"
        "$root/build/shared_$a"
        for n in 1 2 4 8; do
            "${MPIEXEC:-mpiexec}" -n "$n" "$root/build/mpi_$a"
        done
        test "$(wc -l < results/benchmarks/shared_benchmark.csv)" -eq 11
        test "$(wc -l < results/benchmarks/mpi_benchmark.csv)" -eq 9
        echo | "$root/build/performance_report"
        test "$(wc -l < results/benchmarks/performance_analysis.csv)" -eq 19
        mkdir "$out/$a"
        cp results/benchmarks/*.csv "$out/$a/"
    )
done
echo "Results in $out"
