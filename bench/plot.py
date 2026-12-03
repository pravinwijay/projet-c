#!/usr/bin/env python3
"""Génère les graphiques de performance avec matplotlib à partir du CSV."""
import csv
import os
import sys
from collections import defaultdict

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def load_csv(path):
    data = defaultdict(list)
    with open(path) as f:
        for row in csv.DictReader(f):
            backend = "naive" if row["backend"].startswith("naive") else "opt"
            data[(backend, row["operation"])].append((int(row["n"]), float(row["us_par_op"])))
    return data


def save_plot(title, ylabel, curves, filename, logy=True):
    plt.figure(figsize=(7.5, 4.5), dpi=150)
    for label, pts, color, marker in curves:
        xs = [x for x, _ in pts]
        ys = [y for _, y in pts]
        plt.plot(xs, ys, marker=marker, linewidth=2, label=label, color=color)

    plt.xscale("log")
    if logy:
        plt.yscale("log")
    plt.title(title, fontweight="bold")
    plt.xlabel("Taille de la table N (nombre de lignes, échelle log)")
    plt.ylabel(ylabel)
    plt.grid(True, which="both", linestyle="--", alpha=0.4)
    plt.legend()
    plt.tight_layout()
    plt.savefig(filename)
    plt.close()


def main():
    csv_path = sys.argv[1]
    out_dir = sys.argv[2] if len(sys.argv) > 2 else "results"
    os.makedirs(out_dir, exist_ok=True)
    d = load_csv(csv_path)

    # Graphique 1 : SELECT WHERE égalité — Sans index vs B+ Tree vs Hash (log-log)
    save_plot(
        "SELECT WHERE col = x : Sans index vs B+ Tree vs Hash",
        "Temps moyen par requête (µs, log)",
        [
            ("Colonne SANS index — Full Scan O(N)", d[("opt", "select_sans_index")], "#d62728", "o"),
            ("Colonne AVEC index B+ Tree — O(log N)", d[("opt", "select_btree")], "#ff7f0e", "^"),
            ("Colonne AVEC index Hash — O(1)", d[("opt", "select_hash")], "#2ca02c", "s"),
        ],
        f"{out_dir}/select_index_vs_sans_index.png",
        logy=True,
    )

    # Graphique 2 : Même comparaison en échelle linéaire
    save_plot(
        "SELECT WHERE col = x (échelle linéaire : explosion sans index)",
        "Temps moyen par requête (µs)",
        [
            ("Colonne SANS index — Full Scan O(N)", d[("opt", "select_sans_index")], "#d62728", "o"),
            ("Colonne AVEC index B+ Tree — O(log N)", d[("opt", "select_btree")], "#ff7f0e", "^"),
            ("Colonne AVEC index Hash — O(1)", d[("opt", "select_hash")], "#2ca02c", "s"),
        ],
        f"{out_dir}/select_linear.png",
        logy=False,
    )

    # Graphique 3 : Requête par intervalle (~1 % des lignes) — Sans index vs B+ Tree
    save_plot(
        "SELECT par intervalle (~1 % des lignes) : Sans index vs B+ Tree",
        "Temps moyen par requête (µs, log)",
        [
            ("Colonne SANS index — Full Scan O(N)", d[("opt", "range_sans_index")], "#d62728", "o"),
            ("Colonne AVEC index B+ Tree — O(log N + k)", d[("opt", "range_btree")], "#1f77b4", "^"),
        ],
        f"{out_dir}/range_btree_vs_sans_index.png",
        logy=True,
    )

    # Graphique 4 : Insertion Naïve (Liste chaînée) vs Optimisée (Tableau dynamique)
    save_plot(
        "INSERT : Liste chaînée (naïf) vs Tableau dynamique (optimisé)",
        "Temps moyen par insertion (µs, log)",
        [
            ("Naïf : Liste chaînée — O(N)", d[("naive", "insert")], "#d62728", "o"),
            ("Optimisé : Tableau dynamique — O(1) amorti", d[("opt", "insert")], "#1f77b4", "s"),
        ],
        f"{out_dir}/insert_naive_vs_opt.png",
        logy=True,
    )

    # Graphique 5 : Full Scan Naïf vs Optimisé (effet du cache CPU)
    save_plot(
        "SELECT sans index : Liste chaînée vs Tableau contigu (effet du cache CPU)",
        "Temps moyen par requête (µs, log)",
        [
            ("Naïf : Liste chaînée (sauts de pointeurs)", d[("naive", "select_sans_index")], "#d62728", "o"),
            ("Optimisé : Tableau contigu (cache CPU)", d[("opt", "select_sans_index")], "#1f77b4", "s"),
        ],
        f"{out_dir}/scan_cache.png",
        logy=True,
    )
    print(f"Graphiques PNG générés dans {out_dir}/")


if __name__ == "__main__":
    main()
