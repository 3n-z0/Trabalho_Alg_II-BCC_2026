#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "indexacao.h"
#include "arvore.h"
#include "indice.h"
#include "leitor.h"
#include "tempo.h"

/* Quantas chaves invalidas detalhar na saida de erro (as demais so contam). */
#define MAX_AVISOS 5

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

int indexacao_executar(const PARAMETROS *p) {
    const COLUNA *coluna = &p->leitor->colunas[p->coluna];
    if (!arvore_implementada(p->arvore))
        return falhar("arvore %s ainda nao implementada", arvore_tipo_nome(p->arvore));

    double t_inicio = tempo_agora_ms();
    LEITOR *leitor = leitor_abrir(p->leitor, p->entrada);
    if (!leitor) return falhar("nao foi possivel abrir %s como dataset '%s'", p->entrada, p->leitor->nome);
    ARVORE *arvore = arvore_criar(p->arvore, coluna->tipo);
    if (!arvore) { leitor_fechar(&leitor); return falhar("sem memoria"); }

    /* Construcao: um registro por vez. O tempo de insercao na arvore
     * (BUILD_MS) e medido a parte do tempo de ler e separar o CSV (READ_MS),
     * para que o custo de disco nao esconda a diferenca entre as arvores. */
    uint64_t lidos = 0, indexados = 0, invalidos = 0;
    double ms_insercao = 0.0;
    double t_leitura = tempo_agora_ms();
    int estado = 1;
    while (p->limite == 0 || lidos < p->limite) {
        int64_t offset;
        estado = leitor_proximo(leitor, &offset);
        if (estado != 1) break;
        lidos++;
        const char *campo = leitor_campo(leitor, (size_t)p->coluna);
        CHAVE chave;
        if (!chave_de_texto(coluna->tipo, campo, &chave)) {
            if (++invalidos <= MAX_AVISOS)
                fprintf(stderr, "aviso: registro %llu (byte %lld): '%s' nao e %s; ignorado\n",
                        (unsigned long long)lidos, (long long)offset, campo, chave_tipo_nome(coluna->tipo));
            continue;
        }
        double t0 = tempo_agora_ms();
        bool ok = arvore_inserir(arvore, &chave, offset);
        ms_insercao += tempo_agora_ms() - t0;
        chave_liberar(&chave);
        if (!ok) { estado = -2; break; }
        indexados++;
    }
    double ms_leitura = tempo_agora_ms() - t_leitura - ms_insercao;
    if (estado == -1 || estado == -2) {
        unsigned long long n = (unsigned long long)(lidos + (estado == -1));
        arvore_apagar(&arvore);
        leitor_fechar(&leitor);
        return estado == -1 ? falhar("registro %llu de %s mal formado", n, p->entrada)
                            : falhar("sem memoria ao inserir o registro %llu", n);
    }

    /* Metadados para o indice reconhecer depois o arquivo de dados. */
    INFO_INDICE info;
    memset(&info, 0, sizeof info);
    snprintf(info.leitor, sizeof info.leitor, "%s", p->leitor->nome);
    snprintf(info.coluna, sizeof info.coluna, "%s", p->chave);
    info.indice_coluna = (uint16_t)p->coluna;
    const char *cab = leitor_cabecalho(leitor);
    info.tam_cabecalho = (uint32_t)strlen(cab);
    info.hash_cabecalho = fnv1a(FNV_INICIO, cab, info.tam_cabecalho);
    info.bytes_indexados = leitor_bytes_lidos(leitor);
    info.hash_indexado = leitor_hash_lido(leitor);
    info.registros_lidos = lidos;
    info.limite = p->limite;
    leitor_fechar(&leitor);
    if (!indice_identificar_dados(p->entrada, &info.tamanho_dados, &info.mtime_dados)) {
        arvore_apagar(&arvore);
        return falhar("nao foi possivel consultar %s", p->entrada);
    }

    /* Altura medida aqui, fora dos cronometros: na rubro-negra ela exige um
     * percurso O(n), que nao deve contar como construcao nem como gravacao. */
    uint32_t altura = arvore_altura(arvore);

    char erro[512];
    double t_salvar = tempo_agora_ms();
    bool salvo = indice_salvar(p->indices[0], &info, arvore, erro, sizeof erro);
    double ms_salvar = tempo_agora_ms() - t_salvar;
    if (!salvo) {
        arvore_apagar(&arvore);
        return falhar("%s", erro);
    }

    CONTADORES c = arvore_contadores(arvore);
    printf("STATUS=OK\n");
    printf("TREE=%s\n", arvore_tipo_nome(p->arvore));
    printf("KEY=%s\n", p->chave);
    printf("INPUT_RECORDS=%llu\n", (unsigned long long)lidos);
    printf("INDEXED_RECORDS=%llu\n", (unsigned long long)indexados);
    printf("DISTINCT_KEYS=%llu\n", (unsigned long long)arvore_n_nos(arvore));
    printf("TREE_HEIGHT=%u\n", altura);
    printf("INSERT_COMPARISONS=%llu\n", (unsigned long long)c.comparacoes);
    printf("ROTATIONS=%llu\n", (unsigned long long)c.rotacoes);
    printf("RECOLORS=%llu\n", (unsigned long long)c.recoloracoes);
    printf("BUILD_MS=%.3f\n", ms_insercao);
    printf("SAVE_INDEX_MS=%.3f\n", ms_salvar);
    /* Extras: leitura do CSV, chaves rejeitadas e tempo total do modo. */
    printf("READ_MS=%.3f\n", ms_leitura);
    printf("INVALID_KEYS=%llu\n", (unsigned long long)invalidos);
    arvore_apagar(&arvore);
    printf("TOTAL_MS=%.3f\n", tempo_agora_ms() - t_inicio);
    return EXIT_SUCCESS;
}
