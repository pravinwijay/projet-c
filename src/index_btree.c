/*
 * Index par Arbre B+ (B+ Tree) simplifié en mémoire :
 * - Chaque nœud contient jusqu'à 16 clés triées -> arbre très peu profond (O(log N)).
 * - Toutes les données (clé, row_id) sont dans les feuilles en bas.
 * - Les feuilles sont chaînées entre elles (`next`) pour lire un intervalle d'un trait.
 */
#include <stdlib.h>
#include <string.h>
#include "index.h"
#include "table.h"

#define BTREE_MAX_KEYS 16

typedef struct BTNode {
    bool           is_leaf;
    size_t         count;
    Value          keys[BTREE_MAX_KEYS + 1];     /* +1 place temporaire avant éclatement */
    size_t         row_ids[BTREE_MAX_KEYS + 1];
    struct BTNode* children[BTREE_MAX_KEYS + 2]; /* enfants (nœuds internes uniquement)  */
    struct BTNode* next;                         /* feuille suivante (feuilles seulement) */
} BTNode;

struct BTreeIndex {
    BTNode* root;
};

static BTNode* create_node(bool is_leaf) {
    BTNode* n = calloc(1, sizeof(BTNode));
    n->is_leaf = is_leaf;
    return n;
}

/* Compare deux couples (clé, row_id) pour gérer proprement les doublons de clés */
static int pair_cmp(Value ka, size_t ra, Value kb, size_t rb) {
    int c = value_cmp(ka, kb);
    if (c != 0) return c;
    return (ra > rb) - (ra < rb);
}

BTreeIndex* btree_create(void) {
    BTreeIndex* tree = malloc(sizeof(BTreeIndex));
    tree->root = create_node(true);
    return tree;
}

/* Insère récursivement dans `node`. Si `node` éclate en deux, renvoie le nouveau
 * frère droit et remplit `up_key` / `up_rid` avec le séparateur à remonter au parent. */
static BTNode* insert_rec(BTNode* node, Value key, size_t row_id, Value* up_key, size_t* up_rid) {
    size_t i = 0;
    while (i < node->count && pair_cmp(key, row_id, node->keys[i], node->row_ids[i]) >= 0) {
        i++;
    }

    if (node->is_leaf) {
        /* Décale les éléments vers la droite pour insérer à la position triée `i` */
        for (size_t j = node->count; j > i; j--) {
            node->keys[j]    = node->keys[j - 1];
            node->row_ids[j] = node->row_ids[j - 1];
        }
        node->keys[i]    = key;
        node->row_ids[i] = row_id;
        node->count++;

        if (node->count <= BTREE_MAX_KEYS) return NULL; /* pas de débordement */

        /* Feuille pleine : on la coupe en deux feuilles de taille moitié-moitié */
        BTNode* right = create_node(true);
        size_t mid = node->count / 2;
        right->count = node->count - mid;
        for (size_t j = 0; j < right->count; j++) {
            right->keys[j]    = node->keys[mid + j];
            right->row_ids[j] = node->row_ids[mid + j];
        }
        node->count = mid;
        right->next = node->next;
        node->next  = right;

        /* En B+ Tree, la 1re clé de la feuille droite est COPIÉE vers le parent */
        *up_key = right->keys[0];
        *up_rid = right->row_ids[0];
        return right;
    }

    /* Nœud interne : on descend dans l'enfant correspondant */
    Value child_key;
    size_t child_rid;
    BTNode* new_child = insert_rec(node->children[i], key, row_id, &child_key, &child_rid);
    if (!new_child) return NULL;

    /* L'enfant a éclaté : on insère son séparateur et le pointeur `new_child` */
    for (size_t j = node->count; j > i; j--) {
        node->keys[j]         = node->keys[j - 1];
        node->row_ids[j]      = node->row_ids[j - 1];
        node->children[j + 1] = node->children[j];
    }
    node->keys[i]         = child_key;
    node->row_ids[i]      = child_rid;
    node->children[i + 1] = new_child;
    node->count++;

    if (node->count <= BTREE_MAX_KEYS) return NULL;

    /* Nœud interne plein : la clé centrale `mid` remonte au parent */
    BTNode* right = create_node(false);
    size_t mid = node->count / 2;
    right->count = node->count - mid - 1;
    for (size_t j = 0; j < right->count; j++) {
        right->keys[j]     = node->keys[mid + 1 + j];
        right->row_ids[j]  = node->row_ids[mid + 1 + j];
        right->children[j] = node->children[mid + 1 + j];
    }
    right->children[right->count] = node->children[node->count];

    *up_key = node->keys[mid];
    *up_rid = node->row_ids[mid];
    node->count = mid;
    return right;
}

void btree_insert(BTreeIndex* tree, Value key, size_t row_id) {
    Value up_key;
    size_t up_rid;
    BTNode* right = insert_rec(tree->root, key, row_id, &up_key, &up_rid);
    if (right != NULL) {
        /* La racine a éclaté : on crée une nouvelle racine au-dessus */
        BTNode* new_root = create_node(false);
        new_root->count       = 1;
        new_root->keys[0]     = up_key;
        new_root->row_ids[0]  = up_rid;
        new_root->children[0] = tree->root;
        new_root->children[1] = right;
        tree->root = new_root;
    }
}

void btree_range_lookup(const BTreeIndex* tree, Value min_val, Value max_val, ResultSet* rs) {
    /* 1. Descente en O(log N) jusqu'à la première feuille pouvant contenir min_val */
    const BTNode* leaf = tree->root;
    while (!leaf->is_leaf) {
        size_t i = 0;
        while (i < leaf->count && pair_cmp(min_val, 0, leaf->keys[i], leaf->row_ids[i]) >= 0) {
            i++;
        }
        leaf = leaf->children[i];
    }

    /* 2. Parcours séquentiel des feuilles chaînées tant que key <= max_val */
    while (leaf != NULL) {
        for (size_t i = 0; i < leaf->count; i++) {
            if (value_cmp(leaf->keys[i], min_val) < 0) continue;
            if (value_cmp(leaf->keys[i], max_val) > 0) return; /* tout le reste est > max_val */
            resultset_add(rs, leaf->row_ids[i]);
        }
        leaf = leaf->next;
    }
}

static void free_node(BTNode* node) {
    if (!node->is_leaf) {
        for (size_t i = 0; i <= node->count; i++) {
            free_node(node->children[i]);
        }
    }
    free(node);
}

void free_btree_index(BTreeIndex* tree) {
    if (!tree) return;
    free_node(tree->root);
    free(tree);
}
