#ifndef STORAGE_H
#define STORAGE_H

#include "types.h"

/*
 * Interface du moteur de stockage des lignes.
 * Deux implémentations, choisies à l'édition de liens :
 *   - src/storage_naive.c : liste chaînée simple, insertion en queue O(N)
 *                           (choix volontairement sous-optimal)
 *   - src/storage_opt.c   : tableau dynamique contigu, insertion O(1) amortie
 */
typedef struct Storage Storage;

typedef void (*RowVisitor)(size_t row_id, const Value* row, void* ctx);

Storage*     storage_create(size_t column_count);
void         storage_destroy(Storage* s);

/* Copie profonde de la ligne (les chaînes sont dupliquées).
 * Retourne un pointeur vers la ligne stockée, valide jusqu'au prochain append. */
const Value* storage_append(Storage* s, const Value* values);

/* Accès direct par identifiant de ligne. */
const Value* storage_get(const Storage* s, size_t row_id);

/* Parcours complet de toutes les lignes, dans l'ordre d'insertion. */
void         storage_foreach(const Storage* s, RowVisitor visit, void* ctx);

/* Full table scan filtré : ajoute à `out` les row_id vérifiant
 * row[column] <op> target. */
void         storage_scan(const Storage* s, size_t column, CompareOp op,
                          const Value* target, ResultSet* out);

const char*  storage_backend_name(void);

#endif
