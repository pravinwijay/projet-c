# SGBD relationnel simplifié en C

Mini base de données en mémoire écrite en C11 : schéma typé, insertion,
requêtes (`=`, `<`, `<=`, `>`, `>=`), index de hachage et B+ tree, et choix
automatique du chemin d'accès. Le projet contient **deux implémentations du
stockage**, une naïve (sous-optimale par choix) et une optimisée, pour comparer
leurs performances.

## Compilation et utilisation

```sh
make            # compile tout (demo, tests, bench) dans bin/
make demo       # démonstration de l'API
make test       # tests unitaires, avec ASan/UBSan, sur les 2 implémentations
make bench      # benchmark complet -> results/*.csv, results/*.png (matplotlib), results/summary.md
```

Chaque programme existe en deux variantes : `bin/xxx_naive` (liste chaînée) et
`bin/xxx_opt` (tableau dynamique). **Seul le fichier de stockage change**
(`src/storage_naive.c` ou `src/storage_opt.c`), le reste du code est commun :
la comparaison porte donc uniquement sur la structure de données.

## Architecture

```
include/types.h      Value (union taguée), Column, Schema, CompareOp, ResultSet
include/db.h         API publique
include/storage.h    interface du moteur de stockage
include/index.h      interface des index
src/db.c             schéma, vérification des types, maintien des index, planificateur
src/storage_naive.c  liste chaînée (version sous-optimale)
src/storage_opt.c    tableau dynamique contigu (version optimisée)
src/index_hash.c     table de hachage (chaînage par indices, redimensionnement)
src/index_btree.c    B+ tree (feuilles chaînées)
tests/test_db.c      tests (vérification croisée index / full scan)
bench/               benchmark + génération des graphiques
```

```mermaid
flowchart LR
    API["API db.h"] --> DB["db.c : types, planificateur"]
    DB --> S{"storage.h"}
    S --> N["storage_naive.c : liste chaînée"]
    S --> O["storage_opt.c : tableau dynamique"]
    DB --> H["index_hash.c"]
    DB --> B["index_btree.c"]
```

## API

```c
Column cols[] = { {"id", TYPE_INT}, {"nom", TYPE_STRING}, {"salaire", TYPE_FLOAT} };
Table* t = create_table_struct("Employes", cols, 3);

insert_row(t, (Value[]){ val_int(1), val_str("Alice"), val_float(4500.5f) });

create_index(t, "nom", INDEX_HASH);       // égalité en O(1)
create_index(t, "salaire", INDEX_BTREE);  // égalité et intervalles en O(log N)

ResultSet rs = select_values(t, (Condition){ "salaire", OP_GE, val_float(3000) });
print_results(t, &rs);   // ou get_row(t, rs.row_ids[i])
free_result(&rs);
free_table(t);
```

* `insert_row` vérifie les types par rapport au schéma (`DB_ERR_TYPE`), fait une
  copie profonde des chaînes et **met à jour tous les index** de la table.
* `select_values` choisit le chemin d'accès : index de hachage pour une égalité,
  sinon B+ tree, sinon parcours complet (full scan).
  `select_values_with_plan` permet d'imposer un plan (utile pour les mesures).
* La recherche renvoie des identifiants de lignes (`ResultSet`) au lieu
  d'afficher les résultats directement : on peut la chronométrer sans le coût
  des `printf`.

## Choix des structures de données

### Stockage des lignes

| | Naïf : liste chaînée | Optimisé : tableau dynamique |
|---|---|---|
| Disposition | 1 nœud + 1 tableau de valeurs par ligne, dispersés dans le tas | Un seul bloc `data[row * ncols + col]` |
| Insertion | Parcours jusqu'à la fin (pas de pointeur de queue) : **O(N)** | Capacité doublée quand le tableau est plein : **O(1) amorti** |
| `get_row(id)` | **O(N)** | **O(1)** |
| Scan | O(N), 2 déréférencements de pointeur par ligne | O(N), pas mémoire constant, boucle spécialisée par type |
| Allocations par ligne | 2 (+ chaînes) | 0 amorti (+ chaînes) |

### Index de hachage

* Chaînage. Les entrées sont rangées dans un tableau contigu, et les chaînes de
  collision utilisent des **indices** plutôt que des pointeurs : pas de `malloc`
  par entrée, et un redimensionnement ne déplace aucune entrée.
* **Facteur de charge ≤ 0,75** : le nombre de buckets double quand il est
  dépassé, ce qui garde des chaînes de longueur moyenne constante.
* Nombre de buckets en puissance de 2 : on calcule `hash & mask` au lieu de `%`.
* Hachage pour **tous les types** : splitmix64 pour les `int`, les bits du
  `float` (avec -0.0 assimilé à +0.0), FNV-1a pour les chaînes. Le hash
  complet est mémorisé dans l'entrée, ce qui évite des `strcmp` inutiles.

### Index B+ tree

* 32 clés par nœud : l'arbre reste très peu profond (hauteur 4 à 5 pour
  10⁶ lignes), et la recherche dans un nœud est une dichotomie sur un tableau
  contigu.
* Les entrées sont triées par le couple (clé, row_id), qui est unique : les
  doublons de clé sont gérés naturellement.
* Les feuilles sont chaînées : une requête par intervalle descend une seule fois
  dans l'arbre, puis lit les feuilles à la suite. Coût **O(log N + k)**, avec
  des résultats triés.

## Complexité des opérations

N = nombre de lignes, k = nombre de résultats, C = nombre de colonnes,
I = nombre d'index sur la table.

| Opération | Naïf | Optimisé |
|---|---|---|
| `create_table_struct` | O(C²) (contrôle des doublons de noms) | O(C²) |
| `insert_row` | **O(N)** + coût des index | **O(1) amorti** + coût des index |
| N insertions | **O(N²)** | **O(N)** |
| Mise à jour d'un index hash à l'insertion | O(1) amorti | O(1) amorti |
| Mise à jour d'un B+ tree à l'insertion | O(log N) | O(log N) |
| `create_index` hash | O(N) | O(N) |
| `create_index` B+ tree | O(N log N) | O(N log N) |
| `select` sans index (full scan) | O(N) | O(N), environ 2,5 fois plus rapide en pratique |
| `select` `=` avec index hash | O(1 + k) en moyenne, O(N) au pire | idem |
| `select` `=` / intervalle avec B+ tree | O(log N + k) | idem |
| `get_row(id)` | **O(N)** | **O(1)** |
| Mémoire | O(N·C) + 2 pointeurs et 2 en-têtes `malloc` par ligne | O(N·C), au plus 2 fois la place nécessaire |

## Analyse de performance

Machine : Mac (Apple clang 21, `-O3`). Table de 5 colonnes où les colonnes
`id_idx` / `id_sans_idx` et `sal_idx` / `sal_sans_idx` contiennent exactement
les mêmes valeurs : seules `id_idx` et `sal_idx` sont indexées, afin de comparer
directement un `SELECT WHERE` sur une colonne indexée face à une colonne non
indexée lorsque la taille $N$ de la table augmente. Les graphiques sont générés
en Python avec `matplotlib` (`bench/plot.py`).

| Opération (µs/op) | N = 10 000 | N = 200 000 | N = 1 000 000 |
|---|---|---|---|
| insert, naïf (liste chaînée) | 4,2 | **77,3** | (non mesurable en temps raisonnable) |
| insert, optimisé (tableau) | 0,053 | **0,049** | 0,049 |
| `SELECT WHERE` `=`, colonne **sans index** (naïf) | 14,2 | 278,7 | – |
| `SELECT WHERE` `=`, colonne **sans index** (optimisé) | 5,0 | 148,2 | **1 153,5** |
| `SELECT WHERE` `=`, colonne **avec B+ tree** | 0,078 | 0,162 | **0,291** |
| `SELECT WHERE` `=`, colonne **avec Hash** | 0,028 | 0,055 | **0,122** |
| `SELECT WHERE` `<`, colonne **sans index** (~1 %) | 5,5 | 155,3 | **1 153,8** |
| `SELECT WHERE` `<`, colonne **avec B+ tree** (~1 %) | 0,32 | 6,4 | **32,3** |

### Graphiques (Python / matplotlib)

![SELECT avec vs sans index (log)](results/select_index_vs_sans_index.png)

| | |
|---|---|
| ![SELECT linéaire](results/select_linear.png) | ![Intervalle](results/range.png) |
| ![Insertion](results/insert.png) | ![Effet du cache](results/scan_cache.png) |

### Interprétation

1. **`SELECT WHERE` sur colonne sans index contre colonne avec index.** Sur une
   colonne non indexée (`id_sans_idx`), le moteur parcourt toutes les lignes en
   $O(N)$ : le temps explose linéairement jusqu'à **1 153 µs** pour 10⁶ lignes.
   Sur la colonne indexée (`id_idx`), le temps reste quasi plat : **0,12 µs** en
   Hash ($O(1)$) et **0,29 µs** en B+ tree ($O(\log N)$), soit un gain d'un
   facteur **~9 400** à 1 million de lignes.
2. **Insertion, liste chaînée contre tableau dynamique.** Le temps d'une
   insertion naïve croît linéairement avec $N$, donc la construction complète
   est en $O(N^2)$. Une insertion optimisée reste constante autour de 50 ns
   (facteur **~1 500** à $N = 200\,000$).
3. **Full scan et effet du cache CPU.** Sans index, les deux stockages sont en
   $O(N)$, mais le tableau contigu est ~2 à 2,5 fois plus rapide que la liste
   chaînée grâce à la localité spatiale en cache et à la boucle spécialisée par
   type.
4. **Requêtes par intervalle (`<`, `>`, `<=`, `>=`).** Le Hash ne peut pas
   répondre aux inégalités (le hachage casse l'ordre). Le B+ tree descend en
   $O(\log N)$ jusqu'à la première feuille puis parcourt les feuilles chaînées en
   $O(k)$, soit **~36 fois plus rapide** que la colonne sans index pour 1 % de
   lignes sélectionnées.

## Optimisations par rapport à l'implémentation naïve

1. Tableau dynamique avec doublement de capacité au lieu d'une liste chaînée :
   insertion en O(1) amorti au lieu de O(N).
2. Stockage contigu : localité mémoire, scan plus rapide, `get_row` en O(1).
3. Une seule allocation pour toutes les lignes au lieu de 2 `malloc` par ligne.
4. Boucle de scan spécialisée par type et par opérateur : le `switch` sur le
   type est sorti de la boucle.
5. Index de hachage avec redimensionnement automatique (facteur de charge
   ≤ 0,75), nombre de buckets en puissance de 2, hash mémorisé, entrées
   contiguës chaînées par indices.
6. Fonction de hachage pour tous les types : la v1 envoyait FLOAT et BOOL dans
   un seul bucket.
7. Index B+ tree pour les intervalles, avec des feuilles chaînées.
8. Index maintenus automatiquement à chaque insertion : la v1 devenait
   périmée.
9. Planificateur : choix automatique du chemin d'accès le moins coûteux.
10. Recherche séparée de l'affichage (`ResultSet`).

## Validation

* `make test` : 34 vérifications sur chaque version, compilées avec
  AddressSanitizer et UBSan. Pour des données aléatoires (avec doublons,
  valeurs négatives, chaînes, flottants, booléens), le résultat obtenu via
  chaque index doit être **exactement le même ensemble** que celui du full
  scan, pour les 5 opérateurs. L'index est créé à mi-chemin des insertions,
  ce qui teste à la fois sa construction et sa mise à jour.
* `leaks --atExit` (macOS) : 0 fuite mémoire.

## Pistes d'amélioration

* **Stockage en colonnes** (un tableau typé par colonne) : un scan sur une
  colonne ne lirait que les données utiles. Avec le stockage en lignes actuel
  (64 octets par ligne), chaque ligne lue charge une ligne de cache entière pour
  16 octets utiles, ce qui explique la limitation par la bande passante mémoire
  à 10⁶ lignes.
* Zone mémoire dédiée aux chaînes (une seule allocation au lieu d'un `malloc`
  par chaîne), et partage des chaînes identiques.
* Suppression et mise à jour de lignes (pierres tombales, fusion de nœuds dans
  le B+ tree).
* Conditions composées (`AND` / `OR`) et projection de colonnes.
