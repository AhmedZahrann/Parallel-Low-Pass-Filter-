#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p results/photos build/photo_checks
for photo in astronaut coffee camera chelsea grass hubble; do
    input="data/input/$photo.png"
    output="results/photos/$photo.png"
    printf '1\n%s\n3\n1\n%s\n' "$input" "$output" | ./build/filter_app
    printf '2\n%s\n3\n1\n4\nbuild/photo_checks/omp.png\n' "$input" | ./build/filter_app
    printf '3\n%s\n3\n1\nbuild/photo_checks/mpi.png\n' "$input" | "${MPIEXEC:-mpiexec}" -n 4 ./build/filter_app
    cmp "$output" build/photo_checks/omp.png
    cmp "$output" build/photo_checks/mpi.png
done
