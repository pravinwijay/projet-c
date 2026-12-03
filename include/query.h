#ifndef QUERY_H
#define QUERY_H

#include "types.h"

/* Recherche d'égalité : WHERE column_name = target
 * Priorité automatique : Index Hash O(1) -> Index B+ Tree O(log N) -> Full Scan O(N) */
ResultSet select_values(const Table* table, const char* column_name, Value target);

/* Recherche par intervalle : WHERE min_val <= column_name <= max_val
 * Priorité automatique : Index B+ Tree O(log N + k) -> Full Scan O(N) */
ResultSet select_range(const Table* table, const char* column_name, Value min_val, Value max_val);

void print_results(const Table* table, ResultSet rs);
void free_result(ResultSet* rs);

#endif
