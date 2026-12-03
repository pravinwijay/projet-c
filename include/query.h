#ifndef QUERY_H
#define QUERY_H

#include "types.h"

/* Sélectionne les lignes où column_name == target.
 * Utilise automatiquement l'index de hachage s'il existe, sinon Full Scan. */
ResultSet select_values(const Table* table, const char* column_name, Value target);

void print_results(const Table* table, ResultSet rs);
void free_result(ResultSet* rs);

#endif
