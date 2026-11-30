/*
 * Stockage OPTIMISÉ : tableau dynamique contigu, rangé ligne par ligne.
 *
 *   data = [ r0c0 r0c1 r0c2 | r1c0 r1c1 r1c2 | ... ]
 *   cellule (row, col) = data[row * column_count + col]
 *
 *  - Insertion O(1) amortie : capacité doublée quand le tableau est plein
 *    (N insertions -> au plus 2N copies au total).
 *  - 1 seule zone mémoire pour toutes les lignes : pas de malloc par ligne.
 *  - Accès direct get(row_id) en O(1).
 *  - Scan O(N) avec un pas mémoire constant : le préchargeur matériel
 *    anticipe les accès, très peu de défauts de cache.
 *
 * Les Value restent de 16 octets ; seules les chaînes sont allouées
 * à part (leur pointeur reste stable même si `data` est réalloué, ce qui
 * permet aux index de référencer ces chaînes sans copie).
 */
#include "storage.h"
#include "value.h"

#define INITIAL_CAPACITY 64

struct Storage {
    Value* data;
    size_t column_count;
    size_t row_count;
    size_t capacity;      /* en nombre de lignes */
};

const char* storage_backend_name(void) { return "optimise (tableau dynamique)"; }

Storage* storage_create(size_t column_count) {
    Storage* s = (Storage*)xcalloc(1, sizeof *s);
    s->column_count = column_count;
    return s;
}

const Value* storage_append(Storage* s, const Value* values) {
    if (s->row_count == s->capacity) {
        size_t new_cap = s->capacity ? s->capacity * 2 : INITIAL_CAPACITY;
        s->data = (Value*)xrealloc(s->data, new_cap * s->column_count * sizeof(Value));
        s->capacity = new_cap;
    }
    Value* dst = s->data + s->row_count * s->column_count;
    for (size_t i = 0; i < s->column_count; i++) {
        dst[i] = values[i];
        if (values[i].type == TYPE_STRING)
            dst[i].as.string_val = xstrdup(values[i].as.string_val);
    }
    s->row_count++;
    return dst;
}

const Value* storage_get(const Storage* s, size_t row_id) {
    if (row_id >= s->row_count) return NULL;
    return s->data + row_id * s->column_count;              /* O(1) */
}

void storage_foreach(const Storage* s, RowVisitor visit, void* ctx) {
    const Value* row = s->data;
    for (size_t id = 0; id < s->row_count; id++, row += s->column_count)
        visit(id, row, ctx);
}

/*
 * Boucle de scan spécialisée : le type de colonne et l'opérateur sont
 * testés UNE fois avant la boucle (et non à chaque ligne comme dans
 * value_matches) -> boucle serrée sans branchement de type, que le
 * compilateur peut dérouler. Chaque instanciation compare directement
 * des int32 ou des float.
 */
#define SCAN_LOOP(FIELD, OPER)                                              \
    for (size_t id = 0; id < n; id++, cell += stride)                       \
        if (cell->as.FIELD OPER t) resultset_push(out, id);

#define SCAN_ALL_OPS(FIELD)                                                 \
    switch (op) {                                                           \
        case OP_EQ: SCAN_LOOP(FIELD, ==) break;                             \
        case OP_LT: SCAN_LOOP(FIELD, <)  break;                             \
        case OP_LE: SCAN_LOOP(FIELD, <=) break;                             \
        case OP_GT: SCAN_LOOP(FIELD, >)  break;                             \
        case OP_GE: SCAN_LOOP(FIELD, >=) break;                             \
    }

void storage_scan(const Storage* s, size_t column, CompareOp op,
                  const Value* target, ResultSet* out) {
    const size_t stride = s->column_count;
    const size_t n = s->row_count;
    const Value* cell = s->data + column;

    switch (target->type) {
        case TYPE_INT:   { const int32_t t = target->as.int_val;   SCAN_ALL_OPS(int_val)   return; }
        case TYPE_FLOAT: { const float   t = target->as.float_val; SCAN_ALL_OPS(float_val) return; }
        case TYPE_STRING:
        case TYPE_BOOL:
            break;
    }
    /* Cas général (chaînes, booléens) */
    for (size_t id = 0; id < n; id++, cell += stride) {
        if (value_matches(cell, op, target))
            resultset_push(out, id);
    }
}

void storage_destroy(Storage* s) {
    if (!s) return;
    size_t total = s->row_count * s->column_count;
    for (size_t i = 0; i < total; i++)
        if (s->data[i].type == TYPE_STRING) free(s->data[i].as.string_val);
    free(s->data);
    free(s);
}
