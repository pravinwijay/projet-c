/*
 * Implémentation SOUS-OPTIMALE (naïve) : Liste simplement chaînée.
 * - Insertion à la fin sans pointeur de queue -> O(N) par insertion (O(N²) pour N lignes).
 * - Deux malloc par ligne -> mémoire dispersée, nombreux défauts de cache CPU lors d'un scan.
 * - Accès à une ligne par son numéro get_row(id) -> O(N).
 */
#include <stdlib.h>
#include <string.h>
#include "table.h"
#include "index.h"

typedef struct RowNode {
    Value*          values;
    struct RowNode* next;
} RowNode;

static char* dup_str(const char* s) {
    size_t len = strlen(s) + 1;
    char* copy = malloc(len);
    memcpy(copy, s, len);
    return copy;
}

const char* storage_name(void) {
    return "naive (liste chainee)";
}

const Value* storage_insert(Table* table, const Value* values) {
    size_t ncols = table->schema.column_count;

    RowNode* new_node = malloc(sizeof(RowNode));
    new_node->values  = malloc(sizeof(Value) * ncols);
    new_node->next    = NULL;

    for (size_t i = 0; i < ncols; i++) {
        new_node->values[i] = values[i];
        if (values[i].type == TYPE_STRING) {
            new_node->values[i].as.string_val = dup_str(values[i].as.string_val);
        }
    }

    /* Parcours naïf en O(N) jusqu'à la fin de la liste */
    if (table->storage == NULL) {
        table->storage = new_node;
    } else {
        RowNode* cur = (RowNode*)table->storage;
        while (cur->next != NULL) {
            cur = cur->next;
        }
        cur->next = new_node;
    }
    return new_node->values;
}

const Value* get_row(const Table* table, size_t row_id) {
    if (row_id >= table->row_count) return NULL;
    const RowNode* cur = (const RowNode*)table->storage;
    for (size_t i = 0; i < row_id; i++) {
        cur = cur->next;
    }
    return cur->values;
}

void storage_scan(const Table* table, size_t col_idx, Value min_val, Value max_val, ResultSet* rs) {
    size_t id = 0;
    const RowNode* cur = (const RowNode*)table->storage;
    while (cur != NULL) {
        Value v = cur->values[col_idx];
        if (value_cmp(v, min_val) >= 0 && value_cmp(v, max_val) <= 0) {
            resultset_add(rs, id);
        }
        cur = cur->next; /* Saut de pointeur coûteux pour le cache CPU */
        id++;
    }
}

void storage_fill_index(const Table* table, TableIndex* index) {
    size_t id = 0;
    const RowNode* cur = (const RowNode*)table->storage;
    while (cur != NULL) {
        index_insert_entry(index, cur->values[index->column_index], id);
        cur = cur->next;
        id++;
    }
}

void storage_free(Table* table) {
    RowNode* cur = (RowNode*)table->storage;
    while (cur != NULL) {
        RowNode* next = cur->next;
        for (size_t i = 0; i < table->schema.column_count; i++) {
            if (table->schema.columns[i].type == TYPE_STRING) {
                free(cur->values[i].as.string_val);
            }
        }
        free(cur->values);
        free(cur);
        cur = next;
    }
}
