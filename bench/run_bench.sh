#!/bin/sh
set -e
cd "$(dirname "$0")/.."
mkdir -p results
rm -f results/*.png results/*.csv

echo "Benchmark implémentation naïve (jusqu'à N = 100 000)..."
./bin/bench_naive 100000 > results/naive.csv

echo "Benchmark implémentation optimisée (jusqu'à N = 500 000)..."
./bin/bench_opt 500000 > results/opt.csv

{ cat results/naive.csv; tail -n +2 results/opt.csv; } > results/all.csv

PYTHON="python3"
if [ -x ".venv/bin/python" ]; then
    PYTHON=".venv/bin/python"
fi
"$PYTHON" bench/plot.py results/all.csv results
