/* Testes dos modulos de base: chave, E/S binaria, item e leitor.
 * Rode com: make teste */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "chave.h"
#include "binario.h"
#include "item.h"
#include "leitor.h"
#include "csv.h"

static int falhas = 0, total = 0;

#define CONFERE(cond) do { \
    total++; \
    if (!(cond)) { falhas++; fprintf(stderr, "FALHOU %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

/* Compara as chaves vindas de dois textos do mesmo tipo. */
static int cmp_textos(TIPO_CHAVE t, const char *a, const char *b) {
    CHAVE ca, cb;
    if (!chave_de_texto(t, a, &ca) || !chave_de_texto(t, b, &cb)) { fprintf(stderr, "parse\n"); exit(2); }
    int r = chave_comparar(&ca, &cb);
    chave_liberar(&ca);
    chave_liberar(&cb);
    return r;
}

static void testar_chave(void) {
    CHAVE c;
    CONFERE(cmp_textos(CHAVE_INT, "999", "1000") < 0);      /* numerico, nao texto */
    CONFERE(cmp_textos(CHAVE_INT, "2028", "2028") == 0);
    CONFERE(cmp_textos(CHAVE_INT, "-5", "3") < 0);
    CONFERE(cmp_textos(CHAVE_DOUBLE, "0.0211637904862387", "0.0211637904862387") == 0);
    CONFERE(cmp_textos(CHAVE_DOUBLE, "1.13726e-06", "0.000001") > 0);
    CONFERE(cmp_textos(CHAVE_BOOL, "True", "true") == 0);   /* CSV x consulta */
    CONFERE(cmp_textos(CHAVE_BOOL, "False", "True") < 0);
    CONFERE(cmp_textos(CHAVE_TEXTO, "CONCERN", "MONITOR") < 0);
    CONFERE(cmp_textos(CHAVE_TEXTO, "AB", "ABC") < 0);
    CONFERE(cmp_textos(CHAVE_TEXTO, "\xC9", "Z") > 0);       /* byte >= 128 sem sinal */
    CONFERE(cmp_textos(CHAVE_INT, "", "-999999") < 0);       /* ausente e a menor */
    CONFERE(cmp_textos(CHAVE_TEXTO, "", "") == 0);
    CONFERE(!chave_de_texto(CHAVE_INT, "12a", &c));
    CONFERE(!chave_de_texto(CHAVE_INT, "3.5", &c));
    CONFERE(!chave_de_texto(CHAVE_BOOL, "talvez", &c));
    CONFERE(!chave_de_texto(CHAVE_DOUBLE, "inf", &c));
}

/* Grava itens de todos os tipos num arquivo temporario e le de volta. */
static void testar_binario_item(void) {
    FILE *f = tmpfile();
    CONFERE(f != NULL);
    if (!f) return;

    const TIPO_CHAVE tipos[] = {CHAVE_INT, CHAVE_DOUBLE, CHAVE_TEXTO, CHAVE_BOOL, CHAVE_TEXTO};
    const char *textos[] = {"2028", "0.0014655652786794", "TEMPOR\xC1RIO", "True", ""};
    const size_t n = sizeof(tipos) / sizeof(tipos[0]);
    ITEM itens[5];

    FLUXO_BIN w;
    bin_iniciar(&w, f);
    bin_escrever_texto16(&w, "year");
    for (size_t i = 0; i < n; i++) {
        CHAVE c;
        CONFERE(chave_de_texto(tipos[i], textos[i], &c));
        CONFERE(item_iniciar(&itens[i], &c, 104));
        chave_liberar(&c);
        for (int64_t k = 1; k <= 20; k++) CONFERE(item_adicionar_offset(&itens[i], 104 + k * 1000000007LL));
        bin_escrever_u8(&w, itens[i].chave.ausente);   /* papel das flags do no */
        item_escrever(&w, &itens[i]);
    }
    CONFERE(w.ok);

    rewind(f);
    FLUXO_BIN r;
    bin_iniciar(&r, f);
    char *nome = bin_ler_texto16(&r);
    CONFERE(nome && !strcmp(nome, "year"));
    free(nome);
    for (size_t i = 0; i < n; i++) {
        ITEM lido;
        bool ausente = bin_ler_u8(&r) != 0;
        CONFERE(item_ler(&r, tipos[i], ausente, &lido));
        CONFERE(chave_comparar(&lido.chave, &itens[i].chave) == 0);
        CONFERE(lido.n_offsets == itens[i].n_offsets);
        CONFERE(!memcmp(lido.offsets, itens[i].offsets, lido.n_offsets * sizeof(int64_t)));
        item_liberar(&lido);
        item_liberar(&itens[i]);
    }
    CONFERE(r.ok);
    CONFERE(r.hash == w.hash);   /* checksum igual na escrita e na leitura */
    fclose(f);
}

/* Le o dataset inteiro anotando o offset de cada registro; depois volta com
 * fseeko a cada offset (em ordem embaralhada) e confere se a linha lida e a
 * mesma. Tambem confere o hash dos bytes lidos contra o arquivo inteiro. */
static void testar_leitor(const char *nome, const char *caminho, size_t esperado) {
    const LEITOR_TIPO *tipo = leitor_tipo(nome);
    LEITOR *l = leitor_abrir(tipo, caminho);
    CONFERE(l != NULL);
    if (!l) return;

    size_t cap = 1024, n = 0;
    int64_t *offs = malloc(cap * sizeof *offs);
    uint64_t *hashes = malloc(cap * sizeof *hashes);   /* teste: so 16 bytes por registro */
    int64_t off;
    int estado;
    while ((estado = leitor_proximo(l, &off)) == 1) {
        if (n == cap) {
            cap *= 2;
            offs = realloc(offs, cap * sizeof *offs);
            hashes = realloc(hashes, cap * sizeof *hashes);
        }
        offs[n] = off;
        /* Reconstroi a linha pelos campos para ter uma assinatura do registro. */
        uint64_t h = FNV_INICIO;
        for (size_t c = 0; c < tipo->n_colunas; c++) {
            const char *v = leitor_campo(l, c);
            h = fnv1a(h, v, strlen(v) + 1);
        }
        hashes[n++] = h;
    }
    CONFERE(estado == 0);
    CONFERE(n == esperado);

    /* Hash do arquivo inteiro, lido em blocos, deve bater com o do leitor. */
    FILE *f = fopen(caminho, "rb");
    uint64_t h = FNV_INICIO, bytes = 0;
    char buf[65536];
    size_t lidos;
    while (f && (lidos = fread(buf, 1, sizeof buf, f)) > 0) { h = fnv1a(h, buf, lidos); bytes += lidos; }
    if (f) fclose(f);
    CONFERE(leitor_bytes_lidos(l) == bytes);
    CONFERE(leitor_hash_lido(l) == h);

    /* Acesso direto: passo primo para visitar fora de ordem. */
    size_t verificados = 0, erros = 0;
    for (size_t k = 0, i = 0; k < n; k++, i = (i + 7919) % n) {
        char *linha;
        if (leitor_ler_em(l, offs[i], &linha) != 1) { erros++; continue; }
        char *campos[64];
        if (!csv_separar(linha, tipo->delimitador, campos, tipo->n_colunas)) { erros++; free(linha); continue; }
        uint64_t hl = FNV_INICIO;
        for (size_t c = 0; c < tipo->n_colunas; c++) hl = fnv1a(hl, campos[c], strlen(campos[c]) + 1);
        if (hl != hashes[i]) erros++;
        verificados++;
        free(linha);
    }
    CONFERE(verificados == n);
    CONFERE(erros == 0);
    printf("  %s: %zu registros, %llu bytes, fseeko conferido em todos\n",
           nome, n, (unsigned long long)bytes);

    free(offs);
    free(hashes);
    leitor_fechar(&l);
}

int main(void) {
    testar_chave();
    testar_binario_item();
    testar_leitor("nasa", "dados/asteroids.csv", 89227);
    testar_leitor("sti", "dados/sti.csv", 11683);
    printf("%d/%d verificacoes ok\n", total - falhas, total);
    return falhas ? EXIT_FAILURE : EXIT_SUCCESS;
}
