#include <stdlib.h>
#include <string.h>
#include "pilha.h"

struct pilha_ {
    unsigned char *dados;
    size_t tam_elemento;
    size_t n;
    size_t capacidade;
};

PILHA *pilha_criar(size_t tam_elemento) {
    if (tam_elemento == 0) return NULL;
    PILHA *p = malloc(sizeof *p);
    if (!p) return NULL;
    p->capacidade = 64;
    p->dados = malloc(p->capacidade * tam_elemento);
    if (!p->dados) { free(p); return NULL; }
    p->tam_elemento = tam_elemento;
    p->n = 0;
    return p;
}

bool pilha_empilhar(PILHA *p, const void *elemento) {
    if (p->n == p->capacidade) {
        if (p->capacidade > ((size_t)-1 / 2) / p->tam_elemento) return false;
        size_t nova = p->capacidade * 2;
        unsigned char *d = realloc(p->dados, nova * p->tam_elemento);
        if (!d) return false;
        p->dados = d;
        p->capacidade = nova;
    }
    memcpy(p->dados + p->n * p->tam_elemento, elemento, p->tam_elemento);
    p->n++;
    return true;
}

bool pilha_desempilhar(PILHA *p, void *elemento) {
    if (p->n == 0) return false;
    p->n--;
    memcpy(elemento, p->dados + p->n * p->tam_elemento, p->tam_elemento);
    return true;
}

bool pilha_vazia(const PILHA *p) {
    return p->n == 0;
}

void pilha_apagar(PILHA **p) {
    if (!p || !*p) return;
    free((*p)->dados);
    free(*p);
    *p = NULL;
}
