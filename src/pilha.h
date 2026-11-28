#ifndef PILHA_H
#define PILHA_H
#include <stdbool.h>
#include <stddef.h>

/* Pilha generica de elementos de tamanho fixo (copiados para dentro dela),
 * em vetor dinamico.
 *
 * Usada no lugar da recursao para percorrer as arvores ao salvar, carregar
 * e validar: uma ABB construida com chaves ja ordenadas (ex.: year ou
 * close_approach_date da NASA) vira uma "lista" com dezenas de milhares de
 * niveis, e uma funcao recursiva estouraria a pilha de execucao. */

typedef struct pilha_ PILHA;

PILHA *pilha_criar(size_t tam_elemento);
bool pilha_empilhar(PILHA *p, const void *elemento);   /* falso se faltar memoria */
bool pilha_desempilhar(PILHA *p, void *elemento);      /* falso se vazia */
bool pilha_vazia(const PILHA *p);
void pilha_apagar(PILHA **p);

#endif
