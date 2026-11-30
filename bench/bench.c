/*
 * Benchmark : mesure les opérations typiques pour différentes tailles N.
 * Compilé deux fois (bench_naive / bench_opt) : seul le stockage change.
 *
 * Scénario exact pour comparer AVEC vs SANS index :
 *   - `id_idx`   et `id_sans_idx`   ont exactement les mêmes valeurs (0..N-1).
 *   - `sal_idx`  et `sal_sans_idx`  ont exactement les mêmes valeurs.
 *   - On crée les index UNIQUEMENT sur `id_idx` (Hash + B+Tree) et `sal_idx` (B+Tree).
 *   - On appelle la fonction normale `select_values()` : le moteur choisit
 *     tout seul l'index sur `*_idx` et le parcours complet sur `*_sans_idx`.
 *
 * Sortie CSV : backend,operation,n,repetitions,total_ms,us_par_op
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "db.h"

static uint64_t rng_state = 0x2545F4914F6CDD1DULL;
static uint32_t rnd(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return (uint32_t)(rng_state >> 32);
}

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

static const char* backend;
static volatile size_t sink;

static void report(const char* op, size_t n, size_t reps, double ms) {
    printf("%s,%s,%zu,%zu,%.3f,%.4f\n", backend, op, n, reps, ms, ms * 1000.0 / (double)reps);
    fflush(stdout);
}

static void run(size_t n) {
    Column cols[] = {
        {"id_idx",       TYPE_INT},    /* aura un index Hash + B+ tree */
        {"id_sans_idx",  TYPE_INT},    /* SANS index (mêmes valeurs)   */
        {"nom",          TYPE_STRING},
        {"sal_idx",      TYPE_FLOAT},  /* aura un index B+ tree        */
        {"sal_sans_idx", TYPE_FLOAT}   /* SANS index (mêmes valeurs)   */
    };
    Table* t = create_table_struct("bench", cols, 5);
    char buf[32];

    /* 1. Insertion de N lignes */
    double t0 = now_ms();
    for (size_t i = 0; i < n; i++) {
        snprintf(buf, sizeof buf, "user_%u", rnd() % 1000000u);
        float sal = 1500.0f + (float)(rnd() % 850000) / 100.0f;
        Value row[] = {
            val_int((int32_t)i),
            val_int((int32_t)i),
            val_str(buf),
            val_float(sal),
            val_float(sal)
        };
        insert_row(t, row);
    }
    report("insert", n, n, now_ms() - t0);

    /* 2. Création des index uniquement sur id_idx et sal_idx */
    t0 = now_ms(); create_index(t, "id_idx",  INDEX_HASH);  report("build_hash",        n, n, now_ms() - t0);
    t0 = now_ms(); create_index(t, "id_idx",  INDEX_BTREE); report("build_btree",       n, n, now_ms() - t0);
    t0 = now_ms(); create_index(t, "sal_idx", INDEX_BTREE); report("build_btree_float", n, n, now_ms() - t0);

    size_t scan_reps = n >= 100000 ? 50 : 200;

    /* 3. SELECT WHERE égalité : colonne SANS index vs colonne AVEC index */
    t0 = now_ms();
    for (size_t i = 0; i < scan_reps; i++) {
        Condition c = { "id_sans_idx", OP_EQ, val_int((int32_t)(rnd() % n)) };
        ResultSet rs = select_values(t, c);   /* pas d'index -> Full Scan automatique */
        sink += rs.count;
        free_result(&rs);
    }
    report("select_eq_sans_index", n, scan_reps, now_ms() - t0);

    t0 = now_ms();
    for (size_t i = 0; i < 200000; i++) {
        Condition c = { "id_idx", OP_EQ, val_int((int32_t)(rnd() % n)) };
        ResultSet rs = select_values(t, c);   /* index Hash choisi automatiquement */
        sink += rs.count;
        free_result(&rs);
    }
    report("select_eq_hash", n, 200000, now_ms() - t0);

    t0 = now_ms();
    for (size_t i = 0; i < 200000; i++) {
        Condition c = { "id_idx", OP_EQ, val_int((int32_t)(rnd() % n)) };
        ResultSet rs = select_values_with_plan(t, c, PLAN_BTREE_INDEX, NULL);
        sink += rs.count;
        free_result(&rs);
    }
    report("select_eq_btree", n, 200000, now_ms() - t0);

    /* 4. SELECT WHERE intervalle (~1 % des lignes) : SANS index vs AVEC B+ tree */
    t0 = now_ms();
    for (size_t i = 0; i < scan_reps; i++) {
        Condition c = { "sal_sans_idx", OP_LT, val_float(1585.0f) };
        ResultSet rs = select_values(t, c);   /* pas d'index -> Full Scan */
        sink += rs.count;
        free_result(&rs);
    }
    report("select_range_sans_index", n, scan_reps, now_ms() - t0);

    t0 = now_ms();
    for (size_t i = 0; i < 2000; i++) {
        Condition c = { "sal_idx", OP_LT, val_float(1585.0f) };
        ResultSet rs = select_values(t, c);   /* B+ tree choisi automatiquement */
        sink += rs.count;
        free_result(&rs);
    }
    report("select_range_btree", n, 2000, now_ms() - t0);

    /* 5. Accès direct à une ligne par son identifiant */
    size_t get_reps = 2000;
    t0 = now_ms();
    for (size_t i = 0; i < get_reps; i++)
        sink += (size_t)get_row(t, rnd() % n)[0].as.int_val;
    report("get_row", n, get_reps, now_ms() - t0);

    free_table(t);
}

int main(int argc, char** argv) {
    backend = storage_backend_name();
    size_t max_n = argc > 1 ? (size_t)strtoull(argv[1], NULL, 10) : 1000000;
    const size_t sizes[] = { 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000, 1000000 };

    printf("backend,operation,n,repetitions,total_ms,us_par_op\n");
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
        if (sizes[i] <= max_n) run(sizes[i]);
    return (int)(sink & 0);
}
