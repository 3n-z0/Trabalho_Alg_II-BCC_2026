#ifndef INDEXACAO_H
#define INDEXACAO_H
#include "args.h"

/* Modo index: le o arquivo de dados um registro por vez, insere
 * chave -> offset na arvore escolhida, salva o indice e imprime as metricas
 * (NOME=VALOR). Devolve o codigo de saida do programa. */
int indexacao_executar(const PARAMETROS *p);

#endif
