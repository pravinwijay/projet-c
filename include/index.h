#ifndef INDEX_H
#define INDEX_H

#include "types.h"

/*
 * Les index stockent des couples (clé, row_id).
 * Les clés de type chaîne pointent vers la chaîne possédée par le stockage
 * (pas de copie) : elle reste valide tant que la table existe.
 */

typedef enum {
    INDEX_HASH,   /* égalité en O(1) moyen              */
    INDEX_BTREE   /* égalité et intervalles en O(log N) */
} IndexKind;

/* ---------------- Index de hachage (chaînage, redimensionnement) ---------------- */
typedef struct HashIndex HashIndex;

HashIndex* hash_index_create(void);
void       hash_index_insert(HashIndex* h, const Value* key, size_t row_id);
void       hash_index_lookup(const HashIndex* h, const Value* key, ResultSet* out);
size_t     hash_index_bucket_count(const HashIndex* h);
void       hash_index_destroy(HashIndex* h);

/* ---------------- Index B+ tree ---------------- */
typedef struct BTree BTree;

BTree*     btree_create(void);
void       btree_insert(BTree* t, const Value* key, size_t row_id);
/* Résultats triés par clé croissante. */
void       btree_search(const BTree* t, CompareOp op, const Value* key, ResultSet* out);
size_t     btree_height(const BTree* t);
void       btree_destroy(BTree* t);

#endif
