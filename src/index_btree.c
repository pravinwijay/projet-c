/*
 * Index B+ tree (en mémoire, insertion seule).
 *
 *  - Les entrées (clé, row_id) sont toutes dans les feuilles ; les nœuds
 *    internes ne contiennent que des séparateurs.
 *  - Les feuilles sont chaînées entre elles : une requête par intervalle
 *    descend une seule fois jusqu'à la première feuille utile, puis lit
 *    les feuilles séquentiellement -> O(log N + k).
 *  - Les doublons de clé sont gérés en ordonnant par le couple
 *    (clé, row_id), qui est unique.
 *  - Ordre élevé (32 clés par nœud) : arbre très peu profond
 *    (1 million de lignes -> hauteur 4 à 5) et recherche dichotomique
 *    dans des tableaux contigus, favorable au cache.
 */
#include "index.h"
#include "value.h"

#define BT_MAX_KEYS 32

typedef struct BTNode {
    bool   is_leaf;
    size_t n;                                   /* nombre de clés */
    Value  keys[BT_MAX_KEYS + 1];               /* +1 : débordement temporaire avant split */
    size_t rids[BT_MAX_KEYS + 1];
    struct BTNode* children[BT_MAX_KEYS + 2];   /* nœuds internes uniquement */
    struct BTNode* next;                        /* feuille suivante (feuilles uniquement) */
} BTNode;

struct BTree {
    BTNode* root;
    size_t  height;
    size_t  size;
};

typedef struct {
    bool    split;
    Value   key;      /* séparateur remonté au parent */
    size_t  rid;
    BTNode* right;    /* nouveau nœud frère droit */
} SplitResult;

static BTNode* node_new(bool leaf) {
    BTNode* n = (BTNode*)xcalloc(1, sizeof *n);
    n->is_leaf = leaf;
    return n;
}

static int entry_cmp(const Value* ka, size_t ra, const Value* kb, size_t rb) {
    int c = value_compare(ka, kb);
    if (c != 0) return c;
    return (ra > rb) - (ra < rb);
}

/* Premier indice i tel que (keys[i], rids[i]) > (k, r). Dichotomie O(log B). */
static size_t upper_bound(const BTNode* nd, const Value* k, size_t r) {
    size_t lo = 0, hi = nd->n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (entry_cmp(&nd->keys[mid], nd->rids[mid], k, r) <= 0) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

/* Premier indice i tel que (keys[i], rids[i]) >= (k, r). */
static size_t lower_bound(const BTNode* nd, const Value* k, size_t r) {
    size_t lo = 0, hi = nd->n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (entry_cmp(&nd->keys[mid], nd->rids[mid], k, r) < 0) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

BTree* btree_create(void) {
    BTree* t = (BTree*)xcalloc(1, sizeof *t);
    t->root = node_new(true);
    t->height = 1;
    return t;
}

static void node_insert(BTNode* nd, const Value* k, size_t r, SplitResult* out) {
    out->split = false;
    size_t pos = upper_bound(nd, k, r);

    if (nd->is_leaf) {
        memmove(&nd->keys[pos + 1], &nd->keys[pos], (nd->n - pos) * sizeof(Value));
        memmove(&nd->rids[pos + 1], &nd->rids[pos], (nd->n - pos) * sizeof(size_t));
        nd->keys[pos] = *k;
        nd->rids[pos] = r;
        nd->n++;
        if (nd->n <= BT_MAX_KEYS) return;

        /* Split de feuille : la moitié droite part dans un nouveau nœud,
         * sa première clé est COPIÉE dans le parent. */
        BTNode* right = node_new(true);
        size_t mid = nd->n / 2;
        right->n = nd->n - mid;
        memcpy(right->keys, &nd->keys[mid], right->n * sizeof(Value));
        memcpy(right->rids, &nd->rids[mid], right->n * sizeof(size_t));
        nd->n = mid;
        right->next = nd->next;
        nd->next = right;

        out->split = true;
        out->key   = right->keys[0];
        out->rid   = right->rids[0];
        out->right = right;
        return;
    }

    SplitResult child;
    node_insert(nd->children[pos], k, r, &child);
    if (!child.split) return;

    /* Insère le séparateur remonté en position pos, le nouveau fils en pos+1. */
    memmove(&nd->keys[pos + 1], &nd->keys[pos], (nd->n - pos) * sizeof(Value));
    memmove(&nd->rids[pos + 1], &nd->rids[pos], (nd->n - pos) * sizeof(size_t));
    memmove(&nd->children[pos + 2], &nd->children[pos + 1], (nd->n - pos) * sizeof(BTNode*));
    nd->keys[pos] = child.key;
    nd->rids[pos] = child.rid;
    nd->children[pos + 1] = child.right;
    nd->n++;
    if (nd->n <= BT_MAX_KEYS) return;

    /* Split de nœud interne : la clé du milieu est DÉPLACÉE vers le parent. */
    BTNode* right = node_new(false);
    size_t mid = nd->n / 2;
    right->n = nd->n - mid - 1;
    memcpy(right->keys, &nd->keys[mid + 1], right->n * sizeof(Value));
    memcpy(right->rids, &nd->rids[mid + 1], right->n * sizeof(size_t));
    memcpy(right->children, &nd->children[mid + 1], (right->n + 1) * sizeof(BTNode*));

    out->split = true;
    out->key   = nd->keys[mid];
    out->rid   = nd->rids[mid];
    out->right = right;
    nd->n = mid;
}

void btree_insert(BTree* t, const Value* key, size_t row_id) {
    SplitResult s;
    node_insert(t->root, key, row_id, &s);
    if (s.split) {                 /* la racine a éclaté : l'arbre grandit d'un niveau */
        BTNode* root = node_new(false);
        root->n = 1;
        root->keys[0] = s.key;
        root->rids[0] = s.rid;
        root->children[0] = t->root;
        root->children[1] = s.right;
        t->root = root;
        t->height++;
    }
    t->size++;
}

void btree_search(const BTree* t, CompareOp op, const Value* key, ResultSet* out) {
    const BTNode* leaf = t->root;
    size_t i;

    if (op == OP_LT || op == OP_LE) {
        /* Tout ce qui est à gauche : on part de la feuille la plus à gauche. */
        while (!leaf->is_leaf) leaf = leaf->children[0];
        i = 0;
    } else {
        /* EQ / GE : première entrée >= (key, 0)
         * GT      : première entrée >= (key, SIZE_MAX), i.e. clé > key */
        size_t r = (op == OP_GT) ? SIZE_MAX : 0;
        while (!leaf->is_leaf) leaf = leaf->children[upper_bound(leaf, key, r)];
        i = lower_bound(leaf, key, r);
    }

    /* Lecture séquentielle des feuilles chaînées jusqu'à la borne. */
    for (; leaf; leaf = leaf->next, i = 0) {
        for (; i < leaf->n; i++) {
            int c = value_compare(&leaf->keys[i], key);
            switch (op) {
                case OP_EQ: if (c != 0) return; break;
                case OP_LT: if (c >= 0) return; break;
                case OP_LE: if (c > 0)  return; break;
                case OP_GT:
                case OP_GE: break;
            }
            resultset_push(out, leaf->rids[i]);
        }
    }
}

size_t btree_height(const BTree* t) { return t->height; }

static void node_free(BTNode* nd) {
    if (!nd->is_leaf)
        for (size_t i = 0; i <= nd->n; i++) node_free(nd->children[i]);
    free(nd);
}

void btree_destroy(BTree* t) {
    if (!t) return;
    node_free(t->root);
    free(t);
}
