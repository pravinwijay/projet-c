/*
 * Tests unitaires. Stratégie principale : vérification croisée.
 * Pour des données aléatoires, le résultat via index (hash / B+ tree)
 * doit être exactement le même ensemble que celui du full scan.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"

static int failures = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #cond); } } while (0)

static uint64_t rng_state = 42;
static uint32_t rnd(void) {               /* xorshift64 : reproductible */
    rng_state ^= rng_state << 13; rng_state ^= rng_state >> 7; rng_state ^= rng_state << 17;
    return (uint32_t)(rng_state >> 32);
}

static int cmp_size(const void* a, const void* b) {
    size_t x = *(const size_t*)a, y = *(const size_t*)b;
    return (x > y) - (x < y);
}

/* Compare deux ResultSet comme des ensembles. */
static bool same_set(ResultSet* a, ResultSet* b) {
    if (a->status != DB_OK || b->status != DB_OK || a->count != b->count) return false;
    qsort(a->row_ids, a->count, sizeof(size_t), cmp_size);
    qsort(b->row_ids, b->count, sizeof(size_t), cmp_size);
    for (size_t i = 0; i < a->count; i++) if (a->row_ids[i] != b->row_ids[i]) return false;
    return true;
}

static bool check_plan(Table* t, Condition c, AccessPath plan) {
    AccessPath used;
    ResultSet idx  = select_values_with_plan(t, c, plan, &used);
    ResultSet scan = select_values_with_plan(t, c, PLAN_FULL_SCAN, NULL);
    bool ok = (used == plan) && same_set(&idx, &scan);
    free_result(&idx); free_result(&scan);
    return ok;
}

static void test_create(void) {
    Column dup[] = { {"a", TYPE_INT}, {"a", TYPE_INT} };
    CHECK(create_table_struct("T", dup, 2) == NULL);
    CHECK(create_table_struct("T", dup, 0) == NULL);
    Column ok[] = { {"a", TYPE_INT}, {"b", TYPE_STRING} };
    Table* t = create_table_struct("T", ok, 2);
    CHECK(t != NULL && t->row_count == 0);
    CHECK(find_column(t, "b") == 1 && find_column(t, "z") == -1);
    free_table(t);
}

static void test_insert_and_types(void) {
    Column c[] = { {"id", TYPE_INT}, {"nom", TYPE_STRING} };
    Table* t = create_table_struct("T", c, 2);
    char buf[16] = "Alice";
    CHECK(insert_row(t, (Value[]){ val_int(1), val_str(buf) }) == DB_OK);
    buf[0] = 'X';  /* la table doit avoir fait une copie profonde */
    CHECK(insert_row(t, (Value[]){ val_float(1.0f), val_str("x") }) == DB_ERR_TYPE);
    CHECK(t->row_count == 1);
    const Value* r = get_row(t, 0);
    CHECK(r && r[0].as.int_val == 1 && strcmp(r[1].as.string_val, "Alice") == 0);
    CHECK(get_row(t, 1) == NULL);

    ResultSet rs = select_values(t, (Condition){ "nom", OP_EQ, val_int(3) });
    CHECK(rs.status == DB_ERR_TYPE); free_result(&rs);
    rs = select_values(t, (Condition){ "zzz", OP_EQ, val_int(3) });
    CHECK(rs.status == DB_ERR_COLUMN); free_result(&rs);
    CHECK(create_index(t, "zzz", INDEX_HASH) == DB_ERR_COLUMN);
    CHECK(create_index(t, "id", INDEX_HASH) == DB_OK);
    CHECK(create_index(t, "id", INDEX_HASH) == DB_ERR_EXISTS);
    /* index hash impossible pour un intervalle */
    rs = select_values_with_plan(t, (Condition){ "id", OP_LT, val_int(3) }, PLAN_HASH_INDEX, NULL);
    CHECK(rs.status == DB_ERR_ARG); free_result(&rs);
    free_table(t);
}

/* Index créé à mi-parcours : vérifie construction ET maintenance. */
static void test_index_consistency(void) {
    Column c[] = { {"k", TYPE_INT}, {"s", TYPE_STRING}, {"f", TYPE_FLOAT}, {"b", TYPE_BOOL} };
    Table* t = create_table_struct("T", c, 4);
    const size_t N = 20000;
    char buf[32];
    for (size_t i = 0; i < N; i++) {
        if (i == N / 2) {
            CHECK(create_index(t, "k", INDEX_HASH) == DB_OK);
            CHECK(create_index(t, "k", INDEX_BTREE) == DB_OK);
            CHECK(create_index(t, "s", INDEX_HASH) == DB_OK);
            CHECK(create_index(t, "s", INDEX_BTREE) == DB_OK);
            CHECK(create_index(t, "f", INDEX_BTREE) == DB_OK);
            CHECK(create_index(t, "b", INDEX_HASH) == DB_OK);
        }
        int32_t k = (int32_t)(rnd() % 500) - 250;            /* beaucoup de doublons, négatifs */
        snprintf(buf, sizeof buf, "nom_%u", rnd() % 300);
        float f = (float)(rnd() % 10000) / 10.0f;
        insert_row(t, (Value[]){ val_int(k), val_str(buf), val_float(f), val_bool(rnd() & 1) });
    }

    const CompareOp ops[] = { OP_EQ, OP_LT, OP_LE, OP_GT, OP_GE };
    bool hash_ok = true, bt_ok = true;
    for (int32_t k = -260; k <= 260; k += 7) {
        Condition c1 = { "k", OP_EQ, val_int(k) };
        hash_ok &= check_plan(t, c1, PLAN_HASH_INDEX);
        for (size_t o = 0; o < 5; o++) {
            c1.op = ops[o];
            bt_ok &= check_plan(t, c1, PLAN_BTREE_INDEX);
        }
    }
    CHECK(hash_ok); CHECK(bt_ok);

    hash_ok = bt_ok = true;
    for (int i = 0; i < 320; i += 3) {
        snprintf(buf, sizeof buf, "nom_%d", i);
        Condition c2 = { "s", OP_EQ, val_str(buf) };
        hash_ok &= check_plan(t, c2, PLAN_HASH_INDEX);
        for (size_t o = 0; o < 5; o++) { c2.op = ops[o]; bt_ok &= check_plan(t, c2, PLAN_BTREE_INDEX); }
    }
    CHECK(hash_ok); CHECK(bt_ok);

    bt_ok = true;
    for (int i = 0; i < 100; i++) {
        Condition c3 = { "f", ops[i % 5], val_float((float)(rnd() % 10000) / 10.0f) };
        bt_ok &= check_plan(t, c3, PLAN_BTREE_INDEX);
    }
    CHECK(bt_ok);
    CHECK(check_plan(t, (Condition){ "b", OP_EQ, val_bool(true) },  PLAN_HASH_INDEX));
    CHECK(check_plan(t, (Condition){ "b", OP_EQ, val_bool(false) }, PLAN_HASH_INDEX));

    /* Le planificateur choisit le bon index */
    AccessPath used;
    ResultSet rs = select_values_with_plan(t, (Condition){ "k", OP_EQ, val_int(0) }, PLAN_AUTO, &used);
    CHECK(used == PLAN_HASH_INDEX); free_result(&rs);
    rs = select_values_with_plan(t, (Condition){ "k", OP_GT, val_int(0) }, PLAN_AUTO, &used);
    CHECK(used == PLAN_BTREE_INDEX); free_result(&rs);
    rs = select_values_with_plan(t, (Condition){ "b", OP_GT, val_bool(false) }, PLAN_AUTO, &used);
    CHECK(used == PLAN_FULL_SCAN); free_result(&rs);

    /* Le B+ tree renvoie les résultats triés par clé */
    rs = select_values(t, (Condition){ "f", OP_GE, val_float(500.0f) });
    bool sorted = true;
    for (size_t i = 1; i < rs.count; i++)
        sorted &= get_row(t, rs.row_ids[i - 1])[2].as.float_val <= get_row(t, rs.row_ids[i])[2].as.float_val;
    CHECK(sorted && rs.count > 0);
    free_result(&rs);

    free_table(t);
}

static void test_unique_keys_large(void) {
    Column c[] = { {"id", TYPE_INT} };
    Table* t = create_table_struct("T", c, 1);
    create_index(t, "id", INDEX_HASH);
    create_index(t, "id", INDEX_BTREE);
    const int32_t N = 20000;
    for (int32_t i = 0; i < N; i++) insert_row(t, (Value[]){ val_int(i * 3) });
    bool ok = true;
    for (int32_t i = 0; i < N; i += 97) {
        ResultSet h = select_values_with_plan(t, (Condition){ "id", OP_EQ, val_int(i * 3) }, PLAN_HASH_INDEX, NULL);
        ResultSet b = select_values_with_plan(t, (Condition){ "id", OP_EQ, val_int(i * 3) }, PLAN_BTREE_INDEX, NULL);
        ok &= h.count == 1 && b.count == 1 && h.row_ids[0] == (size_t)i && b.row_ids[0] == (size_t)i;
        free_result(&h); free_result(&b);
        ResultSet miss = select_values(t, (Condition){ "id", OP_EQ, val_int(i * 3 + 1) });
        ok &= miss.count == 0; free_result(&miss);
    }
    CHECK(ok);
    ResultSet r = select_values(t, (Condition){ "id", OP_LT, val_int(30) });
    CHECK(r.count == 10); free_result(&r);
    free_table(t);
}

int main(void) {
    printf("Tests - stockage : %s\n", storage_backend_name());
    test_create();
    test_insert_and_types();
    test_index_consistency();
    test_unique_keys_large();
    printf("%d/%d verifications reussies\n", checks - failures, checks);
    return failures ? 1 : 0;
}
