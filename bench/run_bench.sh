#!/bin/sh
# Lance les deux benchmarks et génère les graphiques matplotlib dans results/.
set -e
cd "$(dirname "$0")/.."
mkdir -p results
rm -f results/*.svg results/*.png

echo "Benchmark version naive (N <= 200000)..."
./bin/bench_naive 200000 > results/naive.csv
echo "Benchmark version optimisee (N <= 1000000)..."
./bin/bench_opt 1000000 > results/opt.csv

{ cat results/naive.csv; tail -n +2 results/opt.csv; } > results/all.csv

PYTHON="python3"
if [ -x ".venv/bin/python" ]; then
    PYTHON=".venv/bin/python"
fi
"$PYTHON" bench/plot.py results/all.csv results
echo "Resultats dans results/"
