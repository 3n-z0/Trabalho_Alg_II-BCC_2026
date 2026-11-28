#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <math.h>
#include <ctype.h>
#include "chave.h"

/* Limite de seguranca ao ler texto de um indice possivelmente corrompido. */
#define TAM_MAX_TEXTO (1u << 24)

static const char *NOMES_TIPO[QTD_TIPOS_CHAVE] = {"int", "double", "texto", "bool"};

const char *chave_tipo_nome(TIPO_CHAVE tipo) {
    return (unsigned)tipo < QTD_TIPOS_CHAVE ? NOMES_TIPO[tipo] : "desconhecido";
}

static bool igual_sem_caixa(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    }
    return *a == *b;
}

bool chave_de_texto(TIPO_CHAVE tipo, const char *texto, CHAVE *c) {
    memset(c, 0, sizeof *c);
    c->tipo = tipo;
    if (!texto || !*texto) { c->ausente = true; return true; }

    char *fim;
    switch (tipo) {
    case CHAVE_INT: {
        errno = 0;
        long long v = strtoll(texto, &fim, 10);
        if (errno || *fim) return false;
        c->v.i = (int64_t)v;
        return true;
    }
    case CHAVE_DOUBLE: {
        /* ERANGE tambem aparece em valores muito pequenos (subnormais), que
         * sao validos: basta o resultado ser finito e o texto consumido. */
        double v = strtod(texto, &fim);
        if (*fim || !isfinite(v)) return false;
        c->v.d = v;
        return true;
    }
    case CHAVE_BOOL:
        if (igual_sem_caixa(texto, "true") || !strcmp(texto, "1")) { c->v.b = true; return true; }
        if (igual_sem_caixa(texto, "false") || !strcmp(texto, "0")) { c->v.b = false; return true; }
        return false;
    case CHAVE_TEXTO: {
        size_t n = strlen(texto);
        if (n > UINT32_MAX) return false;
        c->v.t.s = malloc(n + 1);
        if (!c->v.t.s) return false;
        memcpy(c->v.t.s, texto, n + 1);
        c->v.t.tam = (uint32_t)n;
        return true;
    }
    }
    return false;
}

int chave_comparar(const CHAVE *a, const CHAVE *b) {
    if (a->ausente || b->ausente) return (int)b->ausente - (int)a->ausente;
    switch (a->tipo) {
    case CHAVE_INT:    return (a->v.i > b->v.i) - (a->v.i < b->v.i);
    case CHAVE_DOUBLE: return (a->v.d > b->v.d) - (a->v.d < b->v.d);
    case CHAVE_BOOL:   return (int)a->v.b - (int)b->v.b;
    case CHAVE_TEXTO: {
        /* Ordem de bytes (unsigned), e o mais curto vem antes em empate. */
        uint32_t n = a->v.t.tam < b->v.t.tam ? a->v.t.tam : b->v.t.tam;
        int r = memcmp(a->v.t.s, b->v.t.s, n);
        if (r) return r;
        return (a->v.t.tam > b->v.t.tam) - (a->v.t.tam < b->v.t.tam);
    }
    }
    return 0;
}

bool chave_copiar(CHAVE *destino, const CHAVE *origem) {
    *destino = *origem;
    if (origem->tipo == CHAVE_TEXTO && !origem->ausente) {
        destino->v.t.s = malloc((size_t)origem->v.t.tam + 1);
        if (!destino->v.t.s) return false;
        memcpy(destino->v.t.s, origem->v.t.s, (size_t)origem->v.t.tam + 1);
    }
    return true;
}

void chave_liberar(CHAVE *c) {
    if (!c) return;
    if (c->tipo == CHAVE_TEXTO && !c->ausente) free(c->v.t.s);
    c->v.t.s = NULL;
}

void chave_formatar(const CHAVE *c, char *destino, size_t tamanho) {
    if (!tamanho) return;
    if (c->ausente) { snprintf(destino, tamanho, "(ausente)"); return; }
    switch (c->tipo) {
    case CHAVE_INT:    snprintf(destino, tamanho, "%lld", (long long)c->v.i); break;
    case CHAVE_DOUBLE: snprintf(destino, tamanho, "%.17g", c->v.d); break;
    case CHAVE_BOOL:   snprintf(destino, tamanho, "%s", c->v.b ? "true" : "false"); break;
    case CHAVE_TEXTO:  snprintf(destino, tamanho, "%s", c->v.t.s); break;
    default:           snprintf(destino, tamanho, "?"); break;
    }
}

void chave_escrever(FLUXO_BIN *b, const CHAVE *c) {
    if (c->ausente) return;
    switch (c->tipo) {
    case CHAVE_INT:    bin_escrever_i64(b, c->v.i); break;
    case CHAVE_DOUBLE: bin_escrever_f64(b, c->v.d); break;
    case CHAVE_BOOL:   bin_escrever_u8(b, c->v.b ? 1 : 0); break;
    case CHAVE_TEXTO:
        bin_escrever_u32(b, c->v.t.tam);
        bin_escrever_bytes(b, c->v.t.s, c->v.t.tam);
        break;
    default: b->ok = false; break;
    }
}

bool chave_ler(FLUXO_BIN *b, TIPO_CHAVE tipo, bool ausente, CHAVE *c) {
    memset(c, 0, sizeof *c);
    c->tipo = tipo;
    c->ausente = ausente;
    if (ausente) return b->ok;
    switch (tipo) {
    case CHAVE_INT:    c->v.i = bin_ler_i64(b); break;
    case CHAVE_DOUBLE: c->v.d = bin_ler_f64(b); break;
    case CHAVE_BOOL: {
        uint8_t v = bin_ler_u8(b);
        if (v > 1) return false;
        c->v.b = v == 1;
        break;
    }
    case CHAVE_TEXTO: {
        uint32_t n = bin_ler_u32(b);
        if (!b->ok || n > TAM_MAX_TEXTO) return false;
        c->v.t.s = malloc((size_t)n + 1);
        if (!c->v.t.s) return false;
        bin_ler_bytes(b, c->v.t.s, n);
        c->v.t.s[n] = '\0';
        c->v.t.tam = n;
        if (!b->ok) { chave_liberar(c); return false; }
        break;
    }
    default: return false;
    }
    return b->ok;
}
