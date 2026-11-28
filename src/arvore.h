#ifndef ARVORE_H
#define ARVORE_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "chave.h"
#include "item.h"
#include "binario.h"

/* Interface comum das tres arvores de busca (ABB, AVL e rubro-negra).
 *
 * Cada arvore e um TAD proprio (abb.c, avl.c, rn.c), com o seu tipo de no,
 * e se apresenta aqui por uma tabela de operacoes (ARVORE_OPS) com as mesmas
 * assinaturas. O resto do programa (indexacao, persistencia, busca) so usa
 * ARVORE e nao sabe qual arvore esta por tras.
 *
 * Convencoes (valem para as tres e vao para o relatorio):
 *  - altura: arvore vazia = 0, um no so = 1 (conta NOS no caminho mais longo);
 *  - comparacoes: cada chamada a chave_comparar conta 1;
 *  - rotacoes: rotacoes elementares (uma dupla conta 2);
 *  - recoloracoes: so mudancas efetivas de cor (pintar de preto um no ja
 *    preto nao conta). */

typedef enum {
    ARVORE_ABB = 0,
    ARVORE_AVL = 1,
    ARVORE_RN  = 2
} TIPO_ARVORE;

#define QTD_TIPOS_ARVORE 3

/* Nome usado em --tree e nas metricas: "abb", "avl", "rubro_negra". */
const char *arvore_tipo_nome(TIPO_ARVORE tipo);
/* Tipo correspondente ao nome; 0 se o nome for desconhecido. */
int arvore_tipo_de_nome(const char *nome, TIPO_ARVORE *tipo);

typedef struct {
    uint64_t comparacoes;
    uint64_t rotacoes;
    uint64_t recoloracoes;
} CONTADORES;

/* Flags gravadas antes de cada no no arquivo de indice (pre-ordem). */
#define NO_FLAG_ESQ     0x01u   /* o proximo no gravado e o filho esquerdo */
#define NO_FLAG_DIR     0x02u   /* tem filho direito (vem depois da subarvore esquerda) */
#define NO_FLAG_AUSENTE 0x04u   /* chave ausente: nenhum byte de chave gravado */
#define NO_FLAGS_VALIDAS 0x07u

/* Operacoes que cada arvore implementa. "arv" e a struct propria da arvore. */
typedef struct {
    TIPO_ARVORE tipo;
    void *(*criar)(TIPO_CHAVE tipo_chave);
    /* Insere chave -> offset. Chave nova cria um no (copiando a chave); chave
     * repetida so acrescenta o offset ao no existente. Falso se faltar memoria. */
    bool (*inserir)(void *arv, const CHAVE *chave, int64_t offset, CONTADORES *c);
    /* Item da chave (igualdade exata) ou NULL. */
    const ITEM *(*buscar)(const void *arv, const CHAVE *chave, CONTADORES *c);
    uint64_t (*n_nos)(const void *arv);
    uint64_t (*n_offsets)(const void *arv);
    uint32_t (*altura)(const void *arv);
    /* Grava os nos em pre-ordem: [flags][metadado da arvore][ITEM]. */
    bool (*salvar)(const void *arv, FLUXO_BIN *b);
    /* Reconstroi a MESMA arvore a partir do que salvar gravou. NULL em erro. */
    void *(*carregar)(FLUXO_BIN *b, TIPO_CHAVE tipo_chave, uint64_t n_nos);
    /* Confere as propriedades da arvore (ordem, altura, cores...). */
    bool (*validar)(const void *arv, char *erro, size_t tam_erro);
    void (*apagar)(void *arv);
} ARVORE_OPS;

/* ---- arvore generica ---- */

typedef struct arvore_ ARVORE;

/* NULL se faltar memoria ou se a arvore ainda nao estiver implementada. */
ARVORE *arvore_criar(TIPO_ARVORE tipo, TIPO_CHAVE tipo_chave);
bool arvore_implementada(TIPO_ARVORE tipo);

bool arvore_inserir(ARVORE *a, const CHAVE *chave, int64_t offset);
const ITEM *arvore_buscar(ARVORE *a, const CHAVE *chave);

TIPO_ARVORE arvore_tipo(const ARVORE *a);
TIPO_CHAVE arvore_tipo_chave(const ARVORE *a);
uint64_t arvore_n_nos(const ARVORE *a);       /* chaves distintas */
uint64_t arvore_n_offsets(const ARVORE *a);   /* registros indexados */
uint32_t arvore_altura(const ARVORE *a);

/* Contadores acumulados desde a criacao/carga ou o ultimo zerar. */
CONTADORES arvore_contadores(const ARVORE *a);
void arvore_zerar_contadores(ARVORE *a);

bool arvore_salvar_nos(const ARVORE *a, FLUXO_BIN *b);
ARVORE *arvore_carregar_nos(TIPO_ARVORE tipo, TIPO_CHAVE tipo_chave, uint64_t n_nos, FLUXO_BIN *b);

bool arvore_validar(const ARVORE *a, char *erro, size_t tam_erro);
void arvore_apagar(ARVORE **a);

#endif
