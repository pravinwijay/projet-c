/*
 * Stockage NAÏF (volontairement sous-optimal) : liste simplement chaînée.
 *
 *  - Pas de pointeur de queue  -> insertion en fin de liste en O(N),
 *                                  donc N insertions en O(N²).
 *  - 2 allocations par ligne    -> nœud + tableau de valeurs, dispersés
 *                                  dans le tas (mauvaise localité cache).
 *  - Pas d'accès direct         -> get(row_id) en O(N).
 *  - Scan : O(N) mais chaque ligne coûte 2 déréférencements de pointeur
 *    ("pointer chasing"), défavorable au préchargement du processeur.
 */
#include "storage.h"
#include "value.h"

typedef struct RowNode {
    Value*          values;
    struct RowNode* next;
} RowNode;

struct Storage {
    RowNode* head;
    size_t   column_count;
    size_t   row_count;
};

const char* storage_backend_name(void) { return "naive (liste chainee)"; }

Storage* storage_create(size_t column_count) {
    Storage* s = (Storage*)xcalloc(1, sizeof *s);
    s->column_count = column_count;
    return s;
}

const Value* storage_append(Storage* s, const Value* values) {
    RowNode* node = (RowNode*)xmalloc(sizeof *node);
    node->values  = (Value*)xmalloc(sizeof(Value) * s->column_count);
    node->next    = NULL;

    for (size_t i = 0; i < s->column_count; i++) {
        node->values[i] = values[i];
        if (values[i].type == TYPE_STRING)
            node->values[i].as.string_val = xstrdup(values[i].as.string_val);
    }

    /* Parcours en O(N) jusqu'au dernier nœud (aucun pointeur de queue). */
    if (s->head == NULL) {
        s->head = node;
    } else {
        RowNode* cur = s->head;
        while (cur->next != NULL) cur = cur->next;
        cur->next = node;
    }
    s->row_count++;
    return node->values;
}

const Value* storage_get(const Storage* s, size_t row_id) {
    if (row_id >= s->row_count) return NULL;
    const RowNode* cur = s->head;
    for (size_t i = 0; i < row_id; i++) cur = cur->next;   /* O(N) */
    return cur->values;
}

void storage_foreach(const Storage* s, RowVisitor visit, void* ctx) {
    size_t id = 0;
    for (const RowNode* cur = s->head; cur; cur = cur->next)
        visit(id++, cur->values, ctx);
}

void storage_scan(const Storage* s, size_t column, CompareOp op,
                  const Value* target, ResultSet* out) {
    size_t id = 0;
    for (const RowNode* cur = s->head; cur; cur = cur->next, id++) {
        if (value_matches(&cur->values[column], op, target))
            resultset_push(out, id);
    }
}

void storage_destroy(Storage* s) {
    if (!s) return;
    RowNode* cur = s->head;
    while (cur) {
        RowNode* next = cur->next;
        for (size_t i = 0; i < s->column_count; i++)
            if (cur->values[i].type == TYPE_STRING) free(cur->values[i].as.string_val);
        free(cur->values);
        free(cur);
        cur = next;
    }
    free(s);
}
