#include <stdio.h>
#include "table.h"
#include "index.h"
#include "query.h"

int main(void) {
    printf("Moteur de stockage actif : %s\n\n", storage_name());

    Column cols[] = {
        {"id",      TYPE_INT},
        {"nom",     TYPE_STRING},
        {"salaire", TYPE_FLOAT}
    };

    Table* t = create_table_struct("Employes", cols, 3);

    insert_row(t, (Value[]){ val_int(1), val_str("Alice"),   val_float(4500.50f) });
    insert_row(t, (Value[]){ val_int(2), val_str("Bob"),     val_float(3200.00f) });
    insert_row(t, (Value[]){ val_int(3), val_str("Charlie"), val_float(2800.00f) });

    printf("Table '%s' créée avec %zu lignes.\n", t->name, t->row_count);

    printf("\n--- 1. Recherche SANS index (Full Scan O(N)) ---\n");
    ResultSet r1 = select_values(t, "nom", val_str("Alice"));
    print_results(t, r1);
    free_result(&r1);

    printf("\n--- 2. Création d'un index sur 'nom' puis recherche (Hash O(1)) ---\n");
    create_index(t, "nom");
    ResultSet r2 = select_values(t, "nom", val_str("Alice"));
    print_results(t, r2);
    free_result(&r2);

    printf("\n--- 3. Insertion d'une nouvelle 'Alice' (mise à jour auto de l'index) ---\n");
    insert_row(t, (Value[]){ val_int(4), val_str("Alice"), val_float(5100.00f) });
    ResultSet r3 = select_values(t, "nom", val_str("Alice"));
    print_results(t, r3);
    free_result(&r3);

    free_table(t);
    return 0;
}
