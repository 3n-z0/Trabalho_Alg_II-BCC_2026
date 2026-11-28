#ifndef ABB_H
#define ABB_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "arvore.h"

/* TAD Arvore Binaria de Busca, sem balanceamento.
 *
 * Um no por chave distinta, com a colecao de offsets (ITEM). Insercao e
 * busca sao ITERATIVAS: com chaves que chegam ordenadas a ABB degenera em
 * uma lista (altura = numero de chaves), e a recursao estouraria a pilha.
 * A altura e mantida durante a insercao (profundidade do no inserido), sem
 * percorrer a arvore. Rotacoes e recoloracoes sao sempre 0. */

typedef struct abb_ ABB;

ABB *abb_criar(TIPO_CHAVE tipo_chave);
bool abb_inserir(ABB *a, const CHAVE *chave, int64_t offset, CONTADORES *c);
const ITEM *abb_buscar(const ABB *a, const CHAVE *chave, CONTADORES *c);
uint64_t abb_n_nos(const ABB *a);
uint64_t abb_n_offsets(const ABB *a);
uint32_t abb_altura(const ABB *a);

/* Pre-ordem, por no: [flags: u8][ITEM] (a ABB nao tem metadado). */
bool abb_salvar(const ABB *a, FLUXO_BIN *b);
ABB *abb_carregar(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint64_t n_nos);

/* Confere ordem estrita (em-ordem crescente), contagens e altura. */
bool abb_validar(const ABB *a, char *erro, size_t tam_erro);
void abb_apagar(ABB **a);

/* Esta arvore na interface comum (arvore.h), registrada em arvore.c. */
extern const ARVORE_OPS ABB_OPS;

#endif
