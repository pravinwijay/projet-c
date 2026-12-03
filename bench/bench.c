/*
 * Benchmark :
 * 1. Insertion naïve (liste chaînée) vs optimisée (tableau dynamique).
 * 2. SELECT WHERE égalité : colonne SANS index vs colonne AVEC B+ Tree vs colonne AVEC Hash.
 * 3. SELECT par intervalle : colonne SANS index vs colonne AVEC B+ Tree.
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

static volatile size_t sink = 0;

static void run_for_size(size_t n) {
    Column cols[] = {
        {"id_sans_idx",  TYPE_INT},    /* SANS index               */
        {"id_btree",     TYPE_INT},    /* AVEC index B+ Tree       */
        {"id_hash",      TYPE_INT},    /* AVEC index Hash          */
        {"sal_sans_idx", TYPE_FLOAT},  /* SANS index               */
        {"sal_btree",    TYPE_FLOAT}   /* AVEC index B+ Tree       */
    };
    Table* t = create_table_struct("Bench", cols, 5);

    /* 1. Mesure de l'insertion de N lignes */
    double t0 = now_ms();
    for (size_t i = 0; i < n; i++) {
        /* Mélange simple pour éviter un ordre purement séquentiel sur les salaires */
        float sal = 1500.0f + (float)((i * 2654435761UL) % 850000) / 100.0f;
        int32_t id = (int32_t)i;
        Value row[] = { val_int(id), val_int(id), val_int(id), val_float(sal), val_float(sal) };
        insert_row(t, row);
    }
    double insert_ms = now_ms() - t0;
    printf("%s,insert,%zu,%.4f\n", storage_name(), n, (insert_ms * 1000.0) / (double)n);

    /* 2. Création des index sur les colonnes dédiées */
    create_index(t, "id_hash",   INDEX_HASH);
    create_index(t, "id_btree",  INDEX_BTREE);
    create_index(t, "sal_btree", INDEX_BTREE);

    size_t scan_reps = (n >= 100000) ? 50 : 200;

    /* 3a. SELECT égalité SANS index -> Full Scan O(N) */
    t0 = now_ms();
    for (size_t r = 0; r < scan_reps; r++) {
        ResultSet rs = select_values(t, "id_sans_idx", val_int((int32_t)((r * 7919) % n)));
        sink += rs.count;
        free_result(&rs);
    }
    printf("%s,select_sans_index,%zu,%.4f\n", storage_name(), n, ((now_ms() - t0) * 1000.0) / (double)scan_reps);

    /* 3b. SELECT égalité AVEC B+ Tree -> O(log N) */
    size_t idx_reps = 100000;
    t0 = now_ms();
    for (size_t r = 0; r < idx_reps; r++) {
        ResultSet rs = select_values(t, "id_btree", val_int((int32_t)((r * 7919) % n)));
        sink += rs.count;
        free_result(&rs);
    }
    printf("%s,select_btree,%zu,%.4f\n", storage_name(), n, ((now_ms() - t0) * 1000.0) / (double)idx_reps);

    /* 3c. SELECT égalité AVEC Hash -> O(1) */
    t0 = now_ms();
    for (size_t r = 0; r < idx_reps; r++) {
        ResultSet rs = select_values(t, "id_hash", val_int((int32_t)((r * 7919) % n)));
        sink += rs.count;
        free_result(&rs);
    }
    printf("%s,select_hash,%zu,%.4f\n", storage_name(), n, ((now_ms() - t0) * 1000.0) / (double)idx_reps);

    /* 4. SELECT par intervalle (~1 % des lignes : salaire entre 2000 et 2085) */
    t0 = now_ms();
    for (size_t r = 0; r < scan_reps; r++) {
        ResultSet rs = select_range(t, "sal_sans_idx", val_float(2000.0f), val_float(2085.0f));
        sink += rs.count;
        free_result(&rs);
    }
    printf("%s,range_sans_index,%zu,%.4f\n", storage_name(), n, ((now_ms() - t0) * 1000.0) / (double)scan_reps);

    size_t range_reps = 2000;
    t0 = now_ms();
    for (size_t r = 0; r < range_reps; r++) {
        ResultSet rs = select_range(t, "sal_btree", val_float(2000.0f), val_float(2085.0f));
        sink += rs.count;
        free_result(&rs);
    }
    printf("%s,range_btree,%zu,%.4f\n", storage_name(), n, ((now_ms() - t0) * 1000.0) / (double)range_reps);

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
