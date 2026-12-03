/*
 * Benchmark :
 * 1. Compare l'insertion naïve (liste chaînée) vs optimisée (tableau dynamique).
 * 2. Compare SELECT WHERE sur une colonne SANS index (`id_sans_idx`) vs une
 *    colonne AVEC index (`id_idx`) contenant exactement les mêmes valeurs,
 *    en fonction de la taille N de la table.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "table.h"
#include "index.h"
#include "query.h"

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

static volatile size_t sink = 0; /* empêche le compilateur d'ignorer les requêtes */

static void run_for_size(size_t n) {
    Column cols[] = {
        {"id_idx",      TYPE_INT},    /* colonne AVEC index */
        {"id_sans_idx", TYPE_INT},    /* colonne SANS index (mêmes données) */
        {"nom",         TYPE_STRING},
        {"salaire",     TYPE_FLOAT}
    };
    Table* t = create_table_struct("Bench", cols, 4);
    char buf[32];

    /* 1. Mesure de l'insertion de N lignes */
    double t0 = now_ms();
    for (size_t i = 0; i < n; i++) {
        snprintf(buf, sizeof(buf), "employe_%zu", i);
        Value row[] = {
            val_int((int32_t)i),
            val_int((int32_t)i),
            val_str(buf),
            val_float(2000.0f + (float)(i % 3000))
        };
        insert_row(t, row);
    }
    double insert_ms = now_ms() - t0;
    printf("%s,insert,%zu,%.4f\n", storage_name(), n, (insert_ms * 1000.0) / (double)n);

    /* 2. Création de l'index UNIQUEMENT sur la colonne id_idx */
    create_index(t, "id_idx");

    /* 3. SELECT WHERE sur la colonne SANS index -> Full Scan O(N) */
    size_t scan_reps = (n >= 100000) ? 50 : 200;
    t0 = now_ms();
    for (size_t r = 0; r < scan_reps; r++) {
        int32_t target = (int32_t)((r * 7919) % n);
        ResultSet rs = select_values(t, "id_sans_idx", val_int(target));
        sink += rs.count;
        free_result(&rs);
    }
    double scan_ms = now_ms() - t0;
    printf("%s,select_sans_index,%zu,%.4f\n", storage_name(), n, (scan_ms * 1000.0) / (double)scan_reps);

    /* 4. SELECT WHERE sur la colonne AVEC index -> Hash O(1) */
    size_t idx_reps = 100000;
    t0 = now_ms();
    for (size_t r = 0; r < idx_reps; r++) {
        int32_t target = (int32_t)((r * 7919) % n);
        ResultSet rs = select_values(t, "id_idx", val_int(target));
        sink += rs.count;
        free_result(&rs);
    }
    double idx_ms = now_ms() - t0;
    printf("%s,select_avec_index,%zu,%.4f\n", storage_name(), n, (idx_ms * 1000.0) / (double)idx_reps);

    fflush(stdout);
    free_table(t);
}

int main(int argc, char** argv) {
    size_t max_n = (argc > 1) ? (size_t)strtoull(argv[1], NULL, 10) : 500000;
    size_t sizes[] = { 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000 };

    printf("backend,operation,n,us_par_op\n");
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        if (sizes[i] <= max_n) {
            run_for_size(sizes[i]);
        }
    }
    return (sink == 123456789) ? 1 : 0;
}
