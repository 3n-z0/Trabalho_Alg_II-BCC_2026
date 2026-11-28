#ifndef AVL_H
#define AVL_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "arvore.h"

/* TAD Arvore AVL: ABB em que, em todo no, as alturas das subarvores
 * esquerda e direita diferem de no maximo 1 (fator de balanceamento
 * fb = h(esq) - h(dir) em {-1, 0, +1}).
 *
 * Cada no guarda a propria ALTURA (folha = 1); o fator de balanceamento e
 * calculado a partir das alturas dos filhos. Na insercao, desce-se
 * iterativamente guardando o caminho; depois sobe-se por ele atualizando as
 * alturas. No primeiro no desbalanceado aplica-se a rotacao simples (casos
 * LL e RR) ou dupla (LR e RL, contada como 2 rotacoes) e a subida para:
 * depois da rotacao a subarvore volta a altura que tinha antes da insercao.
 * Tambem para quando uma altura nao muda. A altura da AVL e no maximo
 * ~1,44 log2(n), entao o caminho cabe num vetor fixo. */

typedef struct avl_ AVL;

AVL *avl_criar(TIPO_CHAVE tipo_chave);
bool avl_inserir(AVL *a, const CHAVE *chave, int64_t offset, CONTADORES *c);
const ITEM *avl_buscar(const AVL *a, const CHAVE *chave, CONTADORES *c);
uint64_t avl_n_nos(const AVL *a);
uint64_t avl_n_offsets(const AVL *a);
uint32_t avl_altura(const AVL *a);

/* Pre-ordem, por no: [flags: u8][altura: u8][ITEM]. */
bool avl_salvar(const AVL *a, FLUXO_BIN *b);
AVL *avl_carregar(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint64_t n_nos);

/* Confere ordem, contagens, altura de cada no e |fb| <= 1 em todos. */
bool avl_validar(const AVL *a, char *erro, size_t tam_erro);
void avl_apagar(AVL **a);

/* Esta arvore na interface comum (arvore.h), registrada em arvore.c. */
extern const ARVORE_OPS AVL_OPS;

#endif
