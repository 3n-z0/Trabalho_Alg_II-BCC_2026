#include <stdio.h>
#include <stdlib.h>
#include "abb.h"
#include "pilha.h"

typedef struct no_abb {
    ITEM item;
    struct no_abb *esq, *dir;
} NO;

struct abb_ {
    NO *raiz;
    TIPO_CHAVE tipo_chave;
    uint64_t n_nos;
    uint64_t n_offsets;
    uint32_t altura;     /* maior profundidade ja alcancada (raiz = 1) */
};

ABB *abb_criar(TIPO_CHAVE tipo_chave) {
    ABB *a = calloc(1, sizeof *a);
    if (a) a->tipo_chave = tipo_chave;
    return a;
}

static NO *no_criar(const CHAVE *chave, int64_t offset) {
    NO *n = malloc(sizeof *n);
    if (!n) return NULL;
    if (!item_iniciar(&n->item, chave, offset)) { free(n); return NULL; }
    n->esq = n->dir = NULL;
    return n;
}

/* ---- insercao e busca ---- */

bool abb_inserir(ABB *a, const CHAVE *chave, int64_t offset, CONTADORES *c) {
    /* "lugar" aponta para o campo (raiz, esq ou dir) onde a chave deve ficar;
     * quando ele for NULL, e ali que o novo no entra. */
    NO **lugar = &a->raiz;
    uint32_t profundidade = 1;
    while (*lugar) {
        c->comparacoes++;
        int r = chave_comparar(chave, &(*lugar)->item.chave);
        if (r == 0) {
            /* Chave repetida: mesmo no, mais um offset. */
            if (!item_adicionar_offset(&(*lugar)->item, offset)) return false;
            a->n_offsets++;
            return true;
        }
        lugar = r < 0 ? &(*lugar)->esq : &(*lugar)->dir;
        profundidade++;
    }
    NO *novo = no_criar(chave, offset);
    if (!novo) return false;
    *lugar = novo;
    a->n_nos++;
    a->n_offsets++;
    if (profundidade > a->altura) a->altura = profundidade;
    return true;
}

const ITEM *abb_buscar(const ABB *a, const CHAVE *chave, CONTADORES *c) {
    const NO *n = a->raiz;
    while (n) {
        c->comparacoes++;
        int r = chave_comparar(chave, &n->item.chave);
        if (r == 0) return &n->item;
        n = r < 0 ? n->esq : n->dir;
    }
    return NULL;
}

uint64_t abb_n_nos(const ABB *a)     { return a->n_nos; }
uint64_t abb_n_offsets(const ABB *a) { return a->n_offsets; }
uint32_t abb_altura(const ABB *a)    { return a->altura; }

/* ---- persistencia ---- */

static void escrever_no(FLUXO_BIN *b, const NO *n) {
    uint8_t flags = (n->esq ? NO_FLAG_ESQ : 0) | (n->dir ? NO_FLAG_DIR : 0) |
                    (n->item.chave.ausente ? NO_FLAG_AUSENTE : 0);
    bin_escrever_u8(b, flags);
    item_escrever(b, &n->item);
}

bool abb_salvar(const ABB *a, FLUXO_BIN *b) {
    if (!a->raiz) return b->ok;
    PILHA *p = pilha_criar(sizeof(NO *));
    if (!p) return false;
    bool ok = pilha_empilhar(p, &a->raiz);
    NO *n;
    /* Pre-ordem: grava o no; empilha o direito antes do esquerdo para o
     * esquerdo (e toda a sua subarvore) sair primeiro. */
    while (ok && b->ok && pilha_desempilhar(p, &n)) {
        escrever_no(b, n);
        if (n->dir) ok = ok && pilha_empilhar(p, &n->dir);
        if (n->esq) ok = ok && pilha_empilhar(p, &n->esq);
    }
    pilha_apagar(&p);
    return ok && b->ok;
}

/* Um no lido do arquivo que ainda espera filhos: o proximo no do arquivo
 * vai para o lado indicado deste pai. */
typedef struct {
    NO *pai;
    bool direita;
    uint32_t profundidade;  /* do pai */
} PENDENTE;

static NO *ler_no(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint8_t *flags) {
    *flags = bin_ler_u8(b);
    if (!b->ok || (*flags & ~NO_FLAGS_VALIDAS)) return NULL;
    NO *n = malloc(sizeof *n);
    if (!n) return NULL;
    if (!item_ler(b, tipo_chave, (*flags & NO_FLAG_AUSENTE) != 0, &n->item)) { free(n); return NULL; }
    n->esq = n->dir = NULL;
    return n;
}

static bool empilhar_filhos(PILHA *p, NO *n, uint8_t flags, uint32_t profundidade) {
    PENDENTE dir = {n, true, profundidade}, esq = {n, false, profundidade};
    /* Mesma ordem da gravacao: o esquerdo sai primeiro. */
    if ((flags & NO_FLAG_DIR) && !pilha_empilhar(p, &dir)) return false;
    if ((flags & NO_FLAG_ESQ) && !pilha_empilhar(p, &esq)) return false;
    return true;
}

ABB *abb_carregar(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint64_t n_nos) {
    ABB *a = abb_criar(tipo_chave);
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
    a->altura = 1;
    if (!empilhar_filhos(p, raiz, flags, 1)) goto erro;

    PENDENTE pend;
    while (pilha_desempilhar(p, &pend)) {
        if (a->n_nos == n_nos) goto erro;            /* mais nos do que o cabecalho diz */
        NO *filho = ler_no(b, tipo_chave, &flags);
        if (!filho) goto erro;
        /* Aqui nascem os ponteiros novos: nenhum endereco vem do arquivo. */
        if (pend.direita) pend.pai->dir = filho;
        else pend.pai->esq = filho;
        a->n_nos++;
        a->n_offsets += filho->item.n_offsets;
        uint32_t prof = pend.profundidade + 1;
        if (prof > a->altura) a->altura = prof;
        if (!empilhar_filhos(p, filho, flags, prof)) goto erro;
    }
    if (a->n_nos != n_nos) goto erro;                /* menos nos do que o cabecalho diz */
    pilha_apagar(&p);
    return a;
erro:
    pilha_apagar(&p);
    abb_apagar(&a);
    return NULL;
}

/* ---- validacao ---- */

typedef struct { const NO *no; uint32_t profundidade; } VISITA;

bool abb_validar(const ABB *a, char *erro, size_t tam_erro) {
    PILHA *p = pilha_criar(sizeof(VISITA));
    if (!p) { snprintf(erro, tam_erro, "sem memoria"); return false; }
    const NO *atual = a->raiz, *anterior = NULL;
    uint32_t prof = 1, altura = 0;
    uint64_t nos = 0, offsets = 0;
    bool ok = true;
    /* Em-ordem iterativa: as chaves devem sair estritamente crescentes. */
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
        if (v.profundidade > altura) altura = v.profundidade;
        if (anterior && chave_comparar(&anterior->item.chave, &v.no->item.chave) >= 0) {
            snprintf(erro, tam_erro, "chaves fora de ordem");
            ok = false;
        } else if (v.no->item.n_offsets == 0 || v.no->item.chave.tipo != a->tipo_chave) {
            snprintf(erro, tam_erro, "no sem offsets ou com tipo de chave errado");
            ok = false;
        }
        nos++;
        offsets += v.no->item.n_offsets;
        anterior = v.no;
        atual = v.no->dir;
        prof = v.profundidade + 1;
    }
    pilha_apagar(&p);
    if (!ok) return false;
    if (nos != a->n_nos || offsets != a->n_offsets) {
        snprintf(erro, tam_erro, "contagens divergentes (nos %llu/%llu, offsets %llu/%llu)",
                 (unsigned long long)nos, (unsigned long long)a->n_nos,
                 (unsigned long long)offsets, (unsigned long long)a->n_offsets);
        return false;
    }
    if (altura != a->altura) {
        snprintf(erro, tam_erro, "altura divergente (%u calculada, %u guardada)", altura, a->altura);
        return false;
    }
    return true;
}

/* ---- liberacao ---- */

void abb_apagar(ABB **a) {
    if (!a || !*a) return;
    /* Sem recursao e sem pilha: enquanto a raiz tem filho esquerdo, gira para
     * a direita (o filho sobe); quando nao tem, libera a raiz e desce para a
     * direita. Cada no e liberado uma vez, em O(n). */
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

static void *criar_g(TIPO_CHAVE t) { return abb_criar(t); }
static bool inserir_g(void *a, const CHAVE *k, int64_t o, CONTADORES *c) { return abb_inserir(a, k, o, c); }
static const ITEM *buscar_g(const void *a, const CHAVE *k, CONTADORES *c) { return abb_buscar(a, k, c); }
static uint64_t n_nos_g(const void *a) { return abb_n_nos(a); }
static uint64_t n_offsets_g(const void *a) { return abb_n_offsets(a); }
static uint32_t altura_g(const void *a) { return abb_altura(a); }
static bool salvar_g(const void *a, FLUXO_BIN *b) { return abb_salvar(a, b); }
static void *carregar_g(FLUXO_BIN *b, TIPO_CHAVE t, uint64_t n) { return abb_carregar(b, t, n); }
static bool validar_g(const void *a, char *e, size_t t) { return abb_validar(a, e, t); }
static void apagar_g(void *a) { ABB *p = a; abb_apagar(&p); }

const ARVORE_OPS ABB_OPS = {
    ARVORE_ABB, criar_g, inserir_g, buscar_g, n_nos_g, n_offsets_g, altura_g,
    salvar_g, carregar_g, validar_g, apagar_g
};
