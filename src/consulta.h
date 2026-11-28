#ifndef CONSULTA_H
#define CONSULTA_H
#include <stdbool.h>
#include <stddef.h>

/* Arquivo de consultas (--query): um termo por linha, no formato
 *
 *   KEY|coluna|valor
 *
 * O valor e tudo o que vem depois do segundo '|', sem a quebra de linha
 * (LF ou CRLF) e sem cortar espacos (asteroid_fullname comeca com espacos).
 * Valor vazio busca a chave ausente (campo vazio no CSV). Linhas em branco e
 * linhas comecando com '#' sao ignoradas. A semantica entre os termos e a
 * UNIAO (OU) dos resultados. */

typedef struct {
    char *coluna;
    char *valor;
    size_t linha;      /* numero da linha no arquivo, para mensagens */
} TERMO;

typedef struct {
    TERMO *termos;
    size_t n;
} CONSULTA;

/* Le o arquivo inteiro (ele e pequeno: so chaves). Falso em erro de acesso
 * ou linha mal formada, com a causa em erro. */
bool consulta_ler(const char *caminho, CONSULTA *c, char *erro, size_t tam_erro);
void consulta_liberar(CONSULTA *c);

#endif
