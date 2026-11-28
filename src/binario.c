#include <stdlib.h>
#include <string.h>
#include "binario.h"

#define FNV_PRIMO 0x100000001b3ULL

uint64_t fnv1a(uint64_t hash, const void *dados, size_t n) {
    const uint8_t *p = dados;
    for (size_t i = 0; i < n; i++) {
        hash ^= p[i];
        hash *= FNV_PRIMO;
    }
    return hash;
}

void bin_iniciar(FLUXO_BIN *b, FILE *arquivo) {
    b->arquivo = arquivo;
    b->hash = FNV_INICIO;
    b->ok = arquivo != NULL;
}

/* ---- escrita ---- */

void bin_escrever_bytes(FLUXO_BIN *b, const void *dados, size_t n) {
    if (!b->ok || n == 0) return;
    if (fwrite(dados, 1, n, b->arquivo) != n) { b->ok = false; return; }
    b->hash = fnv1a(b->hash, dados, n);
}

/* Grava os n bytes menos significativos de v, do menor para o maior. */
static void escrever_le(FLUXO_BIN *b, uint64_t v, size_t n) {
    uint8_t buf[8];
    for (size_t i = 0; i < n; i++) buf[i] = (uint8_t)(v >> (8 * i));
    bin_escrever_bytes(b, buf, n);
}

void bin_escrever_u8(FLUXO_BIN *b, uint8_t v)   { escrever_le(b, v, 1); }
void bin_escrever_u16(FLUXO_BIN *b, uint16_t v) { escrever_le(b, v, 2); }
void bin_escrever_u32(FLUXO_BIN *b, uint32_t v) { escrever_le(b, v, 4); }
void bin_escrever_u64(FLUXO_BIN *b, uint64_t v) { escrever_le(b, v, 8); }
void bin_escrever_i64(FLUXO_BIN *b, int64_t v)  { escrever_le(b, (uint64_t)v, 8); }

void bin_escrever_f64(FLUXO_BIN *b, double v) {
    uint64_t bits;
    memcpy(&bits, &v, sizeof bits);  /* copia os bits: sem arredondamento */
    escrever_le(b, bits, 8);
}

void bin_escrever_texto16(FLUXO_BIN *b, const char *s) {
    size_t n = strlen(s);
    if (n > UINT16_MAX) { b->ok = false; return; }
    bin_escrever_u16(b, (uint16_t)n);
    bin_escrever_bytes(b, s, n);
}

/* ---- leitura ---- */

void bin_ler_bytes(FLUXO_BIN *b, void *dados, size_t n) {
    if (n == 0) return;
    if (!b->ok || fread(dados, 1, n, b->arquivo) != n) {
        b->ok = false;
        memset(dados, 0, n);
        return;
    }
    b->hash = fnv1a(b->hash, dados, n);
}

static uint64_t ler_le(FLUXO_BIN *b, size_t n) {
    uint8_t buf[8];
    bin_ler_bytes(b, buf, n);
    uint64_t v = 0;
    for (size_t i = 0; i < n; i++) v |= (uint64_t)buf[i] << (8 * i);
    return v;
}

uint8_t  bin_ler_u8(FLUXO_BIN *b)  { return (uint8_t)ler_le(b, 1); }
uint16_t bin_ler_u16(FLUXO_BIN *b) { return (uint16_t)ler_le(b, 2); }
uint32_t bin_ler_u32(FLUXO_BIN *b) { return (uint32_t)ler_le(b, 4); }
uint64_t bin_ler_u64(FLUXO_BIN *b) { return ler_le(b, 8); }
int64_t  bin_ler_i64(FLUXO_BIN *b) { return (int64_t)ler_le(b, 8); }

double bin_ler_f64(FLUXO_BIN *b) {
    uint64_t bits = ler_le(b, 8);
    double v;
    memcpy(&v, &bits, sizeof v);
    return v;
}

char *bin_ler_texto16(FLUXO_BIN *b) {
    uint16_t n = bin_ler_u16(b);
    if (!b->ok) return NULL;
    char *s = malloc((size_t)n + 1);
    if (!s) { b->ok = false; return NULL; }
    bin_ler_bytes(b, s, n);
    if (!b->ok) { free(s); return NULL; }
    s[n] = '\0';
    return s;
}
