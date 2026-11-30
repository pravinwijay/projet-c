/*
 * Index de hachage avec chaînage et redimensionnement automatique.
 *
 * Optimisations par rapport à la v1 (10 buckets fixes, malloc par entrée) :
 *  - Facteur de charge maintenu <= 0,75 : le nombre de buckets double
 *    quand il est dépassé -> chaînes de longueur moyenne O(1).
 *  - Nombre de buckets = puissance de 2 : `hash & mask` au lieu de `%`.
 *  - Les entrées sont dans un tableau contigu ; les chaînes de collision
 *    sont des indices (pas des pointeurs) : un seul realloc, pas de malloc
 *    par entrée, et le rehash ne déplace aucune entrée.
 *  - Le hash complet est mémorisé dans l'entrée : on évite les strcmp
 *    inutiles et le rehash ne recalcule rien.
 *
 * Complexités : insertion O(1) amortie, recherche O(1 + k) en moyenne
 * (k = nombre de résultats), O(N) dans le pire cas (toutes les clés en collision).
 */
#include "index.h"
#include "value.h"

#define NIL               SIZE_MAX
#define INITIAL_BUCKETS   16
#define MAX_LOAD_NUM      3     /* facteur de charge max = 3/4 */
#define MAX_LOAD_DEN      4

typedef struct {
    Value    key;
    uint64_t hash;
    size_t   row_id;
    size_t   next;      /* indice de l'entrée suivante dans le même bucket */
} HashEntry;

struct HashIndex {
    size_t*    buckets;       /* tête de chaîne de chaque bucket (indice ou NIL) */
    size_t     bucket_count;  /* puissance de 2 */
    HashEntry* entries;
    size_t     count;
    size_t     capacity;
};

static void fill_nil(size_t* b, size_t n) {
    for (size_t i = 0; i < n; i++) b[i] = NIL;
}

HashIndex* hash_index_create(void) {
    HashIndex* h = (HashIndex*)xcalloc(1, sizeof *h);
    h->bucket_count = INITIAL_BUCKETS;
    h->buckets = (size_t*)xmalloc(h->bucket_count * sizeof(size_t));
    fill_nil(h->buckets, h->bucket_count);
    return h;
}

/* Double le nombre de buckets et reconstruit les chaînes : O(N). */
static void rehash(HashIndex* h) {
    size_t new_count = h->bucket_count * 2;
    h->buckets = (size_t*)xrealloc(h->buckets, new_count * sizeof(size_t));
    h->bucket_count = new_count;
    fill_nil(h->buckets, new_count);
    size_t mask = new_count - 1;
    for (size_t i = 0; i < h->count; i++) {
        size_t b = (size_t)(h->entries[i].hash & mask);
        h->entries[i].next = h->buckets[b];
        h->buckets[b] = i;
    }
}

void hash_index_insert(HashIndex* h, const Value* key, size_t row_id) {
    if ((h->count + 1) * MAX_LOAD_DEN > h->bucket_count * MAX_LOAD_NUM)
        rehash(h);
    if (h->count == h->capacity) {
        h->capacity = h->capacity ? h->capacity * 2 : INITIAL_BUCKETS;
        h->entries = (HashEntry*)xrealloc(h->entries, h->capacity * sizeof(HashEntry));
    }
    uint64_t hv = value_hash(key);
    size_t b = (size_t)(hv & (h->bucket_count - 1));

    HashEntry* e = &h->entries[h->count];
    e->key    = *key;
    e->hash   = hv;
    e->row_id = row_id;
    e->next   = h->buckets[b];
    h->buckets[b] = h->count;
    h->count++;
}

void hash_index_lookup(const HashIndex* h, const Value* key, ResultSet* out) {
    uint64_t hv = value_hash(key);
    size_t i = h->buckets[hv & (h->bucket_count - 1)];
    while (i != NIL) {
        const HashEntry* e = &h->entries[i];
        if (e->hash == hv && value_compare(&e->key, key) == 0)
            resultset_push(out, e->row_id);
        i = e->next;
    }
}

size_t hash_index_bucket_count(const HashIndex* h) { return h->bucket_count; }

void hash_index_destroy(HashIndex* h) {
    if (!h) return;
    free(h->buckets);
    free(h->entries);
    free(h);
}
