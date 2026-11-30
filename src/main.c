#include <stdio.h>
#include "db.h"

static void run(const Table* t, const char* label, Condition c) {
    AccessPath used;
    ResultSet rs = select_values_with_plan(t, c, PLAN_AUTO, &used);
    printf("\n--- %s  [plan : %s]\n", label, access_path_name(used));
    print_results(t, &rs);
    free_result(&rs);
}

int main(void) {
    printf("Moteur de stockage : %s\n", storage_backend_name());

    Column cols[] = {
        {"id",      TYPE_INT},
        {"nom",     TYPE_STRING},
        {"salaire", TYPE_FLOAT},
        {"cadre",   TYPE_BOOL}
    };
    Table* t = create_table_struct("Employes", cols, 4);

    insert_row(t, (Value[]){ val_int(1), val_str("Alice"),   val_float(4500.50f), val_bool(true)  });
    insert_row(t, (Value[]){ val_int(2), val_str("Bob"),     val_float(3200.00f), val_bool(false) });
    insert_row(t, (Value[]){ val_int(3), val_str("Charlie"), val_float(2800.00f), val_bool(false) });
    insert_row(t, (Value[]){ val_int(4), val_str("Alice"),   val_float(5100.00f), val_bool(true)  });
    printf("Table '%s' : %zu lignes\n", t->name, t->row_count);

    /* Vérification de type à l'insertion */
    DbStatus st = insert_row(t, (Value[]){ val_str("oops"), val_str("X"), val_float(0), val_bool(false) });
    printf("Insertion avec mauvais type -> %s\n", db_status_str(st));

    Condition nom_alice = { "nom", OP_EQ, val_str("Alice") };
    run(t, "SELECT * WHERE nom = 'Alice' (sans index)", nom_alice);

    create_index(t, "nom", INDEX_HASH);
    run(t, "SELECT * WHERE nom = 'Alice' (index hash)", nom_alice);

    /* L'index est maintenu lors des insertions suivantes */
    insert_row(t, (Value[]){ val_int(5), val_str("Alice"), val_float(3900.00f), val_bool(false) });
    run(t, "Apres insertion d'une 3e Alice", nom_alice);

    create_index(t, "salaire", INDEX_BTREE);
    run(t, "SELECT * WHERE salaire >= 3900 (B+ tree, trie)",
        (Condition){ "salaire", OP_GE, val_float(3900.0f) });
    run(t, "SELECT * WHERE salaire < 3500 (B+ tree, trie)",
        (Condition){ "salaire", OP_LT, val_float(3500.0f) });

    run(t, "SELECT * WHERE cadre = true (sans index)",
        (Condition){ "cadre", OP_EQ, val_bool(true) });

    run(t, "Colonne inconnue", (Condition){ "age", OP_EQ, val_int(30) });

    free_table(t);
    return 0;
}
