#include "leitor_sti.h"

/* NACIONALIDADE vem vazia em alguns registros (chave ausente). TOTAL e uma
 * contagem de movimentos, comparada como inteiro (999 < 1000). */
static const COLUNA COLUNAS[] = {
    {"UF_ATENDIMENTO", CHAVE_TEXTO},
    {"TIPO",           CHAVE_TEXTO},
    {"CLASSIFICACAO",  CHAVE_TEXTO},
    {"NACIONALIDADE",  CHAVE_TEXTO},
    {"TOTAL",          CHAVE_INT}
};

const LEITOR_TIPO LEITOR_STI = {
    "sti", ';', sizeof(COLUNAS) / sizeof(COLUNAS[0]), COLUNAS
};
