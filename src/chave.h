#ifndef CHAVE_H
#define CHAVE_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "binario.h"

/* Chave de indexacao: o valor de uma coluna do dataset, ja convertido para
 * o tipo da coluna. A comparacao depende do tipo: como inteiros, 999 < 1000
 * (como texto seria "1000" < "999").
 *
 * Campo vazio no CSV vira chave AUSENTE, que e uma chave valida (todos os
 * registros com a coluna vazia ficam no mesmo no) e e menor que qualquer
 * valor presente. Na consulta, "KEY|coluna|" (valor vazio) busca a ausente. */

typedef enum {
    CHAVE_INT    = 0,  /* int64 */
    CHAVE_DOUBLE = 1,  /* double; comparado numericamente */
    CHAVE_TEXTO  = 2,  /* bytes exatos do CSV (ex.: Windows-1252 na STI) */
    CHAVE_BOOL   = 3   /* True/False, true/false ou 1/0, sem diferenciar caixa */
} TIPO_CHAVE;

#define QTD_TIPOS_CHAVE 4

typedef struct {
    TIPO_CHAVE tipo;
    bool ausente;
    union {
        int64_t i;
        double d;
        bool b;
        struct { char *s; uint32_t tam; } t;  /* s termina em '\0' */
    } v;
} CHAVE;

/* Nome legivel do tipo ("int", "double", "texto", "bool"). */
const char *chave_tipo_nome(TIPO_CHAVE tipo);

/* Converte o texto de um campo para uma chave do tipo dado. Texto vazio vira
 * chave ausente. Falso se o texto nao for valido para o tipo (ex.: "abc" em
 * coluna int). Chave de texto aloca memoria: libere com chave_liberar. */
bool chave_de_texto(TIPO_CHAVE tipo, const char *texto, CHAVE *chave);

/* <0, 0 ou >0. As duas chaves devem ser do mesmo tipo. */
int chave_comparar(const CHAVE *a, const CHAVE *b);

/* Copia profunda (duplica o texto). Falso se faltar memoria. */
bool chave_copiar(CHAVE *destino, const CHAVE *origem);

void chave_liberar(CHAVE *chave);

/* Texto legivel da chave, para mensagens e depuracao ("(ausente)" se vazia). */
void chave_formatar(const CHAVE *chave, char *destino, size_t tamanho);

/* Grava/le SO o valor da chave (nada se ausente): a marca de ausente vai nas
 * flags do no, gravadas pela arvore. Em chave_ler, o chamador ja informa o
 * tipo e se e ausente; devolve falso em erro de E/S, memoria ou texto
 * corrompido. */
void chave_escrever(FLUXO_BIN *b, const CHAVE *chave);
bool chave_ler(FLUXO_BIN *b, TIPO_CHAVE tipo, bool ausente, CHAVE *chave);

#endif
