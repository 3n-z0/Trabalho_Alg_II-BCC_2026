/* Testes das arvores pela interface comum, para cada arvore ja implementada:
 *  - insercao com chaves repetidas comparada com uma referencia simples;
 *  - busca de chaves existentes e inexistentes;
 *  - chaves inseridas em ordem (pior caso da ABB) sem estourar a pilha;
 *  - salvar -> carregar -> salvar gera um arquivo IDENTICO byte a byte
 *    (prova que a mesma arvore foi reconstruida, nao uma parecida);
 *  - indice corrompido ou truncado e rejeitado;
 *  - contagens exatas de rotacoes/recoloracoes em casos feitos a mao;
 *  - propriedades validadas apos CADA insercao e limites teoricos de altura.
 * Rode com: make teste */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "arvore.h"
#include "indice.h"

static int falhas = 0, total = 0;

#define CONFERE(cond) do { \
    total++; \
    if (!(cond)) { falhas++; fprintf(stderr, "FALHOU %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

#define ARQ_A "tests/tmp_a.idx"
#define ARQ_B "tests/tmp_b.idx"

static uint64_t semente = 88172645463325252ULL;
static uint64_t aleatorio(void) {   /* xorshift64: deterministico entre maquinas */
    semente ^= semente << 13;
    semente ^= semente >> 7;
    semente ^= semente << 17;
    return semente;
}

static CHAVE chave_int(int64_t v) {
    CHAVE c;
    memset(&c, 0, sizeof c);
    c.tipo = CHAVE_INT;
    c.v.i = v;
    return c;
}

/* Le o arquivo inteiro (so para comparar dois indices pequenos no teste). */
static unsigned char *ler_arquivo(const char *caminho, size_t *n) {
    FILE *f = fopen(caminho, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long t = ftell(f);
    rewind(f);
    unsigned char *buf = malloc((size_t)t + 1);
    *n = fread(buf, 1, (size_t)t, f);
    fclose(f);
    return buf;
}

static bool mesmos_bytes(const char *a, const char *b) {
    size_t na, nb;
    unsigned char *x = ler_arquivo(a, &na), *y = ler_arquivo(b, &nb);
    bool igual = x && y && na == nb && !memcmp(x, y, na);
    free(x);
    free(y);
    return igual;
}

static INFO_INDICE info_teste(void) {
    INFO_INDICE info;
    memset(&info, 0, sizeof info);
    strcpy(info.leitor, "teste");
    strcpy(info.coluna, "valor");
    info.tamanho_dados = 12345;
    return info;
}

/* Salva, carrega, salva de novo e compara. Devolve a arvore carregada. */
static ARVORE *ida_e_volta(const ARVORE *a) {
    char erro[256];
    INFO_INDICE info = info_teste(), lido;
    CONFERE(indice_salvar(ARQ_A, &info, a, erro, sizeof erro));
    ARVORE *b = indice_carregar(ARQ_A, &lido, erro, sizeof erro);
    CONFERE(b != NULL);
    if (!b) { fprintf(stderr, "  %s\n", erro); return NULL; }
    CONFERE(arvore_validar(b, erro, sizeof erro));
    CONFERE(arvore_n_nos(b) == arvore_n_nos(a));
    CONFERE(arvore_n_offsets(b) == arvore_n_offsets(a));
    CONFERE(arvore_altura(b) == arvore_altura(a));
    CONFERE(!strcmp(lido.coluna, "valor") && lido.tamanho_dados == 12345);
    CONFERE(indice_salvar(ARQ_B, &info, b, erro, sizeof erro));
    CONFERE(mesmos_bytes(ARQ_A, ARQ_B));
    return b;
}


/* Altura maxima teorica para n nos (ABB: n). */
static double altura_maxima(TIPO_ARVORE tipo, double n) {
    if (tipo == ARVORE_AVL) return 1.4405 * log2(n + 2) - 0.3277;
    if (tipo == ARVORE_RN) return 2 * log2(n + 1);
    return n;
}

/* Insere a sequencia e confere altura, comparacoes, rotacoes e recoloracoes. */
static void caso(TIPO_ARVORE tipo, const int *seq, int n, uint32_t altura,
                 uint64_t comparacoes, uint64_t rotacoes, uint64_t recoloracoes) {
    ARVORE *a = arvore_criar(tipo, CHAVE_INT);
    for (int i = 0; i < n; i++) {
        CHAVE c = chave_int(seq[i]);
        arvore_inserir(a, &c, i);
    }
    CONTADORES c = arvore_contadores(a);
    char erro[256];
    bool ok = arvore_validar(a, erro, sizeof erro) && arvore_altura(a) == altura &&
              c.comparacoes == comparacoes && c.rotacoes == rotacoes && c.recoloracoes == recoloracoes;
    CONFERE(ok);
    if (!ok)
        fprintf(stderr, "  %s: altura %u, comparacoes %llu, rotacoes %llu, recoloracoes %llu\n",
                arvore_tipo_nome(tipo), arvore_altura(a), (unsigned long long)c.comparacoes,
                (unsigned long long)c.rotacoes, (unsigned long long)c.recoloracoes);
    arvore_apagar(&a);
}

static void testar_casos_a_mao(void) {
    const int linha[] = {1, 2, 3}, zigue[] = {3, 1, 2}, tio_vermelho[] = {2, 1, 3, 4};
    const int repetidas[] = {5, 5, 5, 5};
    /* ABB: 1,2,3 vira lista; 0+1+2 comparacoes. */
    caso(ARVORE_ABB, linha, 3, 3, 3, 0, 0);
    /* AVL: RR = 1 rotacao simples; LR = dupla (2 rotacoes). */
    caso(ARVORE_AVL, linha, 3, 2, 3, 1, 0);
    caso(ARVORE_AVL, zigue, 3, 2, 3, 2, 0);
    caso(ARVORE_AVL, tio_vermelho, 4, 3, 4, 0, 0);   /* 0+1+1+2 comparacoes */
    /* RN 1,2,3: raiz 1 pintada de preto (1); caso 3 no 3: pai preto, avo
     * vermelho (2) e 1 rotacao. */
    caso(ARVORE_RN, linha, 3, 2, 3, 1, 3);
    /* RN 3,1,2: caso 2 (rotacao no pai) + caso 3 (rotacao no avo). */
    caso(ARVORE_RN, zigue, 3, 2, 3, 2, 3);
    /* RN 2,1,3,4: caso 1 (tio vermelho): 3 recoloracoes, a raiz volta a
     * preto (+1), mais a raiz inicial (+1); nenhuma rotacao. */
    caso(ARVORE_RN, tio_vermelho, 4, 3, 4, 0, 5);
    /* Chave repetida: um no, nenhuma rotacao/recoloracao alem da raiz. */
    caso(ARVORE_ABB, repetidas, 4, 1, 3, 0, 0);
    caso(ARVORE_AVL, repetidas, 4, 1, 3, 0, 0);
    caso(ARVORE_RN, repetidas, 4, 1, 3, 0, 1);
}

/* Valida a arvore depois de cada insercao (pega erro em estado intermediario). */
static void testar_incremental(TIPO_ARVORE tipo) {
    ARVORE *a = arvore_criar(tipo, CHAVE_INT);
    char erro[256] = "";
    size_t erros = 0;
    for (int64_t i = 0; i < 3000; i++) {
        CHAVE c = chave_int((int64_t)(aleatorio() % 1000));
        arvore_inserir(a, &c, i);
        if (!arvore_validar(a, erro, sizeof erro)) erros++;
        if (arvore_altura(a) > altura_maxima(tipo, (double)arvore_n_nos(a))) erros++;
    }
    CONFERE(erros == 0);
    if (erros) fprintf(stderr, "  %s: %s\n", arvore_tipo_nome(tipo), erro);
    arvore_apagar(&a);
}

static void testar_aleatorio(TIPO_ARVORE tipo) {
    enum { N = 20000, FAIXA = 5000 };
    /* Referencia: para cada valor, quantos offsets e a soma deles. */
    static uint32_t quantos[FAIXA];
    static uint64_t soma[FAIXA];
    memset(quantos, 0, sizeof quantos);
    memset(soma, 0, sizeof soma);

    ARVORE *a = arvore_criar(tipo, CHAVE_INT);
    CONFERE(a != NULL);
    if (!a) return;
    for (int64_t i = 0; i < N; i++) {
        int64_t v = (int64_t)(aleatorio() % FAIXA) * 2;   /* so pares: impares nao existem */
        CHAVE c = chave_int(v);
        CONFERE(arvore_inserir(a, &c, i * 100));
        quantos[v / 2]++;
        soma[v / 2] += (uint64_t)(i * 100);
    }
    char erro[256];
    CONFERE(arvore_validar(a, erro, sizeof erro));
    uint64_t distintas = 0;
    for (int i = 0; i < FAIXA; i++) distintas += quantos[i] > 0;
    CONFERE(arvore_n_nos(a) == distintas);
    CONFERE(arvore_n_offsets(a) == N);
    CONFERE(arvore_altura(a) <= altura_maxima(tipo, (double)distintas));

    ARVORE *b = ida_e_volta(a);
    /* Buscas na original e na carregada devem dar o mesmo resultado. */
    ARVORE *arvs[2] = {a, b};
    for (int k = 0; k < 2 && arvs[k]; k++) {
        size_t erros = 0;
        for (int v = 0; v < FAIXA * 2; v++) {
            CHAVE c = chave_int(v);
            const ITEM *it = arvore_buscar(arvs[k], &c);
            if (v % 2) { erros += it != NULL; continue; }
            uint32_t q = quantos[v / 2];
            if (!q) { erros += it != NULL; continue; }
            if (!it || it->n_offsets != q) { erros++; continue; }
            uint64_t s = 0;
            for (uint32_t j = 0; j < it->n_offsets; j++) {
                s += (uint64_t)it->offsets[j];
                if (j && it->offsets[j] <= it->offsets[j - 1]) erros++;   /* ordem crescente */
            }
            erros += s != soma[v / 2];
        }
        CONFERE(erros == 0);
    }
    printf("  %-11s aleatorio: %llu chaves, altura %u, %llu comparacoes na insercao\n",
           arvore_tipo_nome(tipo), (unsigned long long)arvore_n_nos(a), arvore_altura(a),
           (unsigned long long)arvore_contadores(a).comparacoes);
    arvore_apagar(&a);
    arvore_apagar(&b);
}

static void testar_ordenado(TIPO_ARVORE tipo) {
    enum { N = 60000 };
    ARVORE *a = arvore_criar(tipo, CHAVE_INT);
    CONFERE(a != NULL);
    if (!a) return;
    for (int64_t i = 0; i < N; i++) {
        CHAVE c = chave_int(i);
        CONFERE(arvore_inserir(a, &c, i));
    }
    char erro[256];
    CONFERE(arvore_validar(a, erro, sizeof erro));
    if (tipo == ARVORE_ABB) CONFERE(arvore_altura(a) == N);   /* degenerou em lista */
    CONFERE(arvore_altura(a) <= altura_maxima(tipo, N));
    ARVORE *b = ida_e_volta(a);
    CONTADORES c = arvore_contadores(a);
    printf("  %-11s ordenado:  %d chaves, altura %u, %llu rotacoes, %llu recoloracoes\n",
           arvore_tipo_nome(tipo), N, arvore_altura(a),
           (unsigned long long)c.rotacoes, (unsigned long long)c.recoloracoes);
    arvore_apagar(&a);
    arvore_apagar(&b);
}

static void testar_tipos_chave(TIPO_ARVORE tipo) {
    /* Texto com chave ausente, como NACIONALIDADE vazia na STI. */
    const char *valores[] = {"BRASIL", "", "ARGENTINA", "BRASIL", "", "CHILE", "TEMPOR\xC1RIO"};
    ARVORE *a = arvore_criar(tipo, CHAVE_TEXTO);
    for (int i = 0; i < 7; i++) {
        CHAVE c;
        chave_de_texto(CHAVE_TEXTO, valores[i], &c);
        CONFERE(arvore_inserir(a, &c, i));
        chave_liberar(&c);
    }
    CONFERE(arvore_n_nos(a) == 5);
    ARVORE *b = ida_e_volta(a);
    CHAVE c;
    chave_de_texto(CHAVE_TEXTO, "", &c);
    const ITEM *it = b ? arvore_buscar(b, &c) : NULL;
    CONFERE(it && it->n_offsets == 2 && it->offsets[0] == 1 && it->offsets[1] == 4);
    chave_de_texto(CHAVE_TEXTO, "PERU", &c);
    CONFERE(b && arvore_buscar(b, &c) == NULL);
    chave_liberar(&c);
    arvore_apagar(&a);
    arvore_apagar(&b);
}

static void testar_corrupcao(TIPO_ARVORE tipo) {
    ARVORE *a = arvore_criar(tipo, CHAVE_INT);
    for (int64_t i = 0; i < 500; i++) {
        CHAVE c = chave_int((int64_t)(aleatorio() % 100));
        arvore_inserir(a, &c, i);
    }
    char erro[256];
    INFO_INDICE info = info_teste(), lido;
    CONFERE(indice_salvar(ARQ_A, &info, a, erro, sizeof erro));
    size_t n;
    unsigned char *bytes = ler_arquivo(ARQ_A, &n);

    /* Um byte trocado no meio dos nos. */
    bytes[n / 2] ^= 0x10;
    FILE *f = fopen(ARQ_B, "wb");
    fwrite(bytes, 1, n, f);
    fclose(f);
    ARVORE *b = indice_carregar(ARQ_B, &lido, erro, sizeof erro);
    CONFERE(b == NULL);
    arvore_apagar(&b);

    /* Arquivo cortado. */
    bytes[n / 2] ^= 0x10;
    f = fopen(ARQ_B, "wb");
    fwrite(bytes, 1, n - 20, f);
    fclose(f);
    b = indice_carregar(ARQ_B, &lido, erro, sizeof erro);
    CONFERE(b == NULL);
    arvore_apagar(&b);

    free(bytes);
    arvore_apagar(&a);
}

int main(void) {
    testar_casos_a_mao();
    for (int t = 0; t < QTD_TIPOS_ARVORE; t++) {
        TIPO_ARVORE tipo = (TIPO_ARVORE)t;
        if (!arvore_implementada(tipo)) {
            printf("  %-11s (ainda nao implementada)\n", arvore_tipo_nome(tipo));
            continue;
        }
        testar_incremental(tipo);
        testar_aleatorio(tipo);
        testar_ordenado(tipo);
        testar_tipos_chave(tipo);
        testar_corrupcao(tipo);
    }
    remove(ARQ_A);
    remove(ARQ_B);
    printf("%d/%d verificacoes ok\n", total - falhas, total);
    return falhas ? EXIT_FAILURE : EXIT_SUCCESS;
}
