#!/usr/bin/env bash
set -euo pipefail
mkdir -p results/checker build/examples
for a in 0 0.25 0.50 0.75 1.00; do
    out="results/checker/strength_$a.png"
    printf '1\ndata/input/checker.png\n3\n%s\n%s\n' "$a" "$out" | ./build/filter_app
    printf '2\ndata/input/checker.png\n3\n%s\n4\nbuild/examples/omp.png\n' "$a" | ./build/filter_app
    printf '3\ndata/input/checker.png\n3\n%s\nbuild/examples/mpi.png\n' "$a" | "${MPIEXEC:-mpiexec}" -n 4 ./build/filter_app
    cmp "$out" build/examples/omp.png
    cmp "$out" build/examples/mpi.png
done
for k in 5 9; do
    printf '1\ndata/input/checker.png\n%s\n1\nresults/checker/kernel_%s.png\n' "$k" "$k" | ./build/filter_app
done
