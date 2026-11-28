#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include "leitor.h"
#include "leitor_nasa.h"
#include "leitor_sti.h"
#include "csv.h"
#include "binario.h"

/* Registro dos esquemas disponiveis. Para um dataset novo, basta criar o seu
 * LEITOR_TIPO e acrescenta-lo aqui; o resto do programa nao muda. */
static const LEITOR_TIPO *const TIPOS[] = {
    &LEITOR_NASA,
    &LEITOR_STI
};
#define QTD_TIPOS (sizeof(TIPOS) / sizeof(TIPOS[0]))

const LEITOR_TIPO *leitor_tipo(const char *nome) {
    if (!nome) return NULL;
    for (size_t i = 0; i < QTD_TIPOS; i++) {
        if (!strcmp(nome, TIPOS[i]->nome)) return TIPOS[i];
    }
    return NULL;
}

void leitor_listar(FILE *saida) {
    for (size_t i = 0; i < QTD_TIPOS; i++) {
        fprintf(saida, "%s%s", i ? ", " : "", TIPOS[i]->nome);
    }
}

int leitor_tipo_coluna(const LEITOR_TIPO *tipo, const char *nome_coluna) {
    if (!tipo || !nome_coluna) return -1;
    for (size_t i = 0; i < tipo->n_colunas; i++) {
        if (!strcmp(tipo->colunas[i].nome, nome_coluna)) return (int)i;
    }
    return -1;
}

/* ---- leitura de um arquivo ---- */

struct leitor_ {
    const LEITOR_TIPO *tipo;
    FILE *arquivo;
    char *cabecalho;   /* linha original do cabecalho */
    char *copia;       /* copia do registro atual, separada em campos */
    char **campos;     /* n_colunas ponteiros para dentro de copia */
    uint64_t bytes_lidos;
    uint64_t hash;
};

/* Conta os bytes da linha no hash e no total lido. csv_ler_registro rejeita
 * byte nulo, entao strlen mede a linha inteira. */
static void contabilizar(LEITOR *l, const char *linha) {
    size_t n = strlen(linha);
    l->bytes_lidos += n;
    l->hash = fnv1a(l->hash, linha, n);
}

LEITOR *leitor_abrir(const LEITOR_TIPO *tipo, const char *caminho) {
    if (!tipo || !caminho) return NULL;
    LEITOR *l = calloc(1, sizeof *l);
    if (!l) return NULL;
    l->tipo = tipo;
    l->hash = FNV_INICIO;
    l->campos = malloc(tipo->n_colunas * sizeof *l->campos);
    l->arquivo = fopen(caminho, "rb");
    if (!l->campos || !l->arquivo) goto erro;
    if (csv_ler_registro(l->arquivo, &l->cabecalho) != 1) goto erro;
    contabilizar(l, l->cabecalho);

    /* O cabecalho precisa ter exatamente as colunas do esquema, nesta ordem. */
    l->copia = malloc(strlen(l->cabecalho) + 1);
    if (!l->copia) goto erro;
    strcpy(l->copia, l->cabecalho);
    if (!csv_separar(l->copia, tipo->delimitador, l->campos, tipo->n_colunas)) goto erro;
    for (size_t i = 0; i < tipo->n_colunas; i++) {
        if (strcmp(l->campos[i], tipo->colunas[i].nome)) goto erro;
    }
    free(l->copia);
    l->copia = NULL;
    return l;
erro:
    leitor_fechar(&l);
    return NULL;
}

const char *leitor_cabecalho(const LEITOR *l) {
    return l ? l->cabecalho : NULL;
}

int leitor_proximo(LEITOR *l, int64_t *offset) {
    if (!l || !offset) return -1;
    free(l->copia);
    l->copia = NULL;

    off_t inicio = ftello(l->arquivo);  /* byte em que o registro comeca */
    if (inicio < 0) return -1;
    int estado = csv_ler_registro(l->arquivo, &l->copia);
    if (estado != 1) return estado;
    contabilizar(l, l->copia);
    if (!csv_separar(l->copia, l->tipo->delimitador, l->campos, l->tipo->n_colunas)) return -1;
    *offset = (int64_t)inicio;
    return 1;
}

const char *leitor_campo(const LEITOR *l, size_t coluna) {
    if (!l || !l->copia || coluna >= l->tipo->n_colunas) return NULL;
    return l->campos[coluna];
}

uint64_t leitor_bytes_lidos(const LEITOR *l) { return l ? l->bytes_lidos : 0; }
uint64_t leitor_hash_lido(const LEITOR *l)   { return l ? l->hash : 0; }

int leitor_ler_em(LEITOR *l, int64_t offset, char **linha) {
    if (!l || !linha || offset < 0) return -1;
    *linha = NULL;
    if (fseeko(l->arquivo, (off_t)offset, SEEK_SET) != 0) return -1;
    return csv_ler_registro(l->arquivo, linha);
}

void leitor_fechar(LEITOR **l) {
    if (!l || !*l) return;
    if ((*l)->arquivo) fclose((*l)->arquivo);
    free((*l)->cabecalho);
    free((*l)->copia);
    free((*l)->campos);
    free(*l);
    *l = NULL;
}
