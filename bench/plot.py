#!/usr/bin/env python3
"""Génère des graphiques SVG (log-log) et un tableau Markdown à partir
du CSV du benchmark. Aucune dépendance externe (pas besoin de matplotlib)."""
import csv
import math
import sys
from collections import defaultdict

COLORS = ["#d62728", "#1f77b4", "#2ca02c", "#ff7f0e", "#9467bd", "#8c564b"]


def load(path):
    data = defaultdict(list)  # (backend, op) -> [(n, us)]
    with open(path) as f:
        for row in csv.DictReader(f):
            backend = "naive" if row["backend"].startswith("naive") else "opt"
            data[(backend, row["operation"])].append((int(row["n"]), float(row["us_par_op"])))
    return data


def svg_chart(title, ylabel, series, out_path):
    """series : liste de (label, [(x, y)])"""
    W, H, ML, MR, MT, MB = 760, 460, 80, 230, 40, 60
    pts = [(x, y) for _, s in series for x, y in s if y > 0]
    if not pts:
        return
    lx = [math.log10(x) for x, _ in pts]
    ly = [math.log10(y) for _, y in pts]
    x0, x1 = math.floor(min(lx)), math.ceil(max(lx))
    y0, y1 = math.floor(min(ly)), math.ceil(max(ly))
    if y0 == y1:
        y1 += 1

    def px(x):
        return ML + (math.log10(x) - x0) / (x1 - x0) * (W - ML - MR)

    def py(y):
        return H - MB - (math.log10(y) - y0) / (y1 - y0) * (H - MT - MB)

    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" '
         f'font-family="sans-serif" font-size="12">',
         f'<rect width="{W}" height="{H}" fill="white"/>',
         f'<text x="{W/2 - MR/2 + ML/2}" y="22" text-anchor="middle" font-size="15" '
         f'font-weight="bold">{title}</text>']
    for e in range(x0, x1 + 1):
        x = ML + (e - x0) / (x1 - x0) * (W - ML - MR)
        o.append(f'<line x1="{x}" y1="{MT}" x2="{x}" y2="{H-MB}" stroke="#ddd"/>')
        o.append(f'<text x="{x}" y="{H-MB+18}" text-anchor="middle">1e{e}</text>')
    for e in range(y0, y1 + 1):
        y = H - MB - (e - y0) / (y1 - y0) * (H - MT - MB)
        o.append(f'<line x1="{ML}" y1="{y}" x2="{W-MR}" y2="{y}" stroke="#ddd"/>')
        o.append(f'<text x="{ML-8}" y="{y+4}" text-anchor="end">1e{e}</text>')
    o.append(f'<text x="{(ML + W - MR)/2}" y="{H-15}" text-anchor="middle">N (nombre de lignes, log)</text>')
    o.append(f'<text x="18" y="{(MT + H - MB)/2}" text-anchor="middle" '
             f'transform="rotate(-90 18 {(MT + H - MB)/2})">{ylabel}</text>')
    for i, (label, s) in enumerate(series):
        c = COLORS[i % len(COLORS)]
        s = sorted(p for p in s if p[1] > 0)
        o.append('<polyline fill="none" stroke-width="2" stroke="%s" points="%s"/>'
                 % (c, " ".join(f"{px(x):.1f},{py(y):.1f}" for x, y in s)))
        for x, y in s:
            o.append(f'<circle cx="{px(x):.1f}" cy="{py(y):.1f}" r="3" fill="{c}"/>')
        ly_ = MT + 10 + i * 22
        o.append(f'<line x1="{W-MR+15}" y1="{ly_}" x2="{W-MR+40}" y2="{ly_}" stroke="{c}" stroke-width="3"/>')
        o.append(f'<text x="{W-MR+46}" y="{ly_+4}">{label}</text>')
    o.append("</svg>")
    with open(out_path, "w") as f:
        f.write("\n".join(o))


def main():
    data = load(sys.argv[1])
    out = sys.argv[2] if len(sys.argv) > 2 else "."
    d = lambda b, op: data.get((b, op), [])

    svg_chart("Insertion : liste chainee vs tableau dynamique", "temps par insertion (us)",
              [("naive (liste)", d("naive", "insert")), ("opt (tableau)", d("opt", "insert"))],
              f"{out}/insert.svg")
    svg_chart("Full scan (WHERE id = x) : effet du cache", "temps par requete (us)",
              [("scan naive (liste)", d("naive", "select_eq_scan")),
               ("scan opt (tableau)", d("opt", "select_eq_scan"))],
              f"{out}/scan.svg")
    svg_chart("Recherche par egalite (stockage opt)", "temps par requete (us)",
              [("full scan O(N)", d("opt", "select_eq_scan")),
               ("B+ tree O(log N)", d("opt", "select_eq_btree")),
               ("hash O(1)", d("opt", "select_eq_hash"))],
              f"{out}/equality.svg")
    svg_chart("Requete par intervalle (~1 % des lignes)", "temps par requete (us)",
              [("full scan O(N)", d("opt", "select_range_scan")),
               ("B+ tree O(log N + k)", d("opt", "select_range_btree"))],
              f"{out}/range.svg")
    svg_chart("Acces direct get_row(id)", "temps par acces (us)",
              [("naive (liste) O(N)", d("naive", "get_row")), ("opt (tableau) O(1)", d("opt", "get_row"))],
              f"{out}/get_row.svg")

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
    print(f"Graphiques SVG et summary.md ecrits dans {out}/")


if __name__ == "__main__":
    main()
