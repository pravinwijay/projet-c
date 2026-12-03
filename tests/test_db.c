#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "table.h"
#include "index.h"
#include "query.h"

int main(void) {
    printf("Tests unitaires — stockage : %s\n", storage_name());

    Column cols[] = {
        {"id_idx",      TYPE_INT},
        {"id_sans_idx", TYPE_INT},
        {"nom",         TYPE_STRING},
        {"actif",       TYPE_BOOL}
    };
    Table* t = create_table_struct("Users", cols, 4);
    assert(t != NULL);

    /* Refus d'une ligne avec un mauvais type */
    assert(insert_row(t, (Value[]){ val_str("erreur"), val_int(0), val_str("A"), val_bool(true) }) == false);
    assert(t->row_count == 0);

    /* Insertion de 2 000 lignes, création de l'index à mi-chemin */
    char buf[32];
    for (int i = 0; i < 2000; i++) {
        if (i == 1000) {
            assert(create_index(t, "id_idx") == true);
            assert(create_index(t, "nom") == true);
            assert(create_index(t, "id_idx") == false); /* doublon d'index refusé */
        }
        snprintf(buf, sizeof(buf), "user_%d", i % 100); /* doublons volontaires */
        bool ok = insert_row(t, (Value[]){ val_int(i), val_int(i), val_str(buf), val_bool(i % 2 == 0) });
        assert(ok == true);
    }
    assert(t->row_count == 2000);

    /* Vérifie que la recherche AVEC index donne le même résultat que SANS index */
    for (int i = 0; i < 2000; i += 37) {
        ResultSet avec = select_values(t, "id_idx", val_int(i));
        ResultSet sans = select_values(t, "id_sans_idx", val_int(i));
        assert(avec.count == 1 && sans.count == 1);
        assert(avec.row_ids[0] == (size_t)i && sans.row_ids[0] == (size_t)i);
        free_result(&avec);
        free_result(&sans);
    }

    /* Vérifie les doublons sur les chaînes (2000 lignes / 100 noms = 20 par nom) */
    ResultSet noms = select_values(t, "nom", val_str("user_42"));
    assert(noms.count == 20);
    free_result(&noms);

    /* Clé absente */
    ResultSet vide = select_values(t, "id_idx", val_int(999999));
    assert(vide.count == 0);
    free_result(&vide);

    free_table(t);
    printf("Tous les tests sont passés avec succès !\n");
    return 0;
}
