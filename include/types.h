#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define MAX_INDEXES 8

typedef enum {
    TYPE_INT,
    TYPE_FLOAT,
    TYPE_STRING,
    TYPE_BOOL
} DataType;

typedef struct {
    DataType type;
    union {
        int32_t int_val;
        float   float_val;
        char*   string_val;
        bool    bool_val;
    } as;
} Value;

typedef struct {
    char     name[64];
    DataType type;
} Column;

typedef struct {
    Column* columns;
    size_t  column_count;
} Schema;

/* Résultat d'un SELECT : tableau d'identifiants de lignes (row_id) */
typedef struct {
    size_t* row_ids;
    size_t  count;
    size_t  capacity;
} ResultSet;

/* Deux types d'index supportés */
typedef enum {
    INDEX_HASH,   /* Table de hachage : égalité en O(1) moyen            */
    INDEX_BTREE   /* Arbre B+ : égalité O(log N) et intervalles O(log N) */
} IndexType;

typedef struct TableIndex {
    IndexType type;
    int       column_index;
    void*     ptr;           /* pointe vers HashIndex* ou BTreeIndex* */
} TableIndex;

typedef struct {
    char       name[64];
    Schema     schema;
    void*      storage;      /* RowNode* (naïf) ou Value* (optimisé)  */
    size_t     row_count;
    size_t     capacity;     /* utilisé par le tableau dynamique      */
    TableIndex indexes[MAX_INDEXES];
    size_t     index_count;
} Table;

/* Constructeurs pratiques pour créer une Value facilement */
static inline Value val_int(int32_t v)     { Value x; x.type = TYPE_INT;    x.as.int_val = v;          return x; }
static inline Value val_float(float v)     { Value x; x.type = TYPE_FLOAT;  x.as.float_val = v;        return x; }
static inline Value val_bool(bool v)       { Value x; x.type = TYPE_BOOL;   x.as.bool_val = v;         return x; }
static inline Value val_str(const char* s) { Value x; x.type = TYPE_STRING; x.as.string_val = (char*)s; return x; }

/* Compare deux valeurs de même type : renvoie < 0, 0 ou > 0 */
static inline int value_cmp(Value a, Value b) {
    switch (a.type) {
        case TYPE_INT:    return (a.as.int_val > b.as.int_val) - (a.as.int_val < b.as.int_val);
        case TYPE_FLOAT:  return (a.as.float_val > b.as.float_val) - (a.as.float_val < b.as.float_val);
        case TYPE_STRING: return strcmp(a.as.string_val, b.as.string_val);
        case TYPE_BOOL:   return (int)a.as.bool_val - (int)b.as.bool_val;
    }
    return 0;
}

static inline bool compare_values(Value a, Value b) {
    return (a.type == b.type) && (value_cmp(a, b) == 0);
}

#endif
