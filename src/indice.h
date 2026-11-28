#ifndef INDICE_H
#define INDICE_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "arvore.h"
#include "chave.h"

/* Arquivo de indice (.idx): persistencia fiel de uma arvore.
 *
 * Formato (inteiros little-endian; "texto16" = u16 tamanho + bytes):
 *
 *  A. cabecalho do indice
 *     magic "IDX2" | versao u16 | tipo_arvore u8 | tipo_chave u8
 *     leitor texto16 | coluna texto16 | indice_coluna u16
 *     n_nos u64 | n_offsets u64 | altura u32
 *  B. identificacao do arquivo de dados
 *     tamanho u64 | mtime i64 | tam_cabecalho u32 | hash_cabecalho u64
 *     bytes_indexados u64 | hash_indexado u64 | registros_lidos u64 | limite u64
 *  C. nos em pre-ordem (gravados pela propria arvore)
 *     [flags u8][metadado: nada (ABB), altura u8 (AVL), cor u8 (RN)]
 *     [chave][n_offsets u32][offsets i64...]
 *  D. rodape
 *     "FIM2" | checksum u64 (FNV-1a de todos os bytes anteriores)
 *
 * Nenhum ponteiro e gravado: a forma da arvore sai das flags de cada no
 * (tem esquerdo / tem direito) e da ordem pre-ordem. Os hashes usam FNV-1a. */

#define INDICE_VERSAO 1

typedef struct {
    /* A. indice */
    TIPO_ARVORE tipo_arvore;
    TIPO_CHAVE tipo_chave;
    char leitor[64];
    char coluna[128];
    uint16_t indice_coluna;
    uint64_t n_nos;
    uint64_t n_offsets;
    uint32_t altura;
    /* B. arquivo de dados */
    uint64_t tamanho_dados;
    int64_t mtime_dados;
    uint32_t tam_cabecalho;     /* bytes da linha de cabecalho do CSV */
    uint64_t hash_cabecalho;
    uint64_t bytes_indexados;   /* prefixo do arquivo lido na indexacao */
    uint64_t hash_indexado;     /* FNV-1a desse prefixo */
    uint64_t registros_lidos;
    uint64_t limite;            /* --limit usado (0 = base inteira) */
} INFO_INDICE;

/* Tamanho e data de modificacao do arquivo de dados (stat). */
bool indice_identificar_dados(const char *caminho, uint64_t *tamanho, int64_t *mtime);

/* Grava o indice. Escreve em "<caminho>.tmp" e so no fim renomeia, para uma
 * falha no meio nao deixar um indice corrompido no lugar do antigo.
 * Os campos n_nos, n_offsets e altura de info sao tirados da arvore. */
bool indice_salvar(const char *caminho, const INFO_INDICE *info, const ARVORE *arvore,
                   char *erro, size_t tam_erro);

/* Le o indice e reconstroi a arvore. Confere magic, versao, contagens,
 * altura, rodape e checksum. NULL em erro (com a causa em erro). */
ARVORE *indice_carregar(const char *caminho, INFO_INDICE *info, char *erro, size_t tam_erro);

/* Confere se o arquivo de dados ainda e o que foi indexado:
 *  - tamanho e hash do cabecalho precisam bater;
 *  - se o mtime mudou (ou se forcar_hash), recalcula o hash do prefixo
 *    indexado e exige que bata (le o arquivo em sequencia, sem guardar nada).
 * Em *hash_conferido diz se o hash completo foi recalculado. */
bool indice_conferir_dados(const INFO_INDICE *info, const char *caminho_dados, bool forcar_hash,
                           bool *hash_conferido, char *erro, size_t tam_erro);

#endif
