#!/bin/sh
# Gera as saidas de exemplo da entrega (uma indexacao e uma busca simples e
# complexa por base). Rode a partir da raiz do repositorio, depois de `make`:
#   sh exemplos/gerar.sh
# Para cada comando, a saida de metricas fica em exemplos/<nome>.txt e o CSV
# exportado em exemplos/<nome>.csv. Os tempos (*_MS) variam a cada execucao.
set -eu
T=./trabalho
D=exemplos
I=indices          # os .idx ficam fora do git (.gitignore)

rodar() {  # rodar <nome> <argumentos...>
    nome=$1; shift
    { printf '$ %s' "$T"; printf ' %s' "$@"; printf '\n'; "$T" "$@"; } > "$D/$nome.txt"
}

# NASA
rodar nasa_indice_ano_avl --mode index --reader nasa --input dados/asteroids.csv \
    --tree avl --key year --index "$I/ano.avl.idx" --limit 0
rodar nasa_indice_sentry_rn --mode index --reader nasa --input dados/asteroids.csv \
    --tree rubro_negra --key on_sentry_list --index "$I/sentry.rb.idx" --limit 0
rodar nasa_busca_simples --mode search --reader nasa --input dados/asteroids.csv \
    --index "$I/ano.avl.idx" --query consultas/nasa_anos.txt --output "$D/nasa_busca_simples.csv"
rodar nasa_busca_complexa --mode search --reader nasa --input dados/asteroids.csv \
    --index "$I/ano.avl.idx" --index "$I/sentry.rb.idx" \
    --query consultas/nasa_multiplas.txt --output "$D/nasa_busca_complexa.csv"

# STI (os CSVs de saida mantem a codificacao Windows-1252 da base)
rodar sti_indice_uf_abb --mode index --reader sti --input dados/sti.csv \
    --tree abb --key UF_ATENDIMENTO --index "$I/uf.abb.idx"
rodar sti_indice_nacionalidade_avl --mode index --reader sti --input dados/sti.csv \
    --tree avl --key NACIONALIDADE --index "$I/nacionalidade.avl.idx"
rodar sti_indice_total_rn --mode index --reader sti --input dados/sti.csv \
    --tree rubro_negra --key TOTAL --index "$I/total.rb.idx"
rodar sti_busca_simples --mode search --reader sti --input dados/sti.csv \
    --index "$I/uf.abb.idx" --query consultas/sti_ufs.txt --output "$D/sti_busca_simples.csv"
rodar sti_busca_complexa --mode search --reader sti --input dados/sti.csv \
    --index "$I/nacionalidade.avl.idx" --index "$I/uf.abb.idx" --index "$I/total.rb.idx" \
    --query consultas/sti_multiplas.txt --output "$D/sti_busca_complexa.csv"

echo "Exemplos gravados em $D/"
