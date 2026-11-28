#include <stdlib.h>
#include <string.h>
#include "item.h"

/* Limite de seguranca ao ler um indice possivelmente corrompido. */
#define MAX_OFFSETS_POR_NO (1u << 30)

bool item_iniciar(ITEM *item, const CHAVE *chave, int64_t offset) {
    memset(item, 0, sizeof *item);
    if (!chave_copiar(&item->chave, chave)) return false;
    /* Comeca com 1: em colunas quase unicas (ex.: datas) a maioria dos nos
     * tem um unico offset, e a capacidade dobra quando precisar. */
    item->offsets = malloc(sizeof *item->offsets);
    if (!item->offsets) { chave_liberar(&item->chave); return false; }
    item->offsets[0] = offset;
    item->n_offsets = 1;
    item->capacidade = 1;
    return true;
}

bool item_adicionar_offset(ITEM *item, int64_t offset) {
    if (item->n_offsets == item->capacidade) {
        if (item->capacidade > UINT32_MAX / 2) return false;
        uint32_t nova = item->capacidade * 2;
        int64_t *p = realloc(item->offsets, (size_t)nova * sizeof *p);
        if (!p) return false;
        item->offsets = p;
        item->capacidade = nova;
    }
    item->offsets[item->n_offsets++] = offset;
    return true;
}

void item_liberar(ITEM *item) {
    if (!item) return;
    chave_liberar(&item->chave);
    free(item->offsets);
    item->offsets = NULL;
    item->n_offsets = item->capacidade = 0;
}

void item_escrever(FLUXO_BIN *b, const ITEM *item) {
    chave_escrever(b, &item->chave);
    bin_escrever_u32(b, item->n_offsets);
    for (uint32_t i = 0; i < item->n_offsets; i++) bin_escrever_i64(b, item->offsets[i]);
}

bool item_ler(FLUXO_BIN *b, TIPO_CHAVE tipo, bool ausente, ITEM *item) {
    memset(item, 0, sizeof *item);
    if (!chave_ler(b, tipo, ausente, &item->chave)) return false;
    uint32_t n = bin_ler_u32(b);
    if (!b->ok || n == 0 || n > MAX_OFFSETS_POR_NO) goto erro;  /* no sem offset nao existe */
    item->offsets = malloc((size_t)n * sizeof *item->offsets);
    if (!item->offsets) goto erro;
    item->capacidade = n;
    for (uint32_t i = 0; i < n; i++) item->offsets[i] = bin_ler_i64(b);
    item->n_offsets = n;
    if (!b->ok) goto erro;
    return true;
erro:
    item_liberar(item);
    return false;
}
