#!/usr/bin/env python3
"""Trace les courbes de performance avec matplotlib (PNG) à partir du CSV
généré par le benchmark C, et produit un tableau récapitulatif Markdown."""
import csv
import os
import sys
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def load(path):
    data = defaultdict(list)  # (backend, op) -> [(n, us)]
    with open(path) as f:
        for row in csv.DictReader(f):
            backend = "naive" if row["backend"].startswith("naive") else "opt"
            data[(backend, row["operation"])].append((int(row["n"]), float(row["us_par_op"])))
    for k in data:
        data[k].sort()
    return data


def plot_chart(title, ylabel, series, out_path, logy=True):
    fig, ax = plt.subplots(figsize=(7.5, 4.6), dpi=150)
    markers = ["o", "s", "^", "D"]
    for i, (label, pts, color) in enumerate(series):
        if not pts:
            continue
        xs = [x for x, _ in pts]
        ys = [y for _, y in pts]
        ax.plot(xs, ys, marker=markers[i % len(markers)], linewidth=2,
                markersize=5, label=label, color=color)

    ax.set_xscale("log")
    if logy:
        ax.set_yscale("log")
    ax.set_title(title, fontsize=12, fontweight="bold")
    ax.set_xlabel("Taille de la table N (nombre de lignes, échelle log)")
    ax.set_ylabel(ylabel)
    ax.grid(True, which="both", linestyle="--", alpha=0.4)
    ax.legend()
    fig.tight_layout()
    fig.savefig(out_path)
    plt.close(fig)


def main():
    csv_path = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else "results"
    os.makedirs(out, exist_ok=True)
    data = load(csv_path)
    d = lambda b, op: data.get((b, op), [])

    # 1. Comparaison principale attendue par le prof : SELECT WHERE avec vs sans index (égalité)
    plot_chart(
        "SELECT WHERE col = x : colonne SANS index vs AVEC index",
        "Temps moyen par requête (µs, log)",
        [
            ("Colonne SANS index — Full Scan O(N)", d("opt", "select_eq_sans_index"), "#d62728"),
            ("Colonne AVEC index B+ tree — O(log N)", d("opt", "select_eq_btree"), "#ff7f0e"),
            ("Colonne AVEC index Hash — O(1)", d("opt", "select_eq_hash"), "#2ca02c"),
        ],
        f"{out}/select_index_vs_sans_index.png",
    )

    # 2. Même comparaison en échelle linéaire sur Y pour voir visuellement l'explosion O(N) vs plat O(1)
    plot_chart(
        "SELECT WHERE col = x (échelle linéaire : explosion sans index)",
        "Temps moyen par requête (µs)",
        [
            ("Colonne SANS index — Full Scan O(N)", d("opt", "select_eq_sans_index"), "#d62728"),
            ("Colonne AVEC index Hash — O(1)", d("opt", "select_eq_hash"), "#2ca02c"),
        ],
        f"{out}/select_linear.png",
        logy=False,
    )

    # 3. Requête par intervalle : colonne sans index vs B+ tree
    plot_chart(
        "SELECT WHERE salaire < 1585 (~1 % des lignes) : SANS index vs B+ tree",
        "Temps moyen par requête (µs, log)",
        [
            ("Colonne SANS index — Full Scan O(N)", d("opt", "select_range_sans_index"), "#d62728"),
            ("Colonne AVEC index B+ tree — O(log N + k)", d("opt", "select_range_btree"), "#1f77b4"),
        ],
        f"{out}/range.png",
    )

    # 4. Comparaison structure sous-optimale vs optimale : insertion
    plot_chart(
        "Insertion d'une ligne : Liste chaînée (naïf) vs Tableau dynamique (opt)",
        "Temps moyen par insertion (µs, log)",
        [
            ("Liste chaînée — O(N) par insertion", d("naive", "insert"), "#d62728"),
            ("Tableau dynamique — O(1) amorti", d("opt", "insert"), "#1f77b4"),
        ],
        f"{out}/insert.png",
    )

    # 5. Full scan : liste chaînée vs tableau contigu (effet du cache CPU)
    plot_chart(
        "Full Scan (sans index) : Liste chaînée vs Tableau contigu",
        "Temps moyen par requête (µs, log)",
        [
            ("Liste chaînée (pointer chasing)", d("naive", "select_eq_sans_index"), "#d62728"),
            ("Tableau dynamique contigu (cache-friendly)", d("opt", "select_eq_sans_index"), "#1f77b4"),
        ],
        f"{out}/scan_cache.png",
    )

    # Tableau Markdown récapitulatif
    ops = sorted({op for _, op in data})
    ns = sorted({n for s in data.values() for n, _ in s})
    with open(f"{out}/summary.md", "w") as f:
        f.write("| operation | backend | " + " | ".join(f"N={n:,}".replace(",", " ") for n in ns) + " |\n")
        f.write("|---|---|" + "---|" * len(ns) + "\n")
        for op in ops:
            for b in ("naive", "opt"):
                m = dict(d(b, op))
                if m:
                    f.write(f"| {op} | {b} | " + " | ".join(f"{m[n]:.3f}" if n in m else "-" for n in ns) + " |\n")
    print(f"Graphiques matplotlib PNG et summary.md écrits dans {out}/")


if __name__ == "__main__":
    main()
