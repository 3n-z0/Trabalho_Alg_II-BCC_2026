#ifndef BINARIO_H
#define BINARIO_H
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* E/S binaria do arquivo de indice.
 *
 * Todos os inteiros sao gravados em little-endian e com tamanho fixo,
 * campo a campo (nunca fwrite de uma struct inteira: o padding e a ordem
 * dos bytes mudariam entre maquinas). O fluxo acumula um hash FNV-1a de
 * todos os bytes gravados/lidos, usado como checksum no rodape do indice.
 *
 * O erro e "pegajoso": depois da primeira falha, as escritas viram no-op e
 * as leituras devolvem 0. Assim o chamador confere b->ok uma vez so, ao fim
 * de um bloco, em vez de testar cada campo. */

#define FNV_INICIO 0xcbf29ce484222325ULL

/* Acumula os bytes em um hash FNV-1a de 64 bits (comece com FNV_INICIO). */
uint64_t fnv1a(uint64_t hash, const void *dados, size_t n);

typedef struct {
    FILE *arquivo;
    uint64_t hash;  /* FNV-1a dos bytes que passaram pelo fluxo */
    bool ok;        /* falso apos o primeiro erro de E/S */
} FLUXO_BIN;

void bin_iniciar(FLUXO_BIN *b, FILE *arquivo);

void bin_escrever_u8(FLUXO_BIN *b, uint8_t v);
void bin_escrever_u16(FLUXO_BIN *b, uint16_t v);
void bin_escrever_u32(FLUXO_BIN *b, uint32_t v);
void bin_escrever_u64(FLUXO_BIN *b, uint64_t v);
void bin_escrever_i64(FLUXO_BIN *b, int64_t v);
void bin_escrever_f64(FLUXO_BIN *b, double v);   /* os 8 bytes IEEE-754 exatos */
void bin_escrever_bytes(FLUXO_BIN *b, const void *dados, size_t n);

uint8_t  bin_ler_u8(FLUXO_BIN *b);
uint16_t bin_ler_u16(FLUXO_BIN *b);
uint32_t bin_ler_u32(FLUXO_BIN *b);
uint64_t bin_ler_u64(FLUXO_BIN *b);
int64_t  bin_ler_i64(FLUXO_BIN *b);
double   bin_ler_f64(FLUXO_BIN *b);
void     bin_ler_bytes(FLUXO_BIN *b, void *dados, size_t n);

/* Texto curto (nomes de leitor/coluna): u16 com o tamanho + bytes, sem '\0'. */
void bin_escrever_texto16(FLUXO_BIN *b, const char *s);
/* Le um texto gravado por bin_escrever_texto16; devolve string alocada
 * (o chamador libera) ou NULL em erro. */
char *bin_ler_texto16(FLUXO_BIN *b);

#endif
