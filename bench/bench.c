/*
 * Benchmark : mesure les opérations typiques pour différentes tailles N.
 * Compilé deux fois (bench_naive / bench_opt) : seul le stockage change.
 *
 * Sortie CSV : backend,operation,n,repetitions,total_ms,us_par_op
 * Usage : ./bin/bench_xxx [N_max]
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "db.h"

static uint64_t rng_state = 0x2545F4914F6CDD1DULL;
static uint32_t rnd(void) {
    rng_state ^= rng_state << 13; rng_state ^= rng_state >> 7; rng_state ^= rng_state << 17;
    return (uint32_t)(rng_state >> 32);
}

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

static const char* backend;
static volatile size_t sink;   /* empêche le compilateur de supprimer les requêtes */

static void report(const char* op, size_t n, size_t reps, double ms) {
    printf("%s,%s,%zu,%zu,%.3f,%.4f\n", backend, op, n, reps, ms, ms * 1000.0 / (double)reps);
    fflush(stdout);
}

/* Exécute `reps` requêtes avec un plan imposé et rapporte le temps moyen. */
typedef Condition (*CondGen)(size_t n);

static void bench_query(const Table* t, const char* op, size_t n, size_t reps,
                        CondGen gen, AccessPath plan) {
    double t0 = now_ms();
    for (size_t i = 0; i < reps; i++) {
        ResultSet rs = select_values_with_plan(t, gen(n), plan, NULL);
        sink += rs.count;
        free_result(&rs);
    }
    report(op, n, reps, now_ms() - t0);
}

static Condition gen_id_eq(size_t n)  { return (Condition){ "id", OP_EQ, val_int((int32_t)(rnd() % n)) }; }
/* salaire uniforme dans [1500, 10000[ -> "salaire < 1585" sélectionne ~1 % des lignes */
static Condition gen_sal_range(size_t n) {
    (void)n;
    return (Condition){ "salaire", OP_LT, val_float(1585.0f) };
}

static void run(size_t n) {
    Column cols[] = { {"id", TYPE_INT}, {"nom", TYPE_STRING}, {"age", TYPE_INT}, {"salaire", TYPE_FLOAT} };
    Table* t = create_table_struct("bench", cols, 4);
    char buf[32];

    /* 1. Insertion de N lignes */
    double t0 = now_ms();
    for (size_t i = 0; i < n; i++) {
        snprintf(buf, sizeof buf, "user_%u", rnd() % 1000000u);
        Value row[] = { val_int((int32_t)i), val_str(buf), val_int(18 + (int32_t)(rnd() % 50)),
                        val_float(1500.0f + (float)(rnd() % 850000) / 100.0f) };
        insert_row(t, row);
    }
    report("insert", n, n, now_ms() - t0);

    /* 2. Construction des index */
    t0 = now_ms(); create_index(t, "id", INDEX_HASH);       report("build_hash", n, n, now_ms() - t0);
    t0 = now_ms(); create_index(t, "id", INDEX_BTREE);      report("build_btree", n, n, now_ms() - t0);
    t0 = now_ms(); create_index(t, "salaire", INDEX_BTREE); report("build_btree_float", n, n, now_ms() - t0);

    /* 3. Égalité sur une clé unique : scan vs hash vs B+ tree */
    size_t scan_reps = n >= 100000 ? 50 : 200;
    bench_query(t, "select_eq_scan",  n, scan_reps, gen_id_eq, PLAN_FULL_SCAN);
    bench_query(t, "select_eq_hash",  n, 200000,    gen_id_eq, PLAN_HASH_INDEX);
    bench_query(t, "select_eq_btree", n, 200000,    gen_id_eq, PLAN_BTREE_INDEX);

    /* 4. Intervalle (~1 % de sélectivité) : scan vs B+ tree */
    bench_query(t, "select_range_scan",  n, scan_reps, gen_sal_range, PLAN_FULL_SCAN);
    bench_query(t, "select_range_btree", n, 2000,      gen_sal_range, PLAN_BTREE_INDEX);

    /* 5. Accès direct à une ligne par son identifiant */
    size_t get_reps = 2000;
    t0 = now_ms();
    for (size_t i = 0; i < get_reps; i++) sink += (size_t)get_row(t, rnd() % n)[0].as.int_val;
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
