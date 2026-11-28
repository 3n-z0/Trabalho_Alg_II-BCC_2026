#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "indice.h"
#include "binario.h"

static const char MAGIC[4] = {'I', 'D', 'X', '2'};
static const char MAGIC_FIM[4] = {'F', 'I', 'M', '2'};

#define FALHA(...) do { snprintf(erro, tam_erro, __VA_ARGS__); goto falha; } while (0)

bool indice_identificar_dados(const char *caminho, uint64_t *tamanho, int64_t *mtime) {
    struct stat st;
    if (stat(caminho, &st) != 0) return false;
    *tamanho = (uint64_t)st.st_size;
    *mtime = (int64_t)st.st_mtime;
    return true;
}

/* ---- gravacao ---- */

bool indice_salvar(const char *caminho, const INFO_INDICE *info, const ARVORE *arvore,
                   char *erro, size_t tam_erro) {
    size_t n = strlen(caminho);
    char *tmp = malloc(n + 5);
    FILE *f = NULL;
    if (!tmp) { snprintf(erro, tam_erro, "sem memoria"); return false; }
    memcpy(tmp, caminho, n);
    memcpy(tmp + n, ".tmp", 5);

    f = fopen(tmp, "wb");
    if (!f) FALHA("nao foi possivel criar %s", tmp);
    FLUXO_BIN b;
    bin_iniciar(&b, f);

    /* A. cabecalho do indice */
    bin_escrever_bytes(&b, MAGIC, 4);
    bin_escrever_u16(&b, INDICE_VERSAO);
    bin_escrever_u8(&b, (uint8_t)arvore_tipo(arvore));
    bin_escrever_u8(&b, (uint8_t)arvore_tipo_chave(arvore));
    bin_escrever_texto16(&b, info->leitor);
    bin_escrever_texto16(&b, info->coluna);
    bin_escrever_u16(&b, info->indice_coluna);
    bin_escrever_u64(&b, arvore_n_nos(arvore));
    bin_escrever_u64(&b, arvore_n_offsets(arvore));
    bin_escrever_u32(&b, arvore_altura(arvore));

    /* B. identificacao do arquivo de dados */
    bin_escrever_u64(&b, info->tamanho_dados);
    bin_escrever_i64(&b, info->mtime_dados);
    bin_escrever_u32(&b, info->tam_cabecalho);
    bin_escrever_u64(&b, info->hash_cabecalho);
    bin_escrever_u64(&b, info->bytes_indexados);
    bin_escrever_u64(&b, info->hash_indexado);
    bin_escrever_u64(&b, info->registros_lidos);
    bin_escrever_u64(&b, info->limite);

    /* C. nos */
    if (!arvore_salvar_nos(arvore, &b)) FALHA("erro ao gravar os nos em %s", tmp);

    /* D. rodape: o checksum cobre tudo o que veio antes dele */
    bin_escrever_bytes(&b, MAGIC_FIM, 4);
    uint64_t checksum = b.hash;
    bin_escrever_u64(&b, checksum);
    if (!b.ok) FALHA("erro de escrita em %s", tmp);

    FILE *g = f;
    f = NULL;
    if (fclose(g) != 0) FALHA("erro ao fechar %s", tmp);
    if (rename(tmp, caminho) != 0) FALHA("nao foi possivel renomear %s para %s", tmp, caminho);
    free(tmp);
    return true;
falha:
    if (f) fclose(f);
    remove(tmp);
    free(tmp);
    return false;
}

/* ---- leitura ---- */

static bool ler_texto(FLUXO_BIN *b, char *destino, size_t tam) {
    char *s = bin_ler_texto16(b);
    if (!s) return false;
    bool cabe = strlen(s) < tam;
    if (cabe) strcpy(destino, s);
    free(s);
    return cabe;
}

ARVORE *indice_carregar(const char *caminho, INFO_INDICE *info, char *erro, size_t tam_erro) {
    ARVORE *arvore = NULL;
    memset(info, 0, sizeof *info);
    FILE *f = fopen(caminho, "rb");
    if (!f) FALHA("nao foi possivel abrir o indice %s", caminho);
    FLUXO_BIN b;
    bin_iniciar(&b, f);

    /* A */
    char magic[4];
    bin_ler_bytes(&b, magic, 4);
    if (!b.ok || memcmp(magic, MAGIC, 4)) FALHA("%s nao e um arquivo de indice", caminho);
    uint16_t versao = bin_ler_u16(&b);
    if (versao != INDICE_VERSAO) FALHA("%s: versao %u nao suportada", caminho, versao);
    uint8_t tipo_arv = bin_ler_u8(&b), tipo_ch = bin_ler_u8(&b);
    if (tipo_arv >= QTD_TIPOS_ARVORE || tipo_ch >= QTD_TIPOS_CHAVE) FALHA("%s: cabecalho invalido", caminho);
    info->tipo_arvore = (TIPO_ARVORE)tipo_arv;
    info->tipo_chave = (TIPO_CHAVE)tipo_ch;
    if (!ler_texto(&b, info->leitor, sizeof info->leitor) ||
        !ler_texto(&b, info->coluna, sizeof info->coluna)) FALHA("%s: cabecalho invalido", caminho);
    info->indice_coluna = bin_ler_u16(&b);
    info->n_nos = bin_ler_u64(&b);
    info->n_offsets = bin_ler_u64(&b);
    info->altura = bin_ler_u32(&b);

    /* B */
    info->tamanho_dados = bin_ler_u64(&b);
    info->mtime_dados = bin_ler_i64(&b);
    info->tam_cabecalho = bin_ler_u32(&b);
    info->hash_cabecalho = bin_ler_u64(&b);
    info->bytes_indexados = bin_ler_u64(&b);
    info->hash_indexado = bin_ler_u64(&b);
    info->registros_lidos = bin_ler_u64(&b);
    info->limite = bin_ler_u64(&b);
    if (!b.ok) FALHA("%s: cabecalho incompleto", caminho);

    /* C */
    if (!arvore_implementada(info->tipo_arvore))
        FALHA("%s: arvore %s ainda nao implementada", caminho, arvore_tipo_nome(info->tipo_arvore));
    arvore = arvore_carregar_nos(info->tipo_arvore, info->tipo_chave, info->n_nos, &b);
    if (!arvore) FALHA("%s: nos corrompidos ou incompletos", caminho);
    if (arvore_n_offsets(arvore) != info->n_offsets || arvore_altura(arvore) != info->altura)
        FALHA("%s: contagens dos nos nao batem com o cabecalho", caminho);

    /* D */
    char fim[4];
    bin_ler_bytes(&b, fim, 4);
    uint64_t esperado = b.hash;
    uint64_t checksum = bin_ler_u64(&b);
    if (!b.ok || memcmp(fim, MAGIC_FIM, 4)) FALHA("%s: rodape ausente (arquivo truncado?)", caminho);
    if (checksum != esperado) FALHA("%s: checksum invalido (arquivo corrompido)", caminho);
    if (fgetc(f) != EOF) FALHA("%s: bytes sobrando depois do rodape", caminho);

    fclose(f);
    return arvore;
falha:
    if (f) fclose(f);
    arvore_apagar(&arvore);
    return NULL;
}

/* ---- conferencia do arquivo de dados ---- */

/* FNV-1a dos n primeiros bytes do arquivo, lido em blocos. */
static bool hash_prefixo(FILE *f, uint64_t n, uint64_t *hash) {
    char buf[1 << 16];
    uint64_t h = FNV_INICIO;
    while (n > 0) {
        size_t pedir = n < sizeof buf ? (size_t)n : sizeof buf;
        size_t lidos = fread(buf, 1, pedir, f);
        if (lidos != pedir) return false;
        h = fnv1a(h, buf, lidos);
        n -= lidos;
    }
    *hash = h;
    return true;
}

bool indice_conferir_dados(const INFO_INDICE *info, const char *caminho_dados, bool forcar_hash,
                           bool *hash_conferido, char *erro, size_t tam_erro) {
    FILE *f = NULL;
    *hash_conferido = false;
    uint64_t tamanho;
    int64_t mtime;
    if (!indice_identificar_dados(caminho_dados, &tamanho, &mtime))
        FALHA("nao foi possivel acessar %s", caminho_dados);
    if (tamanho != info->tamanho_dados)
        FALHA("%s mudou de tamanho desde a indexacao (%llu -> %llu bytes): reconstrua o indice",
              caminho_dados, (unsigned long long)info->tamanho_dados, (unsigned long long)tamanho);

    f = fopen(caminho_dados, "rb");
    if (!f) FALHA("nao foi possivel abrir %s", caminho_dados);
    uint64_t h;
    if (!hash_prefixo(f, info->tam_cabecalho, &h) || h != info->hash_cabecalho)
        FALHA("o cabecalho de %s nao e o do arquivo indexado", caminho_dados);

    if (forcar_hash || mtime != info->mtime_dados) {
        /* O arquivo foi tocado (ou foi pedido --verify): confere o conteudo. */
        rewind(f);
        if (!hash_prefixo(f, info->bytes_indexados, &h) || h != info->hash_indexado)
            FALHA("o conteudo de %s mudou desde a indexacao: reconstrua o indice", caminho_dados);
        *hash_conferido = true;
    }
    fclose(f);
    return true;
falha:
    if (f) fclose(f);
    return false;
}
