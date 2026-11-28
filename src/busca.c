#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "busca.h"
#include "arvore.h"
#include "indice.h"
#include "leitor.h"
#include "consulta.h"
#include "csv.h"
#include "tempo.h"

/* Os registros lidos vao para um bloco de ate 4 MB antes de serem gravados:
 * assim FETCH_MS e WRITE_MS sao medidos separadamente sem um par de leituras
 * de relogio por registro, e nunca ha mais que um bloco na memoria (o
 * resultado pode ser quase a base inteira, ex.: on_sentry_list=false). */
#define TAM_BLOCO (4u << 20)

typedef struct {
    INFO_INDICE info;
    ARVORE *arvore;
} INDICE_ABERTO;

typedef struct {
    size_t indice;     /* qual dos indices abertos atende a coluna do termo */
    CHAVE chave;
    bool valida;       /* falso se o valor nao serve para o tipo da coluna */
} TERMO_PREPARADO;

static int falhar(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    printf("STATUS=ERRO\n");
    fprintf(stderr, "erro: ");
    vfprintf(stderr, fmt, args);
    fprintf(stderr, "\n");
    va_end(args);
    return EXIT_FAILURE;
}

static int comparar_offsets(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

/* Acrescenta n bytes ao bloco, crescendo se uma linha sozinha nao couber. */
static bool anexar(char **bloco, size_t *usado, size_t *cap, const char *s, size_t n) {
    if (*usado + n > *cap) {
        size_t nova = *cap;
        while (*usado + n > nova) nova *= 2;
        char *b = realloc(*bloco, nova);
        if (!b) return false;
        *bloco = b;
        *cap = nova;
    }
    memcpy(*bloco + *usado, s, n);
    *usado += n;
    return true;
}

int busca_executar(const PARAMETROS *p) {
    double t_inicio = tempo_agora_ms();
    INDICE_ABERTO idx[MAX_INDICES];
    size_t n_idx = 0;
    CONSULTA consulta = {NULL, 0};
    TERMO_PREPARADO *termos = NULL;
    const ITEM **achados = NULL;
    int64_t *offsets = NULL;
    LEITOR *leitor = NULL;
    FILE *saida = NULL;
    char *bloco = NULL, *copia = NULL;
    char **campos = NULL;
    int ret = EXIT_FAILURE;
    char erro[512];
    memset(idx, 0, sizeof idx);

    /* 1. Carga dos indices (LOAD_INDEX_MS). */
    double t = tempo_agora_ms();
    for (size_t i = 0; i < p->n_indices; i++) {
        idx[i].arvore = indice_carregar(p->indices[i], &idx[i].info, erro, sizeof erro);
        if (!idx[i].arvore) { ret = falhar("%s", erro); goto fim; }
        n_idx++;
    }
    double ms_carga = tempo_agora_ms() - t;

    /* 2. Cada indice precisa ser deste dataset e de uma coluna diferente. */
    for (size_t i = 0; i < n_idx; i++) {
        const INFO_INDICE *in = &idx[i].info;
        if (strcmp(in->leitor, p->leitor->nome)) {
            ret = falhar("o indice %s foi criado com --reader %s, nao %s",
                         p->indices[i], in->leitor, p->leitor->nome);
            goto fim;
        }
        int col = leitor_tipo_coluna(p->leitor, in->coluna);
        if (col < 0 || col != in->indice_coluna || p->leitor->colunas[col].tipo != in->tipo_chave) {
            ret = falhar("o indice %s (coluna %s) nao corresponde ao esquema do leitor %s",
                         p->indices[i], in->coluna, p->leitor->nome);
            goto fim;
        }
        for (size_t j = 0; j < i; j++) {
            if (!strcmp(idx[j].info.coluna, in->coluna)) {
                ret = falhar("%s e %s indexam a mesma coluna (%s): na busca complexa use colunas distintas",
                             p->indices[j], p->indices[i], in->coluna);
                goto fim;
            }
        }
    }

    /* 3. O arquivo de dados ainda e o que foi indexado? (VERIFY_MS) */
    t = tempo_agora_ms();
    bool hash_conferido = false;
    for (size_t i = 0; i < n_idx; i++) {
        bool h;
        if (!indice_conferir_dados(&idx[i].info, p->entrada, p->verificar, &h, erro, sizeof erro)) {
            ret = falhar("indice %s: %s", p->indices[i], erro);
            goto fim;
        }
        hash_conferido = hash_conferido || h;
        /* Com --verify, confere tambem as propriedades da arvore carregada. */
        if (p->verificar && !arvore_validar(idx[i].arvore, erro, sizeof erro)) {
            ret = falhar("indice %s: arvore invalida (%s)", p->indices[i], erro);
            goto fim;
        }
    }
    double ms_verificacao = tempo_agora_ms() - t;

    /* 4. Consulta: cada termo vai para o indice da sua coluna. */
    if (!consulta_ler(p->consulta, &consulta, erro, sizeof erro)) { ret = falhar("%s", erro); goto fim; }
    termos = calloc(consulta.n ? consulta.n : 1, sizeof *termos);
    achados = calloc(consulta.n ? consulta.n : 1, sizeof *achados);
    if (!termos || !achados) { ret = falhar("sem memoria"); goto fim; }
    for (size_t k = 0; k < consulta.n; k++) {
        const TERMO *tq = &consulta.termos[k];
        size_t i = 0;
        while (i < n_idx && strcmp(idx[i].info.coluna, tq->coluna)) i++;
        if (i == n_idx) {
            ret = falhar("%s, linha %zu: a coluna '%s' nao tem indice (informe um --index dela)",
                         p->consulta, tq->linha, tq->coluna);
            goto fim;
        }
        termos[k].indice = i;
        termos[k].valida = chave_de_texto(idx[i].info.tipo_chave, tq->valor, &termos[k].chave);
        if (!termos[k].valida)
            fprintf(stderr, "aviso: %s, linha %zu: '%s' nao e %s; nenhum registro tem essa chave\n",
                    p->consulta, tq->linha, tq->valor, chave_tipo_nome(idx[i].info.tipo_chave));
    }

    /* 5. Busca nas arvores (SEARCH_MS): so as descidas. */
    for (size_t i = 0; i < n_idx; i++) arvore_zerar_contadores(idx[i].arvore);
    t = tempo_agora_ms();
    for (size_t k = 0; k < consulta.n; k++) {
        if (termos[k].valida)
            achados[k] = arvore_buscar(idx[termos[k].indice].arvore, &termos[k].chave);
    }
    double ms_busca = tempo_agora_ms() - t;
    uint64_t comparacoes = 0;
    for (size_t i = 0; i < n_idx; i++) comparacoes += arvore_contadores(idx[i].arvore).comparacoes;

    /* 6. Uniao sem repeticao (UNION_MS): a identidade de um registro e o seu
     * offset, nao a chave nem o texto. Chaves repetidas na consulta e o
     * mesmo registro achado por colunas diferentes viram um offset so. */
    t = tempo_agora_ms();
    uint64_t total = 0, chaves_achadas = 0;
    for (size_t k = 0; k < consulta.n; k++) {
        if (achados[k]) { total += achados[k]->n_offsets; chaves_achadas++; }
    }
    offsets = malloc((total ? total : 1) * sizeof *offsets);
    if (!offsets) { ret = falhar("sem memoria para %llu offsets", (unsigned long long)total); goto fim; }
    size_t n = 0;
    for (size_t k = 0; k < consulta.n; k++) {
        if (!achados[k]) continue;
        memcpy(offsets + n, achados[k]->offsets, achados[k]->n_offsets * sizeof *offsets);
        n += achados[k]->n_offsets;
    }
    qsort(offsets, n, sizeof *offsets, comparar_offsets);
    size_t unicos = 0;
    for (size_t i = 0; i < n; i++) {
        if (unicos == 0 || offsets[i] != offsets[unicos - 1]) offsets[unicos++] = offsets[i];
    }
    double ms_uniao = tempo_agora_ms() - t;

    /* 7. Leitura direta dos registros (FETCH_MS) e gravacao (WRITE_MS). */
    double ms_leitura = 0.0, ms_escrita = 0.0;
    t = tempo_agora_ms();
    leitor = leitor_abrir(p->leitor, p->entrada);
    ms_leitura += tempo_agora_ms() - t;
    if (!leitor) { ret = falhar("nao foi possivel abrir %s como dataset '%s'", p->entrada, p->leitor->nome); goto fim; }

    t = tempo_agora_ms();
    saida = fopen(p->saida, "wb");
    const char *cabecalho = leitor_cabecalho(leitor);
    const char *quebra = strstr(cabecalho, "\r\n") ? "\r\n" : "\n";
    bool escrita_ok = saida && fputs(cabecalho, saida) != EOF;
    ms_escrita += tempo_agora_ms() - t;
    if (!escrita_ok) { ret = falhar("nao foi possivel gravar %s", p->saida); goto fim; }

    size_t cap = TAM_BLOCO, usado = 0, cap_copia = 0;
    bloco = malloc(cap);
    campos = malloc(p->leitor->n_colunas * sizeof *campos);
    if (!bloco || !campos) { ret = falhar("sem memoria"); goto fim; }
    for (size_t i = 0; i < unicos; i++) {
        t = tempo_agora_ms();
        char *linha;
        if (leitor_ler_em(leitor, offsets[i], &linha) != 1) {
            ret = falhar("nao foi possivel ler o registro no byte %lld de %s", (long long)offsets[i], p->entrada);
            goto fim;
        }
        /* O offset precisa cair no inicio de um registro: a linha lida tem
         * de ter exatamente as colunas do dataset. */
        size_t tam = strlen(linha);
        if (tam + 1 > cap_copia) {
            char *c = realloc(copia, tam + 1);
            if (!c) { free(linha); ret = falhar("sem memoria"); goto fim; }
            copia = c;
            cap_copia = tam + 1;
        }
        memcpy(copia, linha, tam + 1);
        bool registro_ok = csv_separar(copia, p->leitor->delimitador, campos, p->leitor->n_colunas);
        bool anexado = registro_ok && anexar(&bloco, &usado, &cap, linha, tam) &&
                       (linha[tam - 1] == '\n' || anexar(&bloco, &usado, &cap, quebra, strlen(quebra)));
        free(linha);
        ms_leitura += tempo_agora_ms() - t;
        if (!registro_ok) {
            ret = falhar("o byte %lld de %s nao e inicio de registro: indice incompativel",
                         (long long)offsets[i], p->entrada);
            goto fim;
        }
        if (!anexado) { ret = falhar("sem memoria"); goto fim; }

        if (usado >= TAM_BLOCO || i + 1 == unicos) {
            t = tempo_agora_ms();
            escrita_ok = fwrite(bloco, 1, usado, saida) == usado;
            ms_escrita += tempo_agora_ms() - t;
            usado = 0;
            if (!escrita_ok) { ret = falhar("erro ao gravar %s", p->saida); goto fim; }
        }
    }
    t = tempo_agora_ms();
    FILE *f = saida;
    saida = NULL;
    escrita_ok = fclose(f) == 0;
    ms_escrita += tempo_agora_ms() - t;
    if (!escrita_ok) { ret = falhar("erro ao fechar %s", p->saida); goto fim; }

    /* Metricas: primeiro as do enunciado, na mesma ordem; depois as extras. */
    printf("STATUS=OK\n");
    printf("INDEX_COUNT=%zu\n", n_idx);
    printf("QUERY_KEYS=%zu\n", consulta.n);
    printf("SEARCH_COMPARISONS=%llu\n", (unsigned long long)comparacoes);
    printf("MATCHED_OFFSETS=%llu\n", (unsigned long long)total);
    printf("OUTPUT_RECORDS=%zu\n", unicos);
    printf("LOAD_INDEX_MS=%.3f\n", ms_carga);
    printf("SEARCH_MS=%.3f\n", ms_busca);
    printf("FETCH_MS=%.3f\n", ms_leitura);
    printf("WRITE_MS=%.3f\n", ms_escrita);
    printf("TOTAL_MS=%.3f\n", tempo_agora_ms() - t_inicio);
    printf("SEARCH_TYPE=%s\n", n_idx == 1 ? "simples" : "complexa");
    printf("TREES=");
    for (size_t i = 0; i < n_idx; i++) printf("%s%s", i ? "," : "", arvore_tipo_nome(idx[i].info.tipo_arvore));
    printf("\nKEYS=");
    for (size_t i = 0; i < n_idx; i++) printf("%s%s", i ? "," : "", idx[i].info.coluna);
    printf("\nFOUND_KEYS=%llu\n", (unsigned long long)chaves_achadas);
    printf("DUPLICATES_REMOVED=%llu\n", (unsigned long long)(total - unicos));
    printf("UNION_MS=%.3f\n", ms_uniao);
    printf("VERIFY_MS=%.3f\n", ms_verificacao);
    printf("DATA_HASH_CHECKED=%d\n", hash_conferido ? 1 : 0);
    ret = EXIT_SUCCESS;

fim:
    if (saida) fclose(saida);
    leitor_fechar(&leitor);
    free(bloco);
    free(copia);
    free(campos);
    free(offsets);
    free(achados);
    if (termos) for (size_t k = 0; k < consulta.n; k++) if (termos[k].valida) chave_liberar(&termos[k].chave);
    free(termos);
    consulta_liberar(&consulta);
    for (size_t i = 0; i < n_idx; i++) arvore_apagar(&idx[i].arvore);
    return ret;
}
