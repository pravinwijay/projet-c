/*
 * Couche "moteur" : schéma, vérification des types, maintien des index
 * et choix du chemin d'accès (mini-planificateur) pour les SELECT.
 * Indépendante du moteur de stockage choisi (naïf ou optimisé).
 */
#include <stdio.h>
#include "db.h"
#include "value.h"

/* ------------------------------------------------------------------ */
/* Tables                                                             */
/* ------------------------------------------------------------------ */
Table* create_table_struct(const char* name, const Column* columns, size_t column_count) {
    if (!name || !columns || column_count == 0) return NULL;

    /* Refuse les noms de colonnes en double : O(C²), C petit. */
    for (size_t i = 0; i < column_count; i++)
        for (size_t j = i + 1; j < column_count; j++)
            if (strcmp(columns[i].name, columns[j].name) == 0) return NULL;

    Table* t = (Table*)xcalloc(1, sizeof *t);
    strncpy(t->name, name, NAME_MAX_LEN - 1);
    t->schema.column_count = column_count;
    t->schema.columns = (Column*)xmalloc(sizeof(Column) * column_count);
    memcpy(t->schema.columns, columns, sizeof(Column) * column_count);
    t->storage = storage_create(column_count);
    return t;
}

static void destroy_index(TableIndex* idx) {
    if (idx->kind == INDEX_HASH) hash_index_destroy((HashIndex*)idx->impl);
    else                         btree_destroy((BTree*)idx->impl);
}

void free_table(Table* t) {
    if (!t) return;
    for (size_t i = 0; i < t->index_count; i++) destroy_index(&t->indexes[i]);
    storage_destroy(t->storage);
    free(t->schema.columns);
    free(t);
}

int find_column(const Table* t, const char* name) {
    for (size_t i = 0; i < t->schema.column_count; i++)
        if (strcmp(t->schema.columns[i].name, name) == 0) return (int)i;
    return -1;
}

static void index_add(TableIndex* idx, const Value* row, size_t row_id) {
    const Value* key = &row[idx->column];
    if (idx->kind == INDEX_HASH) hash_index_insert((HashIndex*)idx->impl, key, row_id);
    else                         btree_insert((BTree*)idx->impl, key, row_id);
}

/* ------------------------------------------------------------------ */
/* Insertion : O(1) amorti (stockage opt.) + coût de chaque index      */
/* ------------------------------------------------------------------ */
DbStatus insert_row(Table* t, const Value* values) {
    if (!t || !values) return DB_ERR_ARG;
    for (size_t i = 0; i < t->schema.column_count; i++) {
        if (values[i].type != t->schema.columns[i].type) return DB_ERR_TYPE;
        if (values[i].type == TYPE_STRING && values[i].as.string_val == NULL) return DB_ERR_ARG;
    }

    const Value* stored = storage_append(t->storage, values);
    size_t row_id = t->row_count++;

    /* Les index sont maintenus à chaque insertion (la v1 devenait périmée). */
    for (size_t i = 0; i < t->index_count; i++)
        index_add(&t->indexes[i], stored, row_id);
    return DB_OK;
}

/* ------------------------------------------------------------------ */
/* Index                                                              */
/* ------------------------------------------------------------------ */
static void build_visitor(size_t row_id, const Value* row, void* ctx) {
    index_add((TableIndex*)ctx, row, row_id);
}

DbStatus create_index(Table* t, const char* column, IndexKind kind) {
    if (!t || !column) return DB_ERR_ARG;
    int col = find_column(t, column);
    if (col < 0) return DB_ERR_COLUMN;
    for (size_t i = 0; i < t->index_count; i++)
        if (t->indexes[i].column == (size_t)col && t->indexes[i].kind == kind) return DB_ERR_EXISTS;
    if (t->index_count == MAX_INDEXES) return DB_ERR_FULL;

    TableIndex* idx = &t->indexes[t->index_count];
    idx->kind   = kind;
    idx->column = (size_t)col;
    idx->impl   = (kind == INDEX_HASH) ? (void*)hash_index_create() : (void*)btree_create();

    /* Construction sur les lignes existantes : O(N) hachage, O(N log N) B+ tree. */
    storage_foreach(t->storage, build_visitor, idx);
    t->index_count++;
    return DB_OK;
}

static const TableIndex* find_index(const Table* t, size_t col, IndexKind kind) {
    for (size_t i = 0; i < t->index_count; i++)
        if (t->indexes[i].column == col && t->indexes[i].kind == kind) return &t->indexes[i];
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Sélection                                                          */
/* ------------------------------------------------------------------ */
ResultSet select_values_with_plan(const Table* t, Condition cond,
                                  AccessPath requested, AccessPath* used) {
    ResultSet rs = {0};
    if (used) *used = PLAN_FULL_SCAN;
    if (!t || !cond.column) { rs.status = DB_ERR_ARG; return rs; }

    int col = find_column(t, cond.column);       /* résolu une seule fois par requête */
    if (col < 0) { rs.status = DB_ERR_COLUMN; return rs; }
    if (cond.value.type != t->schema.columns[col].type) { rs.status = DB_ERR_TYPE; return rs; }

    const TableIndex* hash  = find_index(t, (size_t)col, INDEX_HASH);
    const TableIndex* btree = find_index(t, (size_t)col, INDEX_BTREE);

    /* Mini-planificateur : choisit le chemin d'accès le moins coûteux. */
    AccessPath plan = requested;
    if (plan == PLAN_AUTO) {
        if (cond.op == OP_EQ && hash) plan = PLAN_HASH_INDEX;   /* O(1)          */
        else if (btree)               plan = PLAN_BTREE_INDEX;  /* O(log N + k)  */
        else                          plan = PLAN_FULL_SCAN;    /* O(N)          */
    } else if ((plan == PLAN_HASH_INDEX && (!hash || cond.op != OP_EQ)) ||
               (plan == PLAN_BTREE_INDEX && !btree)) {
        rs.status = DB_ERR_ARG;                                 /* plan impossible */
        return rs;
    }

    switch (plan) {
        case PLAN_HASH_INDEX:
            hash_index_lookup((const HashIndex*)hash->impl, &cond.value, &rs);
            break;
        case PLAN_BTREE_INDEX:
            btree_search((const BTree*)btree->impl, cond.op, &cond.value, &rs);
            break;
        case PLAN_FULL_SCAN:
        case PLAN_AUTO:
            plan = PLAN_FULL_SCAN;
            storage_scan(t->storage, (size_t)col, cond.op, &cond.value, &rs);
            break;
    }
    if (used) *used = plan;
    rs.status = DB_OK;
    return rs;
}

ResultSet select_values(const Table* t, Condition cond) {
    return select_values_with_plan(t, cond, PLAN_AUTO, NULL);
}

const Value* get_row(const Table* t, size_t row_id) {
    return storage_get(t->storage, row_id);
}

void free_result(ResultSet* rs) {
    free(rs->row_ids);
    rs->row_ids = NULL;
    rs->count = rs->capacity = 0;
}

/* ------------------------------------------------------------------ */
/* Affichage                                                          */
/* ------------------------------------------------------------------ */
void print_row(const Table* t, const Value* row) {
    printf("[ ");
    for (size_t i = 0; i < t->schema.column_count; i++) {
        printf("%s=", t->schema.columns[i].name);
        value_print(&row[i]);
        printf(i + 1 < t->schema.column_count ? ", " : " ");
    }
    printf("]\n");
}

void print_results(const Table* t, const ResultSet* rs) {
    if (rs->status != DB_OK) { printf("Erreur : %s\n", db_status_str(rs->status)); return; }
    for (size_t i = 0; i < rs->count; i++) {
        printf("  #%zu ", rs->row_ids[i]);
        print_row(t, get_row(t, rs->row_ids[i]));
    }
    printf("  (%zu ligne%s)\n", rs->count, rs->count > 1 ? "s" : "");
}

const char* access_path_name(AccessPath p) {
    switch (p) {
        case PLAN_AUTO:        return "AUTO";
        case PLAN_FULL_SCAN:   return "FULL SCAN O(N)";
        case PLAN_HASH_INDEX:  return "HASH INDEX O(1)";
        case PLAN_BTREE_INDEX: return "B+TREE INDEX O(log N + k)";
    }
    return "?";
}

const char* db_status_str(DbStatus s) {
    switch (s) {
        case DB_OK:         return "OK";
        case DB_ERR_ARG:    return "argument invalide";
        case DB_ERR_TYPE:   return "type incompatible avec le schema";
        case DB_ERR_COLUMN: return "colonne inconnue";
        case DB_ERR_FULL:   return "nombre maximal d'index atteint";
        case DB_ERR_EXISTS: return "index deja existant";
    }
    return "?";
}
