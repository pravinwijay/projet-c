#ifndef TABLE_H
#define TABLE_H

#include "types.h"

/* Fonctions communes de gestion de table */
Table* create_table_struct(const char* name, const Column* columns, size_t column_count);
bool   insert_row(Table* table, const Value* values);
void   free_table(Table* table);
int    find_column(const Table* table, const char* column_name);

/* Fonctions fournies par le moteur de stockage (storage_naive.c OU storage_opt.c) */
const Value* storage_insert(Table* table, const Value* values);
const Value* get_row(const Table* table, size_t row_id);
void         storage_scan(const Table* table, size_t col_idx, Value min_val, Value max_val, ResultSet* rs);
void         storage_fill_index(const Table* table, TableIndex* index);
void         storage_free(Table* table);
const char*  storage_name(void);

/* Utilitaire pour ajouter un row_id dans un ResultSet */
void resultset_add(ResultSet* rs, size_t row_id);

#endif
