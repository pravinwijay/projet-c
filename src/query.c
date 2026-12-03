#include <stdio.h>
#include <stdlib.h>
#include "query.h"
#include "table.h"
#include "index.h"

ResultSet select_values(const Table* table, const char* column_name, Value target) {
    ResultSet rs = { NULL, 0, 0 };
    if (!table || !column_name) return rs;

    /* 1. Résoudre le nom de colonne UNE SEULE FOIS avant la recherche */
    int col_idx = find_column(table, column_name);
    if (col_idx < 0) return rs;
    if (table->schema.columns[col_idx].type != target.type) return rs;

    /* 2. Vérifier si un index existe sur cette colonne -> O(1) en moyenne */
    for (size_t i = 0; i < table->index_count; i++) {
        if (table->indexes[i]->column_index == col_idx) {
            hash_index_lookup(table->indexes[i], target, &rs);
            return rs;
        }
    }

    /* 3. Sinon, parcours complet de la table (Full Table Scan) -> O(N) */
    storage_scan(table, (size_t)col_idx, target, &rs);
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
