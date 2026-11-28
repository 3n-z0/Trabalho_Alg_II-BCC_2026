#include <stdlib.h>
#include <string.h>
#include "arvore.h"
#include "abb.h"
#include "avl.h"
#include "rn.h"

static const char *NOMES[QTD_TIPOS_ARVORE] = {"abb", "avl", "rubro_negra"};

/* Tabela de operacoes de cada arvore, na ordem de TIPO_ARVORE.
 * NULL = ainda nao implementada. */
static const ARVORE_OPS *const OPS[QTD_TIPOS_ARVORE] = {
    &ABB_OPS,
    &AVL_OPS,
    &RN_OPS
};

struct arvore_ {
    const ARVORE_OPS *ops;
    void *impl;               /* struct propria da arvore (ABB, AVL ou RN) */
    TIPO_CHAVE tipo_chave;
    CONTADORES contadores;
};

const char *arvore_tipo_nome(TIPO_ARVORE tipo) {
    return (unsigned)tipo < QTD_TIPOS_ARVORE ? NOMES[tipo] : "desconhecida";
}

int arvore_tipo_de_nome(const char *nome, TIPO_ARVORE *tipo) {
    if (!nome) return 0;
    for (int i = 0; i < QTD_TIPOS_ARVORE; i++) {
        if (!strcmp(nome, NOMES[i])) { *tipo = (TIPO_ARVORE)i; return 1; }
    }
    return 0;
}

bool arvore_implementada(TIPO_ARVORE tipo) {
    return (unsigned)tipo < QTD_TIPOS_ARVORE && OPS[tipo] != NULL;
}

/* Envolve a struct de uma arvore ja criada/carregada. */
static ARVORE *envolver(const ARVORE_OPS *ops, void *impl, TIPO_CHAVE tipo_chave) {
    if (!impl) return NULL;
    ARVORE *a = calloc(1, sizeof *a);
    if (!a) { ops->apagar(impl); return NULL; }
    a->ops = ops;
    a->impl = impl;
    a->tipo_chave = tipo_chave;
    return a;
}

ARVORE *arvore_criar(TIPO_ARVORE tipo, TIPO_CHAVE tipo_chave) {
    if (!arvore_implementada(tipo)) return NULL;
    return envolver(OPS[tipo], OPS[tipo]->criar(tipo_chave), tipo_chave);
}

bool arvore_inserir(ARVORE *a, const CHAVE *chave, int64_t offset) {
    if (!a || !chave || chave->tipo != a->tipo_chave) return false;
    return a->ops->inserir(a->impl, chave, offset, &a->contadores);
}

const ITEM *arvore_buscar(ARVORE *a, const CHAVE *chave) {
    if (!a || !chave || chave->tipo != a->tipo_chave) return NULL;
    return a->ops->buscar(a->impl, chave, &a->contadores);
}

TIPO_ARVORE arvore_tipo(const ARVORE *a)      { return a->ops->tipo; }
TIPO_CHAVE arvore_tipo_chave(const ARVORE *a) { return a->tipo_chave; }
uint64_t arvore_n_nos(const ARVORE *a)        { return a->ops->n_nos(a->impl); }
uint64_t arvore_n_offsets(const ARVORE *a)    { return a->ops->n_offsets(a->impl); }
uint32_t arvore_altura(const ARVORE *a)       { return a->ops->altura(a->impl); }
CONTADORES arvore_contadores(const ARVORE *a) { return a->contadores; }

void arvore_zerar_contadores(ARVORE *a) {
    memset(&a->contadores, 0, sizeof a->contadores);
}

bool arvore_salvar_nos(const ARVORE *a, FLUXO_BIN *b) {
    return a && a->ops->salvar(a->impl, b);
}

ARVORE *arvore_carregar_nos(TIPO_ARVORE tipo, TIPO_CHAVE tipo_chave, uint64_t n_nos, FLUXO_BIN *b) {
    if (!arvore_implementada(tipo)) return NULL;
    return envolver(OPS[tipo], OPS[tipo]->carregar(b, tipo_chave, n_nos), tipo_chave);
}

bool arvore_validar(const ARVORE *a, char *erro, size_t tam_erro) {
    return a && a->ops->validar(a->impl, erro, tam_erro);
}

void arvore_apagar(ARVORE **a) {
    if (!a || !*a) return;
    (*a)->ops->apagar((*a)->impl);
    free(*a);
    *a = NULL;
}
