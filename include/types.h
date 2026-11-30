#ifndef TYPES_H
#define TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define NAME_MAX_LEN 64

/* ------------------------------------------------------------------ */
/* Types de données supportés                                         */
/* ------------------------------------------------------------------ */
typedef enum {
    TYPE_INT,
    TYPE_FLOAT,
    TYPE_STRING,
    TYPE_BOOL
} DataType;

/* Valeur typée (tagged union) : 16 octets sur une machine 64 bits. */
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
    char     name[NAME_MAX_LEN];
    DataType type;
} Column;

typedef struct {
    Column* columns;
    size_t  column_count;
} Schema;

/* ------------------------------------------------------------------ */
/* Requêtes                                                           */
/* ------------------------------------------------------------------ */
typedef enum {
    OP_EQ,  /* =  */
    OP_LT,  /* <  */
    OP_LE,  /* <= */
    OP_GT,  /* >  */
    OP_GE   /* >= */
} CompareOp;

typedef enum {
    DB_OK = 0,
    DB_ERR_ARG,      /* argument invalide (NULL, plan impossible, ...) */
    DB_ERR_TYPE,     /* type de valeur différent du schéma             */
    DB_ERR_COLUMN,   /* colonne inconnue                               */
    DB_ERR_FULL,     /* trop d'index sur la table                      */
    DB_ERR_EXISTS    /* index déjà existant                            */
} DbStatus;

/* Résultat d'un SELECT : liste d'identifiants de lignes (row_id).
 * La recherche est séparée de l'affichage (print_results). */
typedef struct {
    size_t*  row_ids;
    size_t   count;
    size_t   capacity;
    DbStatus status;
} ResultSet;

/* ------------------------------------------------------------------ */
/* Constructeurs pratiques                                            */
/* ------------------------------------------------------------------ */
static inline Value val_int(int32_t v)   { Value x; x.type = TYPE_INT;    x.as.int_val = v;    return x; }
static inline Value val_float(float v)   { Value x; x.type = TYPE_FLOAT;  x.as.float_val = v;  return x; }
static inline Value val_bool(bool v)     { Value x; x.type = TYPE_BOOL;   x.as.bool_val = v;   return x; }
static inline Value val_str(const char* s) {
    Value x; x.type = TYPE_STRING; x.as.string_val = (char*)s; return x;
}

#endif
