#ifndef RN_H
#define RN_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "arvore.h"

/* TAD Arvore Rubro-Negra tradicional (Cormen et al., "Algoritmos", cap. 13;
 * equivalente a uma arvore 2-3-4). Propriedades mantidas:
 *   1. todo no e vermelho ou preto;
 *   2. a raiz e preta;
 *   3. as folhas nulas (NULL) contam como pretas;
 *   4. um no vermelho nao tem filho vermelho;
 *   5. todo caminho de um no ate as folhas nulas tem o mesmo numero de
 *      nos pretos (altura negra).
 * Dai a altura <= 2 log2(n + 1).
 *
 * Insercao iterativa: o novo no entra vermelho como numa ABB e a correcao
 * sobe pela arvore (por isso cada no guarda o ponteiro para o PAI):
 *   - caso 1, tio vermelho: pai e tio ficam pretos, avo fica vermelho e a
 *     correcao continua a partir do avo (so recoloracao);
 *   - caso 2, tio preto e no "em zigue-zague": rotacao no pai, vira caso 3;
 *   - caso 3, tio preto e no "em linha": pai fica preto, avo vermelho e
 *     rotacao no avo. Termina.
 * Logo, no maximo 2 rotacoes por insercao. Ao fim a raiz e pintada de preto.
 * RECOLORS conta so mudancas efetivas: o no novo ja nasce vermelho (nao
 * conta), e pintar de preto uma raiz ja preta nao conta. */

typedef struct rn_ RN;

RN *rn_criar(TIPO_CHAVE tipo_chave);
bool rn_inserir(RN *a, const CHAVE *chave, int64_t offset, CONTADORES *c);
const ITEM *rn_buscar(const RN *a, const CHAVE *chave, CONTADORES *c);
uint64_t rn_n_nos(const RN *a);
uint64_t rn_n_offsets(const RN *a);
/* Rotacoes mudam profundidades, entao a altura nao e mantida a cada
 * insercao: e medida percorrendo a arvore (O(n)) na primeira vez que for
 * pedida depois de uma insercao e guardada ate a proxima. */
uint32_t rn_altura(const RN *a);

/* Pre-ordem, por no: [flags: u8][cor: u8 (0 vermelho, 1 preto)][ITEM].
 * O ponteiro para o pai e refeito no carregamento. */
bool rn_salvar(const RN *a, FLUXO_BIN *b);
RN *rn_carregar(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint64_t n_nos);

/* Confere ordem, contagens, ponteiros de pai e as propriedades 2, 4 e 5. */
bool rn_validar(const RN *a, char *erro, size_t tam_erro);
void rn_apagar(RN **a);

/* Esta arvore na interface comum (arvore.h), registrada em arvore.c. */
extern const ARVORE_OPS RN_OPS;

#endif
