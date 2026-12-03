#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "table.h"
#include "index.h"
#include "query.h"

int main(void) {
    printf("Tests unitaires — stockage : %s\n", storage_name());

    Column cols[] = {
        {"id_sans_idx",  TYPE_INT},
        {"id_hash",      TYPE_INT},
        {"id_btree",     TYPE_INT},
        {"nom",          TYPE_STRING},
        {"sal_sans_idx", TYPE_FLOAT},
        {"sal_btree",    TYPE_FLOAT}
    };
    Table* t = create_table_struct("Users", cols, 6);
    assert(t != NULL);

    /* Refus d'une ligne avec un mauvais type */
    assert(insert_row(t, (Value[]){ val_str("err"), val_int(0), val_int(0), val_str("A"), val_float(0), val_float(0) }) == false);
    assert(t->row_count == 0);

    /* Insertion de 3 000 lignes, création des index à mi-chemin */
    char buf[32];
    for (int i = 0; i < 3000; i++) {
        if (i == 1500) {
            assert(create_index(t, "id_hash", INDEX_HASH) == true);
            assert(create_index(t, "id_btree", INDEX_BTREE) == true);
            assert(create_index(t, "nom", INDEX_BTREE) == true);
            assert(create_index(t, "sal_btree", INDEX_BTREE) == true);
            assert(create_index(t, "id_hash", INDEX_HASH) == false); /* doublon refusé */
        }
        snprintf(buf, sizeof(buf), "user_%d", i % 100);
        float sal = 1500.0f + (float)((i * 37) % 5000);
        bool ok = insert_row(t, (Value[]){ val_int(i), val_int(i), val_int(i), val_str(buf), val_float(sal), val_float(sal) });
        assert(ok == true);
    }
    assert(t->row_count == 3000);

    /* 1. Égalité : Sans index == Index Hash == Index B+ Tree */
    for (int i = 0; i < 3000; i += 41) {
        ResultSet r_sans  = select_values(t, "id_sans_idx", val_int(i));
        ResultSet r_hash  = select_values(t, "id_hash", val_int(i));
        ResultSet r_btree = select_values(t, "id_btree", val_int(i));
        assert(r_sans.count == 1 && r_hash.count == 1 && r_btree.count == 1);
        assert(r_sans.row_ids[0] == (size_t)i && r_hash.row_ids[0] == (size_t)i && r_btree.row_ids[0] == (size_t)i);
        free_result(&r_sans);
        free_result(&r_hash);
        free_result(&r_btree);
    }

    /* 2. Doublons sur chaînes avec B+ Tree (3000 / 100 = 30 lignes par nom) */
    ResultSet noms = select_values(t, "nom", val_str("user_42"));
    assert(noms.count == 30);
    free_result(&noms);

    /* 3. Requête par intervalle : B+ Tree == Full Scan, et B+ Tree trié par salaire croissant */
    ResultSet range_sans  = select_range(t, "sal_sans_idx", val_float(2000.0f), val_float(2500.0f));
    ResultSet range_btree = select_range(t, "sal_btree", val_float(2000.0f), val_float(2500.0f));
    assert(range_sans.count == range_btree.count && range_btree.count > 0);
    for (size_t i = 1; i < range_btree.count; i++) {
        float prev = get_row(t, range_btree.row_ids[i - 1])[5].as.float_val;
        float curr = get_row(t, range_btree.row_ids[i])[5].as.float_val;
        assert(prev <= curr);
    }
    free_result(&range_sans);
    free_result(&range_btree);

    free_table(t);
    printf("Tous les tests (Hash + B+ Tree + Intervalles) sont passés avec succès !\n");
    return 0;
}
