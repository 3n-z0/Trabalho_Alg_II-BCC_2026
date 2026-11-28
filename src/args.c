#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "args.h"

#define FALHA(...) do { snprintf(erro, tam_erro, __VA_ARGS__); return false; } while (0)

void args_uso(FILE *s) {
    fprintf(s,
        "uso:\n"
        "  ./trabalho --mode index --reader LEITOR --input DADOS.csv --tree ARVORE\n"
        "             --key COLUNA --index INDICE.idx [--limit N]\n"
        "  ./trabalho --mode search --reader LEITOR --input DADOS.csv\n"
        "             --index INDICE.idx [--index ...] --query CONSULTA.txt\n"
        "             --output SAIDA.csv [--verify]\n"
        "  ARVORE: abb, avl, rubro_negra; LEITOR: ");
    leitor_listar(s);
    fprintf(s, "\n");
}

/* Guarda o valor de uma opcao que so pode aparecer uma vez. */
static bool definir(const char **destino, const char *valor, const char *opcao,
                    char *erro, size_t tam_erro) {
    if (*destino) FALHA("opcao %s repetida", opcao);
    *destino = valor;
    return true;
}

bool args_ler(int argc, char **argv, PARAMETROS *p, char *erro, size_t tam_erro) {
    memset(p, 0, sizeof *p);
    p->coluna = -1;
    const char *modo = NULL, *leitor = NULL, *arvore = NULL, *limite = NULL;

    for (int i = 1; i < argc; i++) {
        const char *op = argv[i];
        if (!strcmp(op, "--verify")) { p->verificar = true; continue; }
        if (strncmp(op, "--", 2) != 0) FALHA("argumento inesperado: %s", op);
        if (i + 1 >= argc) FALHA("opcao %s sem valor", op);
        const char *v = argv[++i];
        bool ok;
        if      (!strcmp(op, "--mode"))   ok = definir(&modo, v, op, erro, tam_erro);
        else if (!strcmp(op, "--reader")) ok = definir(&leitor, v, op, erro, tam_erro);
        else if (!strcmp(op, "--input"))  ok = definir(&p->entrada, v, op, erro, tam_erro);
        else if (!strcmp(op, "--tree"))   ok = definir(&arvore, v, op, erro, tam_erro);
        else if (!strcmp(op, "--key"))    ok = definir(&p->chave, v, op, erro, tam_erro);
        else if (!strcmp(op, "--query"))  ok = definir(&p->consulta, v, op, erro, tam_erro);
        else if (!strcmp(op, "--output")) ok = definir(&p->saida, v, op, erro, tam_erro);
        else if (!strcmp(op, "--limit"))  ok = definir(&limite, v, op, erro, tam_erro);
        else if (!strcmp(op, "--index")) {
            if (p->n_indices == MAX_INDICES) FALHA("no maximo %d opcoes --index", MAX_INDICES);
            p->indices[p->n_indices++] = v;
            ok = true;
        } else FALHA("opcao desconhecida: %s", op);
        if (!ok) return false;
    }

    /* Comuns aos dois modos. */
    if (!modo) FALHA("falta --mode (index ou search)");
    if (!strcmp(modo, "index")) p->modo = MODO_INDEX;
    else if (!strcmp(modo, "search")) p->modo = MODO_SEARCH;
    else FALHA("--mode invalido: %s (use index ou search)", modo);
    if (!leitor) FALHA("falta --reader");
    if (!(p->leitor = leitor_tipo(leitor))) FALHA("--reader desconhecido: %s", leitor);
    if (!p->entrada) FALHA("falta --input");
    if (p->n_indices == 0) FALHA("falta --index");

    if (p->modo == MODO_INDEX) {
        if (p->n_indices != 1) FALHA("no modo index, informe exatamente um --index");
        if (!arvore) FALHA("falta --tree (abb, avl ou rubro_negra)");
        if (!arvore_tipo_de_nome(arvore, &p->arvore))
            FALHA("--tree invalida: %s (use abb, avl ou rubro_negra)", arvore);
        if (!p->chave) FALHA("falta --key");
        p->coluna = leitor_tipo_coluna(p->leitor, p->chave);
        if (p->coluna < 0) FALHA("coluna '%s' nao existe no leitor %s", p->chave, p->leitor->nome);
        if (limite) {
            char *fim;
            errno = 0;
            unsigned long long n = strtoull(limite, &fim, 10);
            if (errno || *fim || !*limite || limite[0] == '-') FALHA("--limit invalido: %s", limite);
            p->limite = (uint64_t)n;
        }
        if (p->consulta || p->saida) fprintf(stderr, "aviso: --query/--output ignorados no modo index\n");
    } else {
        if (!p->consulta) FALHA("falta --query");
        if (!p->saida) FALHA("falta --output");
        /* A arvore e a coluna de cada indice vem do proprio arquivo .idx. */
        if (arvore || p->chave || limite)
            fprintf(stderr, "aviso: --tree/--key/--limit ignorados no modo search\n");
    }
    return true;
}
