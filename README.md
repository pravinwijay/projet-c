# SGBD relationnel simplifié en C

Implémentation en C11 d'un système de gestion de base de données relationnelle en mémoire avec typage fort (`INT`, `FLOAT`, `STRING`, `BOOL`), gestion d'index par table de hachage dynamique, et comparaison de performance entre **deux structures de stockage** (une naïve sous-optimale et une optimisée).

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
  types.h          Types de données (Value, Column, Schema, Table, ResultSet)
  table.h          Création de table, insertion et interface de stockage
  index.h          Index par table de hachage dynamique
  query.h          Sélection de lignes (select_values) et affichage
src/
  table.c          Logique commune des tables + vérification du schéma
  storage_naive.c  Stockage sous-optimal : liste simplement chaînée
  storage_opt.c    Stockage optimal : tableau dynamique (realloc x2)
  index_hash.c     Table de hachage avec redimensionnement automatique
  query.c          Choix automatique : Index Hash O(1) ou Full Scan O(N)
  main.c           Exemple simple d'utilisation
tests/
  test_db.c        Tests unitaires (vérification avec assert)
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

create_index(t, "nom");   // Crée un index de hachage dynamique sur "nom"

ResultSet rs = select_values(t, "nom", val_str("Alice"));
print_results(t, rs);
free_result(&rs);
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
  - Quand le tableau est plein, sa capacité est **doublée** (`realloc` $\times 2$) : l'insertion s'effectue directement à la fin en **$O(1)$ amorti** (et **$O(N)$** pour $N$ lignes).
  - La contiguïté mémoire permet au cache du processeur de précharger les lignes suivantes lors d'un parcours séquentiel, et permet un accès direct `get_row(id)` en **$O(1)$**.

### 2. Indexation (`index_hash.c`)
- **Table de hachage dynamique** associant chaque valeur de la colonne indexée à son numéro de ligne (`row_id`).
- Gère tous les types du schéma (`djb2` pour les chaînes, hachage multiplicatif pour `INT` et `FLOAT`).
- **Redimensionnement automatique (*rehash*)** : dès que le facteur de charge dépasse **75 %**, le nombre de *buckets* double afin de maintenir des listes de collision très courtes et garantir une recherche en **$O(1)$ en moyenne**.
- **Mise à jour automatique** : chaque appel à `insert_row` met immédiatement à jour les index existants de la table.

### 3. Autres optimisations par rapport à une approche naïve
- **Choix automatique dans `select_values`** : si la colonne ciblée possède un index, la recherche passe par la table de hachage en $O(1)$ ; sinon elle effectue un parcours complet (*Full Table Scan*) en $O(N)$.
- **Résolution unique du nom de colonne** : `strcmp` sur le nom de colonne est exécuté une seule fois avant la recherche, et non à chaque ligne parcourue.
- **Séparation recherche / affichage** : `select_values` retourne un `ResultSet` d'identifiants de lignes sans faire de `printf`, ce qui permet de mesurer les performances réelles sans le coût d'affichage terminal.

---

## Complexité des opérations

Soit $N$ le nombre de lignes dans la table et $C$ le nombre de colonnes :

| Opération | Version Naïve (Liste chaînée) | Version Optimisée (Tableau dynamique) |
|---|---|---|
| `create_table_struct` | $O(C)$ | $O(C)$ |
| `insert_row` (sans index) | **$O(N)$** | **$O(1)$ amorti** |
| Insertion de $N$ lignes | **$O(N^2)$** | **$O(N)$** |
| Mise à jour d'un index à l'insertion | $O(1)$ amorti | $O(1)$ amorti |
| `create_index` (sur table existante) | $O(N)$ | $O(N)$ |
| `get_row(row_id)` | **$O(N)$** | **$O(1)$** |
| `select_values` **sans index** | **$O(N)$** (mémoire dispersée) | **$O(N)$** (mémoire contiguë, cache CPU) |
| `select_values` **avec index Hash** | **$O(1)$ en moyenne** ($O(N)$ pire cas) | **$O(1)$ en moyenne** ($O(N)$ pire cas) |

---

## Analyse de performance et graphiques (Python / `matplotlib`)

Protocole (`bench/bench.c`, compilé en `-O3`) :
- Une même table possède deux colonnes contenant **exactement les mêmes entiers** : `id_idx` (avec index) et `id_sans_idx` (sans index).
- On mesure le temps moyen par opération (en microsecondes µs) lorsque la taille $N$ de la table varie de $1\,000$ à $500\,000$ lignes.

| Opération (µs / opération) | $N = 1\,000$ | $N = 10\,000$ | $N = 100\,000$ | $N = 500\,000$ |
|---|---|---|---|---|
| `insert_row` — **Naïf** (liste chaînée) | 1,29 µs | 5,06 µs | **38,38 µs** | *(trop long : $O(N^2)$)* |
| `insert_row` — **Optimisé** (tableau dynamique) | 0,13 µs | 0,08 µs | **0,05 µs** | **0,05 µs** |
| `SELECT WHERE` — **Colonne SANS index** (optimisé) | 1,51 µs | 10,61 µs | 71,04 µs | **694,88 µs** |
| `SELECT WHERE` — **Colonne AVEC index** (optimisé) | 0,03 µs | 0,03 µs | 0,02 µs | **0,10 µs** |

### 1. `SELECT WHERE` : Colonne avec index vs Colonne sans index

| Échelle log-log | Échelle linéaire |
|---|---|
| ![SELECT log](results/select_index_vs_sans_index.png) | ![SELECT linéaire](results/select_linear.png) |

- **Colonne sans index (`Full Scan`) :** le temps de recherche grandit linéairement avec $N$ ($O(N)$), atteignant **~695 µs** à $500\,000$ lignes.
- **Colonne avec index (`Hash`) :** le temps reste quasi constant autour de **0,02 à 0,10 µs** ($O(1)$), soit un gain d'un facteur **~7 000** à $500\,000$ lignes. La légère hausse au-delà de $200\,000$ lignes s'explique par la taille de l'index qui dépasse le cache du processeur et accède à la RAM.

### 2. Comparaison Naïf (Liste chaînée) vs Optimisé (Tableau dynamique)

| Insertion d'une ligne | Parcours complet sans index (effet cache CPU) |
|---|---|
| ![Insert](results/insert_naive_vs_opt.png) | ![Scan cache](results/scan_cache.png) |

- **Insertion :** la liste chaînée croît en $O(N)$ par insertion (~38 µs à $100\,000$ lignes), tandis que le tableau dynamique reste plat à **~0,05 µs** grâce au doublement de capacité (**~720× plus rapide** à $N = 100\,000$).
- **Full Scan :** même sans index (deux algorithmes en $O(N)$), le tableau dynamique est plus rapide que la liste chaînée grâce à la **localité spatiale en cache CPU** (pas de sauts de pointeurs en mémoire).
