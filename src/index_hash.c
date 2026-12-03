#include <stdlib.h>
#include <string.h>
#include "index.h"
#include "table.h"

#define INITIAL_BUCKETS 16

/* Hachage djb2 classique pour les chaînes de caractères */
static unsigned long hash_djb2(const char* str) {
    unsigned long hash = 5381;
    int c;
    while ((c = (unsigned char)*str++)) {
        hash = ((hash << 5) + hash) + (unsigned long)c;
    }
    return hash;
}

/* Calcule un indice de bucket pour n'importe quel type de valeur */
static size_t hash_value(Value v, size_t bucket_count) {
    unsigned long h = 0;
    switch (v.type) {
        case TYPE_INT:
            h = (unsigned long)(uint32_t)v.as.int_val * 2654435761UL;
            break;
        case TYPE_FLOAT: {
            uint32_t bits = 0;
            float f = (v.as.float_val == 0.0f) ? 0.0f : v.as.float_val;
            memcpy(&bits, &f, sizeof(bits));
            h = (unsigned long)bits * 2654435761UL;
            break;
        }
        case TYPE_STRING:
            h = hash_djb2(v.as.string_val);
            break;
        case TYPE_BOOL:
            h = v.as.bool_val ? 1UL : 0UL;
            break;
    }
    return h % bucket_count;
}

/* Double le nombre de buckets quand le taux de remplissage dépasse 75 % */
static void rehash(HashIndex* index) {
    size_t new_count = index->bucket_count * 2;
    IndexEntry** new_buckets = calloc(new_count, sizeof(IndexEntry*));

    for (size_t i = 0; i < index->bucket_count; i++) {
        IndexEntry* entry = index->buckets[i];
        while (entry != NULL) {
            IndexEntry* next = entry->next;
            size_t b = hash_value(entry->key, new_count);
            entry->next = new_buckets[b];
            new_buckets[b] = entry;
            entry = next;
        }
    }
    free(index->buckets);
    index->buckets = new_buckets;
    index->bucket_count = new_count;
}

void hash_index_insert(HashIndex* index, Value key, size_t row_id) {
    /* Redimensionnement dynamique pour garder O(1) en moyenne */
    if ((index->entry_count + 1) * 4 > index->bucket_count * 3) {
        rehash(index);
    }

    size_t b = hash_value(key, index->bucket_count);
    IndexEntry* entry = malloc(sizeof(IndexEntry));
    entry->key    = key;
    entry->row_id = row_id;
    entry->next   = index->buckets[b];
    index->buckets[b] = entry;
    index->entry_count++;
}

bool create_index(Table* table, const char* column_name) {
    if (!table || !column_name || table->index_count >= MAX_INDEXES) return false;

    int col_idx = find_column(table, column_name);
    if (col_idx < 0) return false;

    /* Évite de créer deux fois le même index sur la même colonne */
    for (size_t i = 0; i < table->index_count; i++) {
        if (table->indexes[i]->column_index == col_idx) return false;
    }

    HashIndex* index = malloc(sizeof(HashIndex));
    index->column_index = col_idx;
    index->bucket_count = INITIAL_BUCKETS;
    index->entry_count  = 0;
    index->buckets      = calloc(INITIAL_BUCKETS, sizeof(IndexEntry*));

    /* Indexe toutes les lignes déjà présentes dans la table : O(N) */
    storage_fill_index(table, index);

    table->indexes[table->index_count++] = index;
    return true;
}

void hash_index_lookup(const HashIndex* index, Value target, ResultSet* rs) {
    size_t b = hash_value(target, index->bucket_count);
    const IndexEntry* entry = index->buckets[b];

    while (entry != NULL) {
        if (compare_values(entry->key, target)) {
            resultset_add(rs, entry->row_id);
        }
        entry = entry->next;
    }
}

void free_hash_index(HashIndex* index) {
    if (!index) return;
    for (size_t i = 0; i < index->bucket_count; i++) {
        IndexEntry* entry = index->buckets[i];
        while (entry != NULL) {
            IndexEntry* next = entry->next;
            free(entry);
            entry = next;
        }
    }
    free(index->buckets);
    free(index);
}
