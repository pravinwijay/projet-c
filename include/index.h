#ifndef INDEX_H
#define INDEX_H

#include "types.h"

/* ---------------- 1. Index par Table de Hachage ---------------- */
typedef struct IndexEntry {
    Value              key;
    size_t             row_id;
    struct IndexEntry* next;
} IndexEntry;

typedef struct HashIndex {
    size_t       bucket_count;
    size_t       entry_count;
    IndexEntry** buckets;
} HashIndex;

HashIndex* hash_index_create(void);
void       hash_index_insert(HashIndex* index, Value key, size_t row_id);
void       hash_index_lookup(const HashIndex* index, Value target, ResultSet* rs);
void       free_hash_index(HashIndex* index);

/* ---------------- 2. Index par Arbre B+ (B+ Tree) ---------------- */
typedef struct BTreeIndex BTreeIndex;

BTreeIndex* btree_create(void);
void        btree_insert(BTreeIndex* tree, Value key, size_t row_id);
void        btree_range_lookup(const BTreeIndex* tree, Value min_val, Value max_val, ResultSet* rs);
void        free_btree_index(BTreeIndex* tree);

/* ---------------- API commune de gestion d'index ---------------- */
bool create_index(Table* table, const char* column_name, IndexType type);
void index_insert_entry(TableIndex* idx, Value key, size_t row_id);
void free_table_index(TableIndex* idx);

#endif
