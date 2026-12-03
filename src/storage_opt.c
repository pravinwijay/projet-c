/*
 * Implémentation OPTIMISÉE : Tableau dynamique contigu.
 * - Capacité doublée quand le tableau est plein -> insertion en O(1) amorti.
 * - Toutes les lignes sont côte à côte dans un seul bloc mémoire -> excellente
 *   localité pour le cache CPU lors d'un Full Scan.
 * - Accès direct get_row(id) en O(1) par simple calcul d'indice.
 */
#include <stdlib.h>
#include <string.h>
#include "table.h"
#include "index.h"

#define INITIAL_CAPACITY 64

static char* dup_str(const char* s) {
    size_t len = strlen(s) + 1;
    char* copy = malloc(len);
    memcpy(copy, s, len);
    return copy;
}

const char* storage_name(void) {
    return "optimise (tableau dynamique)";
}

const Value* storage_insert(Table* table, const Value* values) {
    size_t ncols = table->schema.column_count;

    /* Si le tableau est plein, on double sa capacité -> O(1) amorti */
    if (table->row_count == table->capacity) {
        size_t new_cap = (table->capacity == 0) ? INITIAL_CAPACITY : table->capacity * 2;
        table->storage = realloc(table->storage, new_cap * ncols * sizeof(Value));
        table->capacity = new_cap;
    }

    Value* data = (Value*)table->storage;
    Value* dst  = &data[table->row_count * ncols];

    for (size_t i = 0; i < ncols; i++) {
        dst[i] = values[i];
        if (values[i].type == TYPE_STRING) {
            dst[i].as.string_val = dup_str(values[i].as.string_val);
        }
    }
    return dst;
}

const Value* get_row(const Table* table, size_t row_id) {
    if (row_id >= table->row_count) return NULL;
    const Value* data = (const Value*)table->storage;
    return &data[row_id * table->schema.column_count]; /* O(1) */
}

void storage_scan(const Table* table, size_t col_idx, Value min_val, Value max_val, ResultSet* rs) {
    size_t ncols = table->schema.column_count;
    const Value* data = (const Value*)table->storage;

    /* Lecture contiguë en mémoire : très rapide grâce au cache CPU */
    for (size_t id = 0; id < table->row_count; id++) {
        Value v = data[id * ncols + col_idx];
        if (value_cmp(v, min_val) >= 0 && value_cmp(v, max_val) <= 0) {
            resultset_add(rs, id);
        }
    }
}

void storage_fill_index(const Table* table, TableIndex* index) {
    size_t ncols = table->schema.column_count;
    const Value* data = (const Value*)table->storage;
    for (size_t id = 0; id < table->row_count; id++) {
        index_insert_entry(index, data[id * ncols + index->column_index], id);
    }
}

void storage_free(Table* table) {
    Value* data = (Value*)table->storage;
    if (!data) return;

    size_t total = table->row_count * table->schema.column_count;
    for (size_t i = 0; i < total; i++) {
        if (data[i].type == TYPE_STRING) {
            free(data[i].as.string_val);
        }
    }
    free(data);
}
