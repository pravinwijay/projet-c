#ifndef INDEX_H
#define INDEX_H

#include "types.h"

/* Maillon d'une chaîne de collision dans la table de hachage */
typedef struct IndexEntry {
    Value              key;
    size_t             row_id;
    struct IndexEntry* next;
} IndexEntry;

/* Index par table de hachage dynamique */
struct HashIndex {
    int          column_index;
    size_t       bucket_count;
    size_t       entry_count;
    IndexEntry** buckets;
};

bool create_index(Table* table, const char* column_name);
void hash_index_insert(HashIndex* index, Value key, size_t row_id);
void hash_index_lookup(const HashIndex* index, Value target, ResultSet* rs);
void free_hash_index(HashIndex* index);

#endif
