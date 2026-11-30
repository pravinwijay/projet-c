#ifndef VALUE_H
#define VALUE_H

#include <stdlib.h>
#include <string.h>
#include "types.h"

/* Allocations qui terminent le programme en cas de manque de mémoire
 * (évite de propager des erreurs OOM partout dans un projet pédagogique). */
void* xmalloc(size_t size);
void* xcalloc(size_t count, size_t size);
void* xrealloc(void* ptr, size_t size);
char* xstrdup(const char* s);

uint64_t    value_hash(const Value* v);
void        value_print(const Value* v);
const char* type_name(DataType t);

/* Comparaison de deux valeurs de même type : <0, 0 ou >0.
 * "static inline" pour être inlinée dans les boucles de scan. */
static inline int value_compare(const Value* a, const Value* b) {
    switch (a->type) {
        case TYPE_INT:    return (a->as.int_val > b->as.int_val) - (a->as.int_val < b->as.int_val);
        case TYPE_FLOAT:  return (a->as.float_val > b->as.float_val) - (a->as.float_val < b->as.float_val);
        case TYPE_STRING: return strcmp(a->as.string_val, b->as.string_val);
        case TYPE_BOOL:   return (int)a->as.bool_val - (int)b->as.bool_val;
    }
    return 0;
}

static inline bool value_matches(const Value* v, CompareOp op, const Value* target) {
    int c = value_compare(v, target);
    switch (op) {
        case OP_EQ: return c == 0;
        case OP_LT: return c < 0;
        case OP_LE: return c <= 0;
        case OP_GT: return c > 0;
        case OP_GE: return c >= 0;
    }
    return false;
}

/* Ajout en O(1) amorti (doublement de capacité). */
static inline void resultset_push(ResultSet* rs, size_t row_id) {
    if (rs->count == rs->capacity) {
        size_t new_cap = rs->capacity ? rs->capacity * 2 : 16;
        rs->row_ids = (size_t*)xrealloc(rs->row_ids, new_cap * sizeof(size_t));
        rs->capacity = new_cap;
    }
    rs->row_ids[rs->count++] = row_id;
}

#endif
