#include <stdio.h>
#include <stdlib.h>
#include "rn.h"
#include "pilha.h"

typedef enum { VERMELHO = 0, PRETO = 1 } COR;

typedef struct no_rn {
    ITEM item;
    struct no_rn *esq, *dir, *pai;
    uint8_t cor;
} NO;

struct rn_ {
    NO *raiz;
    TIPO_CHAVE tipo_chave;
    uint64_t n_nos;
    uint64_t n_offsets;
    /* Altura medida por ultimo. Rotacoes mudam profundidades, entao ela nao
     * e mantida na insercao: um no novo so invalida o valor guardado, e
     * rn_altura recalcula (O(n)) uma unica vez quando for pedida. Assim o
     * percurso nao cai dentro de SAVE_INDEX_MS nem se repete. */
    uint32_t altura;
    bool altura_valida;
};

RN *rn_criar(TIPO_CHAVE tipo_chave) {
    RN *a = calloc(1, sizeof *a);
    if (a) a->tipo_chave = tipo_chave;
    return a;
}

static NO *no_criar(const CHAVE *chave, int64_t offset, NO *pai) {
    NO *n = malloc(sizeof *n);
    if (!n) return NULL;
    if (!item_iniciar(&n->item, chave, offset)) { free(n); return NULL; }
    n->esq = n->dir = NULL;
    n->pai = pai;
    n->cor = VERMELHO;
    return n;
}

static COR cor(const NO *n) { return n ? (COR)n->cor : PRETO; }   /* NULL e preto */

/* Muda a cor e conta, so se a cor realmente mudar. */
static void pintar(NO *n, COR nova, CONTADORES *c) {
    if (n->cor != nova) {
        n->cor = (uint8_t)nova;
        c->recoloracoes++;
    }
}

/* ---- rotacoes (com ajuste dos ponteiros de pai) ---- */

/* Poe "novo" no lugar de "velho" como filho do pai de "velho" (ou raiz). */
static void trocar_no_pai(RN *a, NO *velho, NO *novo) {
    novo->pai = velho->pai;
    if (!velho->pai) a->raiz = novo;
    else if (velho == velho->pai->esq) velho->pai->esq = novo;
    else velho->pai->dir = novo;
}

/*    x                 y
 *   / \               / \
 *  A   y     ->      x   C
 *     / \           / \
 *    B   C         A   B        */
static void rotacao_esquerda(RN *a, NO *x, CONTADORES *c) {
    NO *y = x->dir;
    x->dir = y->esq;
    if (y->esq) y->esq->pai = x;
    trocar_no_pai(a, x, y);
    y->esq = x;
    x->pai = y;
    c->rotacoes++;
}

/* Espelho da anterior. */
static void rotacao_direita(RN *a, NO *x, CONTADORES *c) {
    NO *y = x->esq;
    x->esq = y->dir;
    if (y->dir) y->dir->pai = x;
    trocar_no_pai(a, x, y);
    y->dir = x;
    x->pai = y;
    c->rotacoes++;
}

/* ---- insercao e busca ---- */

/* Restaura as propriedades depois de inserir o no vermelho z. */
static void corrigir_insercao(RN *a, NO *z, CONTADORES *c) {
    while (cor(z->pai) == VERMELHO) {
        NO *p = z->pai;
        NO *g = p->pai;          /* existe: p e vermelho, logo nao e a raiz */
        if (p == g->esq) {
            NO *tio = g->dir;
            if (cor(tio) == VERMELHO) {          /* caso 1 */
                pintar(p, PRETO, c);
                pintar(tio, PRETO, c);
                pintar(g, VERMELHO, c);
                z = g;
            } else {
                if (z == p->dir) {               /* caso 2: zigue-zague */
                    z = p;
                    rotacao_esquerda(a, z, c);
                    p = z->pai;
                }
                pintar(p, PRETO, c);             /* caso 3: em linha */
                pintar(g, VERMELHO, c);
                rotacao_direita(a, g, c);
            }
        } else {                                 /* espelho: pai e filho direito */
            NO *tio = g->esq;
            if (cor(tio) == VERMELHO) {
                pintar(p, PRETO, c);
                pintar(tio, PRETO, c);
                pintar(g, VERMELHO, c);
                z = g;
            } else {
                if (z == p->esq) {
                    z = p;
                    rotacao_direita(a, z, c);
                    p = z->pai;
                }
                pintar(p, PRETO, c);
                pintar(g, VERMELHO, c);
                rotacao_esquerda(a, g, c);
            }
        }
    }
    pintar(a->raiz, PRETO, c);
}

bool rn_inserir(RN *a, const CHAVE *chave, int64_t offset, CONTADORES *c) {
    NO *pai = NULL, *x = a->raiz;
    int r = 0;
    while (x) {
        c->comparacoes++;
        r = chave_comparar(chave, &x->item.chave);
        if (r == 0) {
            /* Chave repetida: so mais um offset; nem cor nem forma mudam. */
            if (!item_adicionar_offset(&x->item, offset)) return false;
            a->n_offsets++;
            return true;
        }
        pai = x;
        x = r < 0 ? x->esq : x->dir;
    }
    NO *z = no_criar(chave, offset, pai);
    if (!z) return false;
    if (!pai) a->raiz = z;
    else if (r < 0) pai->esq = z;
    else pai->dir = z;
    a->n_nos++;
    a->n_offsets++;
    a->altura_valida = false;
    corrigir_insercao(a, z, c);
    return true;
}

const ITEM *rn_buscar(const RN *a, const CHAVE *chave, CONTADORES *c) {
    const NO *n = a->raiz;
    while (n) {
        c->comparacoes++;
        int r = chave_comparar(chave, &n->item.chave);
        if (r == 0) return &n->item;
        n = r < 0 ? n->esq : n->dir;
    }
    return NULL;
}

uint64_t rn_n_nos(const RN *a)     { return a->n_nos; }
uint64_t rn_n_offsets(const RN *a) { return a->n_offsets; }

typedef struct { const NO *no; uint32_t profundidade; uint32_t pretos; } VISITA;

/* Profundidade maxima, percorrendo a arvore inteira. */
static uint32_t medir_altura(const RN *a) {
    if (!a->raiz) return 0;
    PILHA *p = pilha_criar(sizeof(VISITA));
    if (!p) return 0;
    VISITA v = {a->raiz, 1, 0};
    uint32_t h = 0;
    bool ok = pilha_empilhar(p, &v);
    while (ok && pilha_desempilhar(p, &v)) {
        if (v.profundidade > h) h = v.profundidade;
        VISITA e = {v.no->esq, v.profundidade + 1, 0}, d = {v.no->dir, v.profundidade + 1, 0};
        if (e.no) ok = ok && pilha_empilhar(p, &e);
        if (d.no) ok = ok && pilha_empilhar(p, &d);
    }
    pilha_apagar(&p);
    return ok ? h : 0;
}

uint32_t rn_altura(const RN *a) {
    if (!a->altura_valida) {
        /* So o cache muda: a arvore em si continua intacta. */
        RN *m = (RN *)a;
        m->altura = medir_altura(a);
        m->altura_valida = true;
    }
    return a->altura;
}

/* ---- persistencia ---- */

static void escrever_no(FLUXO_BIN *b, const NO *n) {
    uint8_t flags = (n->esq ? NO_FLAG_ESQ : 0) | (n->dir ? NO_FLAG_DIR : 0) |
                    (n->item.chave.ausente ? NO_FLAG_AUSENTE : 0);
    bin_escrever_u8(b, flags);
    bin_escrever_u8(b, n->cor);        /* metadado da rubro-negra */
    item_escrever(b, &n->item);
}

bool rn_salvar(const RN *a, FLUXO_BIN *b) {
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
    uint32_t profundidade;  /* do pai */
} PENDENTE;

static NO *ler_no(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint8_t *flags) {
    *flags = bin_ler_u8(b);
    uint8_t c = bin_ler_u8(b);
    if (!b->ok || (*flags & ~NO_FLAGS_VALIDAS) || c > PRETO) return NULL;
    NO *n = malloc(sizeof *n);
    if (!n) return NULL;
    if (!item_ler(b, tipo_chave, (*flags & NO_FLAG_AUSENTE) != 0, &n->item)) { free(n); return NULL; }
    n->esq = n->dir = n->pai = NULL;
    n->cor = c;          /* vem do arquivo: nao e recalculada */
    return n;
}

static bool empilhar_filhos(PILHA *p, NO *n, uint8_t flags, uint32_t profundidade) {
    PENDENTE dir = {n, true, profundidade}, esq = {n, false, profundidade};
    if ((flags & NO_FLAG_DIR) && !pilha_empilhar(p, &dir)) return false;
    if ((flags & NO_FLAG_ESQ) && !pilha_empilhar(p, &esq)) return false;
    return true;
}

RN *rn_carregar(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint64_t n_nos) {
    RN *a = rn_criar(tipo_chave);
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
        if (a->n_nos == n_nos) goto erro;
        NO *filho = ler_no(b, tipo_chave, &flags);
        if (!filho) goto erro;
        /* Os dois sentidos da ligacao sao refeitos aqui. */
        if (pend.direita) pend.pai->dir = filho;
        else pend.pai->esq = filho;
        filho->pai = pend.pai;
        a->n_nos++;
        a->n_offsets += filho->item.n_offsets;
        uint32_t prof = pend.profundidade + 1;
        if (prof > a->altura) a->altura = prof;
        if (!empilhar_filhos(p, filho, flags, prof)) goto erro;
    }
    if (a->n_nos != n_nos) goto erro;
    a->altura_valida = true;
    pilha_apagar(&p);
    return a;
erro:
    pilha_apagar(&p);
    rn_apagar(&a);
    return NULL;
}

/* ---- validacao ---- */

bool rn_validar(const RN *a, char *erro, size_t tam_erro) {
    if (a->raiz && (a->raiz->cor != PRETO || a->raiz->pai)) {
        snprintf(erro, tam_erro, "raiz vermelha ou com pai");
        return false;
    }
    PILHA *p = pilha_criar(sizeof(VISITA));
    if (!p) { snprintf(erro, tam_erro, "sem memoria"); return false; }

    /* Em-ordem iterativa; cada visita leva quantos pretos ha da raiz ate o no
     * (inclusive). Em cada filho NULL termina um caminho: todos os caminhos
     * devem ter a mesma contagem de pretos (propriedade 5). */
    const NO *atual = a->raiz, *anterior = NULL;
    uint32_t pretos = 0;
    int64_t altura_negra = -1;
    uint64_t nos = 0, offsets = 0;
    bool ok = true;
    while (ok && (atual || !pilha_vazia(p))) {
        while (ok && atual) {
            pretos += atual->cor == PRETO;
            VISITA v = {atual, 0, pretos};
            ok = pilha_empilhar(p, &v);
            atual = atual->esq;
        }
        if (!ok) break;
        VISITA v;
        pilha_desempilhar(p, &v);
        const NO *n = v.no;
        if ((!n->esq || !n->dir)) {
            if (altura_negra < 0) altura_negra = v.pretos;
            else if (altura_negra != (int64_t)v.pretos) {
                snprintf(erro, tam_erro, "caminhos com quantidades diferentes de nos pretos");
                ok = false;
            }
        }
        if (anterior && chave_comparar(&anterior->item.chave, &n->item.chave) >= 0) {
            snprintf(erro, tam_erro, "chaves fora de ordem");
            ok = false;
        } else if (n->cor == VERMELHO && (cor(n->esq) == VERMELHO || cor(n->dir) == VERMELHO)) {
            snprintf(erro, tam_erro, "no vermelho com filho vermelho");
            ok = false;
        } else if ((n->esq && n->esq->pai != n) || (n->dir && n->dir->pai != n)) {
            snprintf(erro, tam_erro, "ponteiro de pai inconsistente");
            ok = false;
        } else if (n->item.n_offsets == 0 || n->item.chave.tipo != a->tipo_chave) {
            snprintf(erro, tam_erro, "no sem offsets ou com tipo de chave errado");
            ok = false;
        }
        nos++;
        offsets += n->item.n_offsets;
        anterior = n;
        atual = n->dir;
        pretos = v.pretos;
    }
    pilha_apagar(&p);
    if (!ok) return false;
    if (nos != a->n_nos || offsets != a->n_offsets) {
        snprintf(erro, tam_erro, "contagens divergentes");
        return false;
    }
    if (a->altura_valida && a->altura != medir_altura(a)) {
        snprintf(erro, tam_erro, "altura guardada desatualizada");
        return false;
    }
    return true;
}

/* ---- liberacao (gira e libera, sem pilha; os ponteiros de pai sao
 * ignorados porque todos os nos serao liberados) ---- */

void rn_apagar(RN **a) {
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

static void *criar_g(TIPO_CHAVE t) { return rn_criar(t); }
static bool inserir_g(void *a, const CHAVE *k, int64_t o, CONTADORES *c) { return rn_inserir(a, k, o, c); }
static const ITEM *buscar_g(const void *a, const CHAVE *k, CONTADORES *c) { return rn_buscar(a, k, c); }
static uint64_t n_nos_g(const void *a) { return rn_n_nos(a); }
static uint64_t n_offsets_g(const void *a) { return rn_n_offsets(a); }
static uint32_t altura_g(const void *a) { return rn_altura(a); }
static bool salvar_g(const void *a, FLUXO_BIN *b) { return rn_salvar(a, b); }
static void *carregar_g(FLUXO_BIN *b, TIPO_CHAVE t, uint64_t n) { return rn_carregar(b, t, n); }
static bool validar_g(const void *a, char *e, size_t t) { return rn_validar(a, e, t); }
static void apagar_g(void *a) { RN *p = a; rn_apagar(&p); }

const ARVORE_OPS RN_OPS = {
    ARVORE_RN, criar_g, inserir_g, buscar_g, n_nos_g, n_offsets_g, altura_g,
    salvar_g, carregar_g, validar_g, apagar_g
};
