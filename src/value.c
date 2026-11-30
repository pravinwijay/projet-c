#include <stdio.h>
#include "value.h"

void* xmalloc(size_t size) {
    void* p = malloc(size ? size : 1);
    if (!p) { fprintf(stderr, "Erreur fatale : mémoire insuffisante\n"); abort(); }
    return p;
}

void* xcalloc(size_t count, size_t size) {
    void* p = calloc(count ? count : 1, size ? size : 1);
    if (!p) { fprintf(stderr, "Erreur fatale : mémoire insuffisante\n"); abort(); }
    return p;
}

void* xrealloc(void* ptr, size_t size) {
    void* p = realloc(ptr, size ? size : 1);
    if (!p) { fprintf(stderr, "Erreur fatale : mémoire insuffisante\n"); abort(); }
    return p;
}

/* strdup n'est pas en C11 standard : version portable. */
char* xstrdup(const char* s) {
    size_t len = strlen(s) + 1;
    char* d = (char*)xmalloc(len);
    memcpy(d, s, len);
    return d;
}

/* Finaliseur de splitmix64 : bonne dispersion des bits pour les entiers
 * (des clés séquentielles 1,2,3... ne tombent pas dans des buckets voisins). */
static uint64_t mix64(uint64_t x) {
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
    x ^= x >> 27; x *= 0x94d049bb133111ebULL;
    x ^= x >> 31;
    return x;
}

/* Hachage pour TOUS les types (la v1 envoyait FLOAT et BOOL dans le bucket 0). */
uint64_t value_hash(const Value* v) {
    switch (v->type) {
        case TYPE_INT:
            return mix64((uint64_t)(uint32_t)v->as.int_val);
        case TYPE_FLOAT: {
            float f = v->as.float_val;
            if (f == 0.0f) f = 0.0f;            /* -0.0 et +0.0 sont égaux : même hash */
            uint32_t bits;
            memcpy(&bits, &f, sizeof bits);
            return mix64((uint64_t)bits ^ 0x9e3779b97f4a7c15ULL);
        }
        case TYPE_STRING: {                     /* FNV-1a 64 bits */
            uint64_t h = 0xcbf29ce484222325ULL;
            for (const unsigned char* p = (const unsigned char*)v->as.string_val; *p; p++) {
                h ^= *p;
                h *= 0x100000001b3ULL;
            }
            return mix64(h);
        }
        case TYPE_BOOL:
            return mix64(v->as.bool_val ? 1u : 2u);
    }
    return 0;
}

void value_print(const Value* v) {
    switch (v->type) {
        case TYPE_INT:    printf("%d", v->as.int_val); break;
        case TYPE_FLOAT:  printf("%.2f", (double)v->as.float_val); break;
        case TYPE_STRING: printf("'%s'", v->as.string_val); break;
        case TYPE_BOOL:   printf("%s", v->as.bool_val ? "true" : "false"); break;
    }
}

const char* type_name(DataType t) {
    switch (t) {
        case TYPE_INT:    return "INT";
        case TYPE_FLOAT:  return "FLOAT";
        case TYPE_STRING: return "STRING";
        case TYPE_BOOL:   return "BOOL";
    }
    return "?";
}
