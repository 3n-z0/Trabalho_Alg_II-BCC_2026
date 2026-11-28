#include <stdio.h>
#include <stdlib.h>
#include "args.h"
#include "indexacao.h"
#include "busca.h"

/* Ponto de entrada: le os parametros e despacha para a indexacao ou a busca.
 * As metricas vao para a saida padrao no formato NOME=VALOR; mensagens de
 * erro vao para a saida de erro, e a saida padrao recebe STATUS=ERRO. */

static int falhar(const char *mensagem) {
    printf("STATUS=ERRO\n");
    fprintf(stderr, "erro: %s\n", mensagem);
    return EXIT_FAILURE;
}

int main(int argc, char **argv) {
    PARAMETROS p;
    char erro[512];
    if (!args_ler(argc, argv, &p, erro, sizeof erro)) {
        int r = falhar(erro);
        args_uso(stderr);
        return r;
    }

    return p.modo == MODO_INDEX ? indexacao_executar(&p) : busca_executar(&p);
}
