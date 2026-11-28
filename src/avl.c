#include <stdio.h>
#include <stdlib.h>
#include "avl.h"
#include "pilha.h"

/* Altura maxima de uma AVL com ate 2^64 nos e ~93; 128 sobra. */
#define MAX_CAMINHO 128

typedef struct no_avl {
    ITEM item;
    struct no_avl *esq, *dir;
    uint8_t altura;          /* folha = 1 */
} NO;

struct avl_ {
    NO *raiz;
    TIPO_CHAVE tipo_chave;
    uint64_t n_nos;
    uint64_t n_offsets;
};

AVL *avl_criar(TIPO_CHAVE tipo_chave) {
    AVL *a = calloc(1, sizeof *a);
    if (a) a->tipo_chave = tipo_chave;
    return a;
}

static NO *no_criar(const CHAVE *chave, int64_t offset) {
    NO *n = malloc(sizeof *n);
    if (!n) return NULL;
    if (!item_iniciar(&n->item, chave, offset)) { free(n); return NULL; }
    n->esq = n->dir = NULL;
    n->altura = 1;
    return n;
}

/* ---- alturas e rotacoes ---- */

static int altura(const NO *n) { return n ? n->altura : 0; }

static int fator(const NO *n) { return altura(n->esq) - altura(n->dir); }

static void atualizar_altura(NO *n) {
    int he = altura(n->esq), hd = altura(n->dir);
    n->altura = (uint8_t)(1 + (he > hd ? he : hd));
}

/*      n              e
 *     / \            / \
 *    e   C   ->     A   n
 *   / \                / \
 *  A   B              B   C        */
static NO *rotacao_direita(NO *n, CONTADORES *c) {
    NO *e = n->esq;
    n->esq = e->dir;
    e->dir = n;
    atualizar_altura(n);     /* n agora esta abaixo de e: primeiro n */
    atualizar_altura(e);
    c->rotacoes++;
    return e;
}

/* Espelho da anterior. */
static NO *rotacao_esquerda(NO *n, CONTADORES *c) {
    NO *d = n->dir;
    n->dir = d->esq;
    d->esq = n;
    atualizar_altura(n);
    atualizar_altura(d);
    c->rotacoes++;
    return d;
}

/* Rebalanceia a subarvore de n, se |fb| = 2. Devolve a nova raiz dela e,
 * em *rotacionou, se alguma rotacao foi feita. */
static NO *balancear(NO *n, CONTADORES *c, bool *rotacionou) {
    int fb = fator(n);
    *rotacionou = true;
    if (fb > 1) {                                   /* pesada a esquerda */
        if (fator(n->esq) < 0)                      /* caso LR: dupla */
            n->esq = rotacao_esquerda(n->esq, c);
        return rotacao_direita(n, c);               /* caso LL (ou fim do LR) */
    }
    if (fb < -1) {                                  /* pesada a direita */
        if (fator(n->dir) > 0)                      /* caso RL: dupla */
            n->dir = rotacao_direita(n->dir, c);
        return rotacao_esquerda(n, c);              /* caso RR (ou fim do RL) */
    }
    *rotacionou = false;
    return n;
}

/* ---- insercao e busca ---- */

bool avl_inserir(AVL *a, const CHAVE *chave, int64_t offset, CONTADORES *c) {
    /* caminho[i] e o campo (raiz, esq ou dir) que aponta para o i-esimo no
     * visitado: e por ele que a raiz de uma subarvore rotacionada e trocada. */
    NO **caminho[MAX_CAMINHO];
    int k = 0;
    NO **lugar = &a->raiz;
    while (*lugar) {
        c->comparacoes++;
        int r = chave_comparar(chave, &(*lugar)->item.chave);
        if (r == 0) {
            /* Chave repetida: so mais um offset; a forma nao muda. */
            if (!item_adicionar_offset(&(*lugar)->item, offset)) return false;
            a->n_offsets++;
            return true;
        }
        if (k == MAX_CAMINHO) return false;   /* impossivel numa AVL valida */
        caminho[k++] = lugar;
        lugar = r < 0 ? &(*lugar)->esq : &(*lugar)->dir;
    }
    NO *novo = no_criar(chave, offset);
    if (!novo) return false;
    *lugar = novo;
    a->n_nos++;
    a->n_offsets++;

    /* Sobe pelo caminho, do pai do novo no ate a raiz. */
    while (k > 0) {
        NO **p = caminho[--k];
        NO *n = *p;
        uint8_t antes = n->altura;
        atualizar_altura(n);
        bool rotacionou;
        *p = balancear(n, c, &rotacionou);
        /* Apos uma rotacao, ou se a altura nao mudou, os ancestrais nao
         * sao afetados. */
        if (rotacionou || (*p)->altura == antes) break;
    }
    return true;
}

const ITEM *avl_buscar(const AVL *a, const CHAVE *chave, CONTADORES *c) {
    const NO *n = a->raiz;
    while (n) {
        c->comparacoes++;
        int r = chave_comparar(chave, &n->item.chave);
        if (r == 0) return &n->item;
        n = r < 0 ? n->esq : n->dir;
    }
    return NULL;
}

uint64_t avl_n_nos(const AVL *a)     { return a->n_nos; }
uint64_t avl_n_offsets(const AVL *a) { return a->n_offsets; }
uint32_t avl_altura(const AVL *a)    { return (uint32_t)altura(a->raiz); }

/* ---- persistencia ---- */

static void escrever_no(FLUXO_BIN *b, const NO *n) {
    uint8_t flags = (n->esq ? NO_FLAG_ESQ : 0) | (n->dir ? NO_FLAG_DIR : 0) |
                    (n->item.chave.ausente ? NO_FLAG_AUSENTE : 0);
    bin_escrever_u8(b, flags);
    bin_escrever_u8(b, n->altura);     /* metadado da AVL */
    item_escrever(b, &n->item);
}

bool avl_salvar(const AVL *a, FLUXO_BIN *b) {
    if (!a->raiz) return b->ok;
    PILHA *p = pilha_criar(sizeof(NO *));
    if (!p) return false;
    bool ok = pilha_empilhar(p, &a->raiz);
    NO *n;
    while (ok && b->ok && pilha_desempilhar(p, &n)) {
        escrever_no(b, n);
        if (n->dir) ok = ok && pilha_empilhar(p, &n->dir);
        if (n->esq) ok = ok && pilha_empilhar(p, &n->esq);
    }
    pilha_apagar(&p);
    return ok && b->ok;
}

typedef struct {
    NO *pai;
    bool direita;
    uint32_t profundidade;
} PENDENTE;

static NO *ler_no(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint8_t *flags) {
    *flags = bin_ler_u8(b);
    uint8_t h = bin_ler_u8(b);
    if (!b->ok || (*flags & ~NO_FLAGS_VALIDAS) || h == 0) return NULL;
    NO *n = malloc(sizeof *n);
    if (!n) return NULL;
    if (!item_ler(b, tipo_chave, (*flags & NO_FLAG_AUSENTE) != 0, &n->item)) { free(n); return NULL; }
    n->esq = n->dir = NULL;
    n->altura = h;       /* vem do arquivo: nao e recalculada */
    return n;
}

static bool empilhar_filhos(PILHA *p, NO *n, uint8_t flags, uint32_t profundidade) {
    PENDENTE dir = {n, true, profundidade}, esq = {n, false, profundidade};
    if ((flags & NO_FLAG_DIR) && !pilha_empilhar(p, &dir)) return false;
    if ((flags & NO_FLAG_ESQ) && !pilha_empilhar(p, &esq)) return false;
    return true;
}

AVL *avl_carregar(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint64_t n_nos) {
    AVL *a = avl_criar(tipo_chave);
    if (!a) return NULL;
    if (n_nos == 0) return a;
    PILHA *p = pilha_criar(sizeof(PENDENTE));
    if (!p) goto erro;

    uint8_t flags;
    NO *raiz = ler_no(b, tipo_chave, &flags);
    if (!raiz) goto erro;
    a->raiz = raiz;
    a->n_nos = 1;
    a->n_offsets = raiz->item.n_offsets;
    uint32_t prof_max = 1;
    if (!empilhar_filhos(p, raiz, flags, 1)) goto erro;

    PENDENTE pend;
    while (pilha_desempilhar(p, &pend)) {
        if (a->n_nos == n_nos) goto erro;
        NO *filho = ler_no(b, tipo_chave, &flags);
        if (!filho) goto erro;
        if (pend.direita) pend.pai->dir = filho;
        else pend.pai->esq = filho;
        a->n_nos++;
        a->n_offsets += filho->item.n_offsets;
        uint32_t prof = pend.profundidade + 1;
        if (prof > prof_max) prof_max = prof;
        if (!empilhar_filhos(p, filho, flags, prof)) goto erro;
    }
    /* A altura gravada na raiz tem de ser a profundidade real da arvore. */
    if (a->n_nos != n_nos || prof_max != raiz->altura) goto erro;
    pilha_apagar(&p);
    return a;
erro:
    pilha_apagar(&p);
    avl_apagar(&a);
    return NULL;
}

/* ---- validacao ---- */

typedef struct { const NO *no; uint32_t profundidade; } VISITA;

bool avl_validar(const AVL *a, char *erro, size_t tam_erro) {
    PILHA *p = pilha_criar(sizeof(VISITA));
    if (!p) { snprintf(erro, tam_erro, "sem memoria"); return false; }
    const NO *atual = a->raiz, *anterior = NULL;
    uint32_t prof = 1, prof_max = 0;
    uint64_t nos = 0, offsets = 0;
    bool ok = true;
    while (ok && (atual || !pilha_vazia(p))) {
        while (ok && atual) {
            VISITA v = {atual, prof};
            ok = pilha_empilhar(p, &v);
            atual = atual->esq;
            prof++;
        }
        if (!ok) break;
        VISITA v;
        pilha_desempilhar(p, &v);
        const NO *n = v.no;
        if (v.profundidade > prof_max) prof_max = v.profundidade;
        int he = altura(n->esq), hd = altura(n->dir);
        if (anterior && chave_comparar(&anterior->item.chave, &n->item.chave) >= 0) {
            snprintf(erro, tam_erro, "chaves fora de ordem");
            ok = false;
        } else if (n->altura != 1 + (he > hd ? he : hd)) {
            snprintf(erro, tam_erro, "altura de no inconsistente");
            ok = false;
        } else if (he - hd > 1 || hd - he > 1) {
            snprintf(erro, tam_erro, "no desbalanceado (fb = %d)", he - hd);
            ok = false;
        } else if (n->item.n_offsets == 0 || n->item.chave.tipo != a->tipo_chave) {
            snprintf(erro, tam_erro, "no sem offsets ou com tipo de chave errado");
            ok = false;
        }
        nos++;
        offsets += n->item.n_offsets;
        anterior = n;
        atual = n->dir;
        prof = v.profundidade + 1;
    }
    pilha_apagar(&p);
    if (!ok) return false;
    if (nos != a->n_nos || offsets != a->n_offsets) {
        snprintf(erro, tam_erro, "contagens divergentes");
        return false;
    }
    if (prof_max != avl_altura(a)) {
        snprintf(erro, tam_erro, "altura da raiz (%u) diferente da profundidade (%u)", avl_altura(a), prof_max);
        return false;
    }
    return true;
}

/* ---- liberacao (mesma tecnica da ABB: gira e libera, sem pilha) ---- */

void avl_apagar(AVL **a) {
    if (!a || !*a) return;
    NO *n = (*a)->raiz;
    while (n) {
        if (n->esq) {
            NO *e = n->esq;
            n->esq = e->dir;
            e->dir = n;
            n = e;
        } else {
            NO *d = n->dir;
            item_liberar(&n->item);
            free(n);
            n = d;
        }
    }
    free(*a);
    *a = NULL;
}

/* ---- adaptadores para a interface comum (arvore.h) ---- */

static void *criar_g(TIPO_CHAVE t) { return avl_criar(t); }
static bool inserir_g(void *a, const CHAVE *k, int64_t o, CONTADORES *c) { return avl_inserir(a, k, o, c); }
static const ITEM *buscar_g(const void *a, const CHAVE *k, CONTADORES *c) { return avl_buscar(a, k, c); }
static uint64_t n_nos_g(const void *a) { return avl_n_nos(a); }
static uint64_t n_offsets_g(const void *a) { return avl_n_offsets(a); }
static uint32_t altura_g(const void *a) { return avl_altura(a); }
static bool salvar_g(const void *a, FLUXO_BIN *b) { return avl_salvar(a, b); }
static void *carregar_g(FLUXO_BIN *b, TIPO_CHAVE t, uint64_t n) { return avl_carregar(b, t, n); }
static bool validar_g(const void *a, char *e, size_t t) { return avl_validar(a, e, t); }
static void apagar_g(void *a) { AVL *p = a; avl_apagar(&p); }

const ARVORE_OPS AVL_OPS = {
    ARVORE_AVL, criar_g, inserir_g, buscar_g, n_nos_g, n_offsets_g, altura_g,
    salvar_g, carregar_g, validar_g, apagar_g
};
