#!/bin/sh
# Lance les deux benchmarks et produit results/*.csv + graphiques SVG.
set -e
cd "$(dirname "$0")/.."
mkdir -p results

# La version naïve a des insertions en O(N²) : on la limite à 200 000 lignes.
echo "Benchmark version naive (N <= 200000)..."
./bin/bench_naive 200000 > results/naive.csv
echo "Benchmark version optimisee (N <= 1000000)..."
./bin/bench_opt 1000000 > results/opt.csv

{ cat results/naive.csv; tail -n +2 results/opt.csv; } > results/all.csv
python3 bench/plot.py results/all.csv results
echo "Resultats dans results/"
