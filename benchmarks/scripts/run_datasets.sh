#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD
out="$root/results/benchmarks/datasets_$(date +%Y%m%d_%H%M%S)"
make build/shared_1.00 build/mpi_1.00 build/performance_report
mkdir "$out"
export OMP_DYNAMIC=FALSE
# The two existing benchmark inputs are isolated aliases. Each executable
# records actual decoded dimensions. Keep equal sizes in separate CSVs.
run_pair() (
    group=$1
    work=$(mktemp -d "$root/build/datasets.XXXXXXXX")
    cd "$work"
    mkdir -p data/input
    ln -s "$root/data/input/$2" data/input/sample.png
    ln -s "$root/data/input/$3" data/input/sample_1024x1024.png
    echo "Testing $group ($2 and $3)"
    "$root/build/shared_1.00"
    for n in 1 2 4 8; do
        "${MPIEXEC:-mpiexec}" -n "$n" "$root/build/mpi_1.00"
    done
    echo | "$root/build/performance_report"
    test "$(wc -l < results/benchmarks/performance_analysis.csv)" -eq 19
    mkdir "$out/$group"
    cp results/benchmarks/*.csv "$out/$group/"
    printf '%s\n' "$2" "$3" > "$out/$group/inputs.txt"
)
if [[ ${1:-} != --photos-only ]]; then
run_pair portrait sample.png sample_1024x1024.png
run_pair checker checker.png checker_512.png
run_pair zone zone_512.png zone_1024.png
run_pair irregular sample_37x53.png sample_517x513.png
fi
run_pair astronaut_coffee astronaut.png coffee.png
run_pair camera_cat camera.png chelsea.png
run_pair grass_space grass.png hubble.png
echo "Results in $out"
