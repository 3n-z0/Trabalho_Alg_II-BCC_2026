#ifndef ITEM_H
#define ITEM_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "chave.h"
#include "binario.h"

/* ITEM de um no do indice: uma chave distinta e a colecao de offsets (em
 * bytes, no arquivo de dados) de TODOS os registros com essa chave. E o que
 * as tres arvores guardam em cada no; a arvore nunca guarda a linha do CSV.
 *
 *   year = 2028  ->  offsets [104, 412]
 *
 * Os offsets entram em ordem crescente, porque a indexacao le o arquivo do
 * inicio ao fim; nenhum registro se perde por repeticao de chave. */

typedef struct {
    CHAVE chave;
    int64_t *offsets;
    uint32_t n_offsets;
    uint32_t capacidade;
} ITEM;

/* Inicia o item com uma COPIA da chave e um primeiro offset. */
bool item_iniciar(ITEM *item, const CHAVE *chave, int64_t offset);

/* Acrescenta mais um offset (chave repetida). Falso se faltar memoria. */
bool item_adicionar_offset(ITEM *item, int64_t offset);

void item_liberar(ITEM *item);

/* Grava/le a parte do no que e igual nas tres arvores:
 *   [chave (se presente)] [n_offsets: u32] [offsets: i64 cada]
 * As flags do no (filhos, ausente) e o metadado (altura/cor) sao gravados
 * antes, pela propria arvore. */
void item_escrever(FLUXO_BIN *b, const ITEM *item);
bool item_ler(FLUXO_BIN *b, TIPO_CHAVE tipo, bool ausente, ITEM *item);

#endif
