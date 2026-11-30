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
make bench      # benchmark complet -> results/*.csv, results/*.svg, results/summary.md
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

Machine : Mac (Apple clang 21, `-O3`). Table de 4 colonnes
(`id INT`, `nom STRING`, `age INT`, `salaire FLOAT`), données pseudo-aléatoires
reproductibles. Les temps sont **par opération, en microsecondes**. Le
tableau complet est dans `results/summary.md`, les données brutes dans
`results/all.csv`.

| Opération (µs/op) | N = 10 000 | N = 200 000 | N = 1 000 000 |
|---|---|---|---|
| insert, naïf | 5,8 | **108,8** | (non mesurable en temps raisonnable) |
| insert, optimisé | 0,049 | **0,050** | 0,049 |
| get_row, naïf | 7,2 | 106,5 | – |
| get_row, optimisé | 0,002 | 0,005 | 0,008 |
| `id = x`, full scan naïf | 16,0 | 279,2 | – |
| `id = x`, full scan optimisé | 4,4 | 114,4 | 945,7 |
| `id = x`, B+ tree | 0,084 | 0,153 | 0,324 |
| `id = x`, hash | 0,027 | 0,048 | 0,121 |
| `salaire < s` (~1 %), full scan | 5,1 | 117,4 | 957,2 |
| `salaire < s` (~1 %), B+ tree | 0,29 | 6,7 | 32,7 |

### Graphiques

| | |
|---|---|
| ![insertion](results/insert.svg) | ![scan](results/scan.svg) |
| ![égalité](results/equality.svg) | ![intervalle](results/range.svg) |

### Interprétation

1. **Insertion, liste chaînée contre tableau dynamique.** Le temps d'une
   insertion naïve croît linéairement avec N (pente 1 en échelle log-log),
   donc la construction complète est en O(N²). Une insertion optimisée a un
   coût constant d'environ 50 ns. À N = 200 000, l'écart est d'un facteur
   **environ 2 000**. Le doublement de capacité garantit au plus 2N copies au
   total.
2. **Full scan et effet du cache.** Les deux versions sont en O(N), mais le
   tableau contigu est environ 2,5 fois plus rapide. Deux raisons : un accès
   séquentiel que le préchargeur matériel anticipe, au lieu de suivre des
   pointeurs, et une boucle spécialisée par type qui évite de tester le type à
   chaque ligne. À noter : l'écart est modéré parce que `malloc` place ici les
   nœuds successifs presque côte à côte. Dans un tas fragmenté par des
   insertions et suppressions mêlées, la liste chaînée serait bien plus lente.
3. **Index de hachage.** Le temps reste quasi constant (de 0,03 à 0,12 µs)
   pendant que N est multiplié par 1 000. La légère hausse au-delà de 200 000
   lignes vient des défauts de cache : l'index ne tient plus dans les caches
   L2/L3. Le coût reste O(1) en nombre d'opérations, mais chaque accès mémoire
   coûte plus cher. Face au full scan à 10⁶ lignes, le gain est d'un facteur
   **environ 7 800**.
4. **Hash contre B+ tree pour l'égalité.** Le B+ tree est 2 à 3 fois plus
   lent, conformément à O(1) contre O(log N), mais il sait aussi traiter les
   intervalles.
5. **Intervalles.** Le B+ tree est en O(log N + k). Avec 1 % de lignes
   sélectionnées, le coût est dominé par k (10 000 résultats à 10⁶ lignes),
   ce qui donne environ 30 fois mieux que le full scan. Plus la requête est
   sélective, plus l'écart grandit.
6. **Les index ne dépendent pas du stockage.** Les recherches par index ont le
   même coût dans les deux versions. En revanche, **lire** les lignes trouvées
   coûte O(N) par ligne avec la liste chaînée (`get_row`) : la liste chaînée
   annule l'intérêt de l'index dès qu'on veut récupérer les données.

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
