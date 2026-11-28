#ifndef BUSCA_H
#define BUSCA_H
#include "args.h"

/* Modo search: carrega os indices (so eles vao para a memoria), confere se
 * ainda correspondem ao arquivo de dados, busca cada chave da consulta na
 * arvore do indice da sua coluna, faz a uniao dos offsets sem repeticao e
 * le SO esses registros do arquivo original (fseeko), gravando-os no CSV de
 * saida com o cabecalho original. Imprime as metricas (NOME=VALOR).
 *
 * Um --index = busca simples; dois ou mais (de colunas distintas) = busca
 * complexa. Toda coluna citada na consulta precisa de um indice.
 *
 * Tempos medidos separadamente:
 *   LOAD_INDEX_MS  ler os .idx e reconstruir as arvores
 *   VERIFY_MS      conferir o arquivo de dados (e as arvores, com --verify)
 *   SEARCH_MS      so as descidas nas arvores
 *   UNION_MS       juntar, ordenar e eliminar offsets repetidos
 *   FETCH_MS       posicionar (fseeko) e ler cada registro
 *   WRITE_MS       gravar o arquivo de saida
 * Os registros saem na ordem em que aparecem no arquivo original (offsets
 * crescentes), o que tambem favorece a leitura do disco. */
int busca_executar(const PARAMETROS *p);

#endif
