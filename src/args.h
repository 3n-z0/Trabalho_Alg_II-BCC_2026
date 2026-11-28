#ifndef ARGS_H
#define ARGS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "arvore.h"
#include "leitor.h"

/* Parametros da linha de comando, ja validados.
 *
 * Indexacao:
 *   ./trabalho --mode index --reader nasa --input dados/asteroids.csv
 *              --tree avl --key year --index indices/ano.avl.idx [--limit 0]
 * Busca (um --index = simples; dois ou mais, de colunas distintas = complexa):
 *   ./trabalho --mode search --reader nasa --input dados/asteroids.csv
 *              --index indices/ano.avl.idx [--index ...]
 *              --query consultas/anos.txt --output resultados/anos.csv [--verify]
 */

#define MAX_INDICES 32

typedef enum { MODO_INDEX, MODO_SEARCH } MODO;

typedef struct {
    MODO modo;
    const LEITOR_TIPO *leitor;      /* --reader */
    const char *entrada;            /* --input */
    /* modo index */
    TIPO_ARVORE arvore;             /* --tree */
    const char *chave;              /* --key (coluna existente no leitor) */
    int coluna;                     /* posicao de --key no esquema */
    uint64_t limite;                /* --limit (0 = toda a base) */
    /* os dois modos: no index ha exatamente um */
    const char *indices[MAX_INDICES];
    size_t n_indices;
    /* modo search */
    const char *consulta;           /* --query */
    const char *saida;              /* --output */
    bool verificar;                 /* --verify: confere o hash do arquivo de dados */
} PARAMETROS;

/* Le e valida argv. Em erro, devolve falso e escreve a causa em erro. */
bool args_ler(int argc, char **argv, PARAMETROS *p, char *erro, size_t tam_erro);

/* Resumo do uso, para mensagens de erro. */
void args_uso(FILE *saida);

#endif
