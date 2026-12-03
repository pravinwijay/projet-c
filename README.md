# SGBD relationnel simplifié en C

Implémentation en C11 d'un système de gestion de base de données relationnelle en mémoire avec typage fort (`INT`, `FLOAT`, `STRING`, `BOOL`), deux types d'index (**Table de hachage dynamique** et **Arbre B+**), et comparaison de performance entre **deux structures de stockage** (une naïve sous-optimale et une optimisée).

---

## Compilation et commandes

```sh
make          # compile les démos, les tests et les benchmarks dans bin/
make demo     # lance un exemple d'utilisation de l'API
make test     # lance les tests unitaires (avec AddressSanitizer / UBSan)
make bench    # lance les benchmarks C et génère les graphiques Python (matplotlib)
```

Chaque binaire est compilé en deux variantes à partir du même moteur :
- `bin/*_naive` : utilise `src/storage_naive.c` (**liste simplement chaînée**, sous-optimal).
- `bin/*_opt` : utilise `src/storage_opt.c` (**tableau dynamique contigu**, optimal).

---

## Structure du projet

```text
include/
  types.h          Types de données (Value, Column, Schema, IndexType, Table, ResultSet)
  table.h          Création de table, insertion et interface de stockage
  index.h          Interfaces des index Hash et B+ Tree
  query.h          Sélection par égalité (select_values) et intervalle (select_range)
src/
  table.c          Logique commune des tables + vérification du schéma
  storage_naive.c  Stockage sous-optimal : liste simplement chaînée
  storage_opt.c    Stockage optimal : tableau dynamique (realloc x2)
  index_hash.c     Index par table de hachage dynamique (rehash à 75 %)
  index_btree.c    Index par Arbre B+ (16 clés/nœud, feuilles chaînées)
  query.c          Choix automatique : Hash O(1) -> B+ Tree O(log N) -> Full Scan O(N)
  main.c           Exemple simple d'utilisation
tests/
  test_db.c        Tests unitaires (Hash + B+ Tree + intervalles)
bench/
  bench.c          Mesures de temps en fonction de la taille N de la table
  plot.py          Script Python (matplotlib) traçant les graphiques PNG
  run_bench.sh     Script d'exécution complète du benchmark
```

---

## API mise à disposition

```c
Column cols[] = { {"id", TYPE_INT}, {"nom", TYPE_STRING}, {"salaire", TYPE_FLOAT} };
Table* t = create_table_struct("Employes", cols, 3);

insert_row(t, (Value[]){ val_int(1), val_str("Alice"), val_float(4500.50f) });

create_index(t, "nom", INDEX_HASH);       // Égalité rapide en O(1)
create_index(t, "salaire", INDEX_BTREE);  // Égalité et intervalles en O(log N)

ResultSet r1 = select_values(t, "nom", val_str("Alice"));
ResultSet r2 = select_range(t, "salaire", val_float(3000.0f), val_float(5000.0f));

print_results(t, r2);
free_result(&r1);
free_result(&r2);
free_table(t);
```

---

## Choix des structures de données et optimisations

### 1. Stockage des lignes : Naïf vs Optimisé
- **Implémentation sous-optimale (`storage_naive.c`) — Liste simplement chaînée :**
  - Chaque ligne est un maillon alloué séparément avec `malloc`.
  - Sans pointeur de fin, `insert_row` parcourt toute la liste jusqu'au dernier maillon en **$O(N)$** (soit **$O(N^2)$** pour insérer $N$ lignes).
  - Les maillons étant dispersés en mémoire, un parcours complet provoque des sauts de pointeurs (*pointer chasing*) défavorables au cache CPU.
- **Implémentation optimale (`storage_opt.c`) — Tableau dynamique contigu :**
  - Toutes les lignes sont stockées côte à côte dans un seul bloc mémoire (`Value*`).
  - Quand le tableau est plein, sa capacité est **doublée** (`realloc` $\times 2$) : l'insertion s'effectue directement à la fin en **$O(1)$ amorti**.
  - La contiguïté mémoire accélère les parcours séquentiels grâce au cache CPU et offre un accès direct `get_row(id)` en **$O(1)$**.

### 2. Deux structures d'index complémentaires
- **Table de hachage dynamique (`index_hash.c`) :**
  - Idéale pour les recherches d'égalité (`WHERE col = x`) en **$O(1)$ en moyenne**.
  - Redimensionnement automatique (*rehash* $\times 2$) dès que le taux de remplissage dépasse **75 %**.
  - *Limite :* le hachage casse l'ordre des valeurs, il ne peut donc pas traiter les intervalles.
- **Arbre B+ simplifié (`index_btree.c`) :**
  - Arbre équilibré contenant jusqu'à 16 clés triées par nœud (très faible hauteur en $O(\log N)$).
  - Toutes les entrées `(clé, row_id)` sont dans les feuilles en bas, et **les feuilles sont chaînées entre elles** (`next`), ce qui permet de répondre aux requêtes par intervalle (`select_range`) en **$O(\log N + k)$** dans l'ordre trié.

### 3. Autres optimisations
- **Aiguillage automatique dans `query.c`** : `select_values` choisit prioritairement l'index Hash ($O(1)$), sinon le B+ Tree ($O(\log N)$), sinon un *Full Scan* ($O(N)$). `select_range` utilise automatiquement le B+ Tree s'il existe.
- **Mise à jour incrémentale** : `insert_row` met à jour tous les index de la table à chaque insertion.
- **Séparation recherche / affichage** (`ResultSet`) et résolution unique du nom de colonne avant la recherche.

---

## Complexité des opérations

Soit $N$ le nombre de lignes, $C$ le nombre de colonnes et $k$ le nombre de résultats retournés :

| Opération | Version Naïve (Liste chaînée) | Version Optimisée (Tableau dynamique) |
|---|---|---|
| `create_table_struct` | $O(C)$ | $O(C)$ |
| `insert_row` (sans index) | **$O(N)$** | **$O(1)$ amorti** |
| Insertion de $N$ lignes | **$O(N^2)$** | **$O(N)$** |
| Mise à jour index à l'insertion | $+O(1)$ (Hash) / $+O(\log N)$ (B+ Tree) | $+O(1)$ (Hash) / $+O(\log N)$ (B+ Tree) |
| `create_index` | $O(N)$ (Hash) / $O(N \log N)$ (B+ Tree) | $O(N)$ (Hash) / $O(N \log N)$ (B+ Tree) |
| `get_row(row_id)` | **$O(N)$** | **$O(1)$** |
| `select_values` **sans index** | **$O(N)$** (mémoire dispersée) | **$O(N)$** (mémoire contiguë, cache CPU) |
| `select_values` **avec B+ Tree** | **$O(\log N + k)$** | **$O(\log N + k)$** |
| `select_values` **avec Hash** | **$O(1 + k)$ en moyenne** | **$O(1 + k)$ en moyenne** |
| `select_range` **avec B+ Tree** | **$O(\log N + k)$** | **$O(\log N + k)$** |

---

## Analyse de performance et graphiques (Python / `matplotlib`)

Protocole (`bench/bench.c`, compilé en `-O3`) :
- Une même table possède des colonnes contenant **exactement les mêmes données** : sans index (`id_sans_idx`), avec B+ Tree (`id_btree`) et avec Hash (`id_hash`).
- On mesure le temps moyen par opération (µs) pour $N$ allant de $1\,000$ à $500\,000$ lignes.

| Opération (µs / opération) | $N = 1\,000$ | $N = 10\,000$ | $N = 100\,000$ | $N = 500\,000$ |
|---|---|---|---|---|
| `insert_row` — **Naïf** (liste chaînée) | 0,47 µs | 4,74 µs | **37,22 µs** | *(trop long : $O(N^2)$)* |
| `insert_row` — **Optimisé** (tableau dynamique) | 0,04 µs | 0,01 µs | **0,01 µs** | **0,01 µs** |
| `SELECT =` — **SANS index** (`Full Scan`) | 1,44 µs | 9,39 µs | 107,40 µs | **607,82 µs** |
| `SELECT =` — **AVEC B+ Tree** ($O(\log N)$) | 0,07 µs | 0,08 µs | 0,13 µs | **0,33 µs** |
| `SELECT =` — **AVEC Hash** ($O(1)$) | 0,03 µs | 0,02 µs | 0,04 µs | **0,11 µs** |
| `SELECT intervalle` (~1 %) — **SANS index** | 1,98 µs | 13,54 µs | 136,54 µs | **707,80 µs** |
| `SELECT intervalle` (~1 %) — **AVEC B+ Tree** | 0,08 µs | 0,33 µs | 2,27 µs | **15,79 µs** |

### 1. `SELECT WHERE` : Sans index vs B+ Tree vs Hash

| Échelle log-log | Échelle linéaire |
|---|---|
| ![SELECT log](results/select_index_vs_sans_index.png) | ![SELECT linéaire](results/select_linear.png) |

- **Sans index ($O(N)$) :** le temps grimpe linéairement jusqu'à **~608 µs** à $500\,000$ lignes.
- **Avec B+ Tree ($O(\log N)$) :** ~0,33 µs à $500\,000$ lignes (**~1 840× plus rapide** que sans index).
- **Avec Hash ($O(1)$) :** ~0,11 µs à $500\,000$ lignes (**~5 500× plus rapide** que sans index, et ~3× plus rapide que le B+ Tree sur une égalité stricte).

### 2. Requête par intervalle et comparaison Naïf vs Optimisé

| Intervalle (~1 % des lignes) : B+ Tree vs Sans index | Insertion : Liste chaînée vs Tableau dynamique |
|---|---|
| ![Intervalle](results/range_btree_vs_sans_index.png) | ![Insert](results/insert_naive_vs_opt.png) |

![Scan cache](results/scan_cache.png)
