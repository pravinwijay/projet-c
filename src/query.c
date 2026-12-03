#include <stdio.h>
#include <stdlib.h>
#include "query.h"
#include "table.h"
#include "index.h"

static const TableIndex* find_index(const Table* table, int col_idx, IndexType type) {
    for (size_t i = 0; i < table->index_count; i++) {
        if (table->indexes[i].column_index == col_idx && table->indexes[i].type == type) {
            return &table->indexes[i];
        }
    }
    return NULL;
}

ResultSet select_values(const Table* table, const char* column_name, Value target) {
    ResultSet rs = { NULL, 0, 0 };
    if (!table || !column_name) return rs;

    /* 1. Résoudre le nom de colonne UNE SEULE FOIS avant la recherche */
    int col_idx = find_column(table, column_name);
    if (col_idx < 0 || table->schema.columns[col_idx].type != target.type) return rs;

    /* 2. Priorité 1 : Index de hachage -> O(1) en moyenne */
    const TableIndex* hash_idx = find_index(table, col_idx, INDEX_HASH);
    if (hash_idx != NULL) {
        hash_index_lookup((const HashIndex*)hash_idx->ptr, target, &rs);
        return rs;
    }

    /* 3. Priorité 2 : Index B+ Tree -> O(log N) */
    const TableIndex* btree_idx = find_index(table, col_idx, INDEX_BTREE);
    if (btree_idx != NULL) {
        btree_range_lookup((const BTreeIndex*)btree_idx->ptr, target, target, &rs);
        return rs;
    }

    /* 4. Sinon : Parcours complet (Full Table Scan) -> O(N) */
    storage_scan(table, (size_t)col_idx, target, target, &rs);
    return rs;
}

ResultSet select_range(const Table* table, const char* column_name, Value min_val, Value max_val) {
    ResultSet rs = { NULL, 0, 0 };
    if (!table || !column_name) return rs;

    int col_idx = find_column(table, column_name);
    if (col_idx < 0) return rs;
    DataType col_type = table->schema.columns[col_idx].type;
    if (min_val.type != col_type || max_val.type != col_type) return rs;

    /* 1. Un index Hash ne peut pas faire d'intervalle, mais un B+ Tree le fait en O(log N + k) ! */
    const TableIndex* btree_idx = find_index(table, col_idx, INDEX_BTREE);
    if (btree_idx != NULL) {
        btree_range_lookup((const BTreeIndex*)btree_idx->ptr, min_val, max_val, &rs);
        return rs;
    }

    /* 2. Sinon : Parcours complet (Full Table Scan) -> O(N) */
    storage_scan(table, (size_t)col_idx, min_val, max_val, &rs);
    return rs;
}

void print_results(const Table* table, ResultSet rs) {
    for (size_t i = 0; i < rs.count; i++) {
        const Value* row = get_row(table, rs.row_ids[i]);
        printf("  -> Ligne #%zu : [ ", rs.row_ids[i]);
        for (size_t c = 0; c < table->schema.column_count; c++) {
            Value v = row[c];
            if (v.type == TYPE_INT)         printf("%d ", v.as.int_val);
            else if (v.type == TYPE_FLOAT)  printf("%.2f ", (double)v.as.float_val);
            else if (v.type == TYPE_STRING) printf("'%s' ", v.as.string_val);
            else if (v.type == TYPE_BOOL)   printf("%s ", v.as.bool_val ? "true" : "false");
        }
        printf("]\n");
    }
    printf("  (%zu résultat%s)\n", rs.count, rs.count > 1 ? "s" : "");
}

void free_result(ResultSet* rs) {
    free(rs->row_ids);
    rs->row_ids = NULL;
    rs->count = 0;
    rs->capacity = 0;
}
