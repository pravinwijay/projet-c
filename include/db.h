#ifndef DB_H
#define DB_H

#include "types.h"
#include "index.h"
#include "storage.h"

#define MAX_INDEXES 8

typedef struct {
    IndexKind kind;
    size_t    column;
    void*     impl;     /* HashIndex* ou BTree* */
} TableIndex;

typedef struct {
    char       name[NAME_MAX_LEN];
    Schema     schema;
    Storage*   storage;
    size_t     row_count;
    TableIndex indexes[MAX_INDEXES];
    size_t     index_count;
} Table;

typedef struct {
    const char* column;
    CompareOp   op;
    Value       value;
} Condition;

/* Chemin d'accès choisi par le "planificateur" de select_values. */
typedef enum {
    PLAN_AUTO,         /* laisser le moteur choisir           */
    PLAN_FULL_SCAN,    /* parcours complet O(N)               */
    PLAN_HASH_INDEX,   /* index de hachage O(1) (égalité)     */
    PLAN_BTREE_INDEX   /* B+ tree O(log N + k)                */
} AccessPath;

/* ---------------- API publique ---------------- */
Table*    create_table_struct(const char* name, const Column* columns, size_t column_count);
void      free_table(Table* table);

DbStatus  insert_row(Table* table, const Value* values);
DbStatus  create_index(Table* table, const char* column, IndexKind kind);

ResultSet select_values(const Table* table, Condition cond);
ResultSet select_values_with_plan(const Table* table, Condition cond,
                                  AccessPath requested, AccessPath* used);

const Value* get_row(const Table* table, size_t row_id);
int          find_column(const Table* table, const char* name);

void      print_row(const Table* table, const Value* row);
void      print_results(const Table* table, const ResultSet* rs);
void      free_result(ResultSet* rs);

const char* access_path_name(AccessPath p);
const char* db_status_str(DbStatus s);

#endif
