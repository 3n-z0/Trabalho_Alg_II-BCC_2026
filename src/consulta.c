#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>   /* ssize_t (getline) */
#include "consulta.h"

static char *copiar(const char *s, size_t n) {
    char *c = malloc(n + 1);
    if (!c) return NULL;
    memcpy(c, s, n);
    c[n] = '\0';
    return c;
}

bool consulta_ler(const char *caminho, CONSULTA *c, char *erro, size_t tam_erro) {
    memset(c, 0, sizeof *c);
    FILE *f = fopen(caminho, "rb");
    if (!f) { snprintf(erro, tam_erro, "nao foi possivel abrir a consulta %s", caminho); return false; }

    size_t capacidade = 0, n_linha = 0;
    char *linha = NULL;
    size_t tam_buf = 0;
    ssize_t lidos;
    bool ok = true;
    while (ok && (lidos = getline(&linha, &tam_buf, f)) != -1) {
        n_linha++;
        size_t n = (size_t)lidos;
        while (n && (linha[n - 1] == '\n' || linha[n - 1] == '\r')) n--;
        linha[n] = '\0';
        if (n == 0 || linha[0] == '#') continue;

        /* KEY|coluna|valor */
        char *p1 = strchr(linha, '|');
        char *p2 = p1 ? strchr(p1 + 1, '|') : NULL;
        if (!p1 || !p2 || (size_t)(p1 - linha) != 3 || strncmp(linha, "KEY", 3) || p2 == p1 + 1) {
            snprintf(erro, tam_erro, "%s, linha %zu: esperado KEY|coluna|valor", caminho, n_linha);
            ok = false;
            break;
        }
        if (c->n == capacidade) {
            size_t nova = capacidade ? capacidade * 2 : 16;
            TERMO *t = realloc(c->termos, nova * sizeof *t);
            if (!t) { snprintf(erro, tam_erro, "sem memoria"); ok = false; break; }
            c->termos = t;
            capacidade = nova;
        }
        TERMO *t = &c->termos[c->n];
        t->coluna = copiar(p1 + 1, (size_t)(p2 - p1 - 1));
        t->valor = copiar(p2 + 1, strlen(p2 + 1));
        t->linha = n_linha;
        if (!t->coluna || !t->valor) {
            free(t->coluna);
            free(t->valor);
            snprintf(erro, tam_erro, "sem memoria");
            ok = false;
            break;
        }
        c->n++;
    }
    if (ok && ferror(f)) { snprintf(erro, tam_erro, "erro ao ler %s", caminho); ok = false; }
    free(linha);
    fclose(f);
    if (!ok) consulta_liberar(c);
    return ok;
}

void consulta_liberar(CONSULTA *c) {
    if (!c) return;
    for (size_t i = 0; i < c->n; i++) {
        free(c->termos[i].coluna);
        free(c->termos[i].valor);
    }
    free(c->termos);
    c->termos = NULL;
    c->n = 0;
}
