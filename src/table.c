#include <stdlib.h>
#include <string.h>
#include "table.h"
#include "index.h"

Table* create_table_struct(const char* name, const Column* columns, size_t column_count) {
    if (!name || !columns || column_count == 0) return NULL;

    Table* table = calloc(1, sizeof(Table));
    if (!table) return NULL;

    strncpy(table->name, name, sizeof(table->name) - 1);
    table->schema.column_count = column_count;
    table->schema.columns = malloc(sizeof(Column) * column_count);
    for (size_t i = 0; i < column_count; i++) {
        table->schema.columns[i] = columns[i];
    }
    return table;
}

int find_column(const Table* table, const char* column_name) {
    for (size_t i = 0; i < table->schema.column_count; i++) {
        if (strcmp(table->schema.columns[i].name, column_name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

bool insert_row(Table* table, const Value* values) {
    if (!table || !values) return false;

    /* 1. Vérification que chaque valeur respecte le type de sa colonne */
    for (size_t i = 0; i < table->schema.column_count; i++) {
        if (values[i].type != table->schema.columns[i].type) {
            return false;
        }
    }

    /* 2. Ajout dans le moteur de stockage (liste chaînée ou tableau dynamique) */
    const Value* stored_row = storage_insert(table, values);
    size_t row_id = table->row_count++;

    /* 3. Mise à jour automatique de tous les index existants (Hash et B+ Tree) */
    for (size_t i = 0; i < table->index_count; i++) {
        TableIndex* idx = &table->indexes[i];
        index_insert_entry(idx, stored_row[idx->column_index], row_id);
    }
    return true;
}

void resultset_add(ResultSet* rs, size_t row_id) {
    if (rs->count == rs->capacity) {
        size_t new_cap = (rs->capacity == 0) ? 16 : rs->capacity * 2;
        rs->row_ids = realloc(rs->row_ids, new_cap * sizeof(size_t));
        rs->capacity = new_cap;
    }
    rs->row_ids[rs->count++] = row_id;
}

void free_table(Table* table) {
    if (!table) return;
    for (size_t i = 0; i < table->index_count; i++) {
        free_table_index(&table->indexes[i]);
    }
    storage_free(table);
    free(table->schema.columns);
    free(table);
}
