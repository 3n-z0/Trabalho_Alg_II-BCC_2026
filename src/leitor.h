#ifndef LEITOR_H
#define LEITOR_H
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "chave.h"

/* Leitores de dataset (--reader).
 *
 * No Projeto 1 cada leitor montava um ITEM completo de cada registro. Aqui
 * isso nao e necessario (nem desejavel: a base nao pode ir para a memoria):
 * basta saber o formato do arquivo (delimitador e colunas) e o tipo de cada
 * coluna, para converter o campo indexado em CHAVE. Cada dataset e so um
 * LEITOR_TIPO (o "esquema"), definido em leitor_nasa.c / leitor_sti.c, e um
 * unico leitor generico (este modulo) le qualquer um deles. */

typedef struct {
    const char *nome;
    TIPO_CHAVE tipo;
} COLUNA;

typedef struct {
    const char *nome;        /* valor de --reader, ex.: "nasa" */
    char delimitador;
    size_t n_colunas;
    const COLUNA *colunas;   /* na ordem do cabecalho do CSV */
} LEITOR_TIPO;

/* Esquema com esse nome, ou NULL. */
const LEITOR_TIPO *leitor_tipo(const char *nome);
/* Nomes disponiveis separados por virgula (para mensagens). */
void leitor_listar(FILE *saida);
/* Posicao da coluna no esquema, ou -1 se nao existir. */
int leitor_tipo_coluna(const LEITOR_TIPO *tipo, const char *nome_coluna);

/* ---- leitura de um arquivo ---- */

typedef struct leitor_ LEITOR;

/* Abre em modo binario ("rb", para os offsets baterem com os bytes e o CRLF
 * ser preservado) e confere se o cabecalho tem exatamente as colunas do
 * esquema. NULL se o arquivo for inacessivel ou de outro formato. */
LEITOR *leitor_abrir(const LEITOR_TIPO *tipo, const char *caminho);

/* Linha de cabecalho original (com a quebra de linha), para a saida. */
const char *leitor_cabecalho(const LEITOR *l);

/* Le o proximo registro, sequencialmente. Em *offset fica o byte em que o
 * registro comeca. Retorna 1 (lido), 0 (fim do arquivo) ou -1 (registro
 * mal formado ou erro). Os campos ficam disponiveis em leitor_campo ate a
 * proxima chamada; so um registro fica na memoria por vez. */
int leitor_proximo(LEITOR *l, int64_t *offset);
const char *leitor_campo(const LEITOR *l, size_t coluna);

/* Bytes consumidos ate agora pela leitura sequencial (cabecalho incluso) e
 * o hash FNV-1a desses bytes. Validos enquanto so leitor_proximo for usado:
 * identificam a parte do arquivo que foi indexada. */
uint64_t leitor_bytes_lidos(const LEITOR *l);
uint64_t leitor_hash_lido(const LEITOR *l);

/* Acesso direto: posiciona no offset com fseeko e le SO aquele registro.
 * *linha recebe a linha original (com a quebra; o chamador libera).
 * Retorna 1 (lido), 0 (offset no fim do arquivo) ou -1 (erro). */
int leitor_ler_em(LEITOR *l, int64_t offset, char **linha);

void leitor_fechar(LEITOR **l);

#endif
