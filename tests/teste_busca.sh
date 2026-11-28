#!/bin/sh
# Teste ponta a ponta do modo search (make teste-busca).
#  1. indexa as colunas usadas nas consultas com as tres arvores;
#  2. roda cada consulta de consultas/ e compara a saida, byte a byte, com o
#     oraculo de forca bruta (tests/oraculo_busca.py) e entre as arvores;
#  3. confere os erros esperados (indice de outra coluna, coluna sem indice,
#     arquivo de dados alterado) e a reconferencia por hash apos um touch.
# Os indices e saidas ficam em tests/tmp_busca/ (apagado no fim).

cd "$(dirname "$0")/.." || exit 1
T=tests/tmp_busca
rm -rf "$T"; mkdir -p "$T"
falhas=0; total=0

ok()    { total=$((total + 1)); echo "  ok    $1"; }
falha() { total=$((total + 1)); falhas=$((falhas + 1)); echo "  FALHA $1"; }

indexar() {  # leitor entrada coluna arvore
    ./trabalho --mode index --reader "$1" --input "$2" --key "$3" --tree "$4" \
        --index "$T/$3.$4.idx" > "$T/log" 2>&1 || { cat "$T/log"; falha "indexar $3 ($4)"; }
}

# busca NOME LEITOR ENTRADA CONSULTA ARVORES COLUNAS...
# Roda a consulta com cada arvore e compara com o oraculo.
busca() {
    nome=$1; leitor=$2; entrada=$3; consulta=$4; arvores=$5; shift 5
    python3 tests/oraculo_busca.py "$leitor" "$entrada" "$consulta" "$T/$nome.esperado.csv"
    for arv in $arvores; do
        args=""
        for col in "$@"; do args="$args --index $T/$col.$arv.idx"; done
        # shellcheck disable=SC2086
        ./trabalho --mode search --reader "$leitor" --input "$entrada" $args \
            --query "$consulta" --output "$T/$nome.$arv.csv" > "$T/$nome.$arv.out" 2> "$T/$nome.$arv.err"
        if ! grep -q '^STATUS=OK' "$T/$nome.$arv.out"; then
            cat "$T/$nome.$arv.err"; falha "$nome ($arv): STATUS"
        elif cmp -s "$T/$nome.esperado.csv" "$T/$nome.$arv.csv"; then
            n=$(grep '^OUTPUT_RECORDS=' "$T/$nome.$arv.out" | cut -d= -f2)
            ok "$nome ($arv): $n registros iguais ao oraculo"
        else
            falha "$nome ($arv): saida diferente do oraculo"
        fi
    done
}

espera_erro() {  # descricao trecho-da-mensagem comando...
    desc=$1; trecho=$2; shift 2
    "$@" > "$T/e.out" 2> "$T/e.err"
    if [ $? -ne 0 ] && grep -q '^STATUS=ERRO' "$T/e.out" && grep -q "$trecho" "$T/e.err"; then
        ok "erro esperado: $desc"
    else
        falha "erro esperado: $desc"; cat "$T/e.out" "$T/e.err"
    fi
}

NASA=dados/asteroids.csv
STI=dados/sti.csv

echo "== indexando"
for arv in abb avl rubro_negra; do
    for col in year on_sentry_list threat_category absolute_magnitude asteroid_designation; do
        indexar nasa $NASA $col $arv
    done
    for col in UF_ATENDIMENTO NACIONALIDADE TOTAL CLASSIFICACAO; do
        indexar sti $STI $col $arv
    done
done
# close_approach_date na ABB leva ~70 s (pior caso): so AVL e rubro-negra.
for arv in avl rubro_negra; do indexar nasa $NASA close_approach_date $arv; done

echo "== buscas"
busca nasa_anos      nasa $NASA consultas/nasa_anos.txt      "abb avl rubro_negra" year
busca nasa_bordas    nasa $NASA consultas/nasa_bordas.txt    "abb avl rubro_negra" year
busca nasa_multiplas nasa $NASA consultas/nasa_multiplas.txt "abb avl rubro_negra" year on_sentry_list
busca nasa_complexa4 nasa $NASA consultas/nasa_complexa4.txt "avl rubro_negra" \
    threat_category absolute_magnitude asteroid_designation close_approach_date
busca sti_ufs        sti $STI consultas/sti_ufs.txt          "abb avl rubro_negra" UF_ATENDIMENTO
busca sti_multiplas  sti $STI consultas/sti_multiplas.txt    "abb avl rubro_negra" NACIONALIDADE UF_ATENDIMENTO TOTAL
busca sti_acentos    sti $STI consultas/sti_acentos_cp1252.txt "abb avl rubro_negra" CLASSIFICACAO NACIONALIDADE

# Arvores diferentes na mesma busca complexa tambem valem.
./trabalho --mode search --reader nasa --input $NASA --index $T/year.abb.idx \
    --index $T/on_sentry_list.rubro_negra.idx --query consultas/nasa_multiplas.txt \
    --output "$T/mista.csv" > /dev/null 2>&1
if cmp -s "$T/mista.csv" "$T/nasa_multiplas.esperado.csv"; then ok "complexa com abb + rubro_negra"
else falha "complexa com abb + rubro_negra"; fi

# Metricas da busca de bordas: 5 termos, 3 chaves achadas, a repetida nao duplica.
if grep -q '^QUERY_KEYS=5$' "$T/nasa_bordas.avl.out" && grep -q '^FOUND_KEYS=3$' "$T/nasa_bordas.avl.out"; then
    ok "bordas: QUERY_KEYS=5 e FOUND_KEYS=3"
else falha "bordas: metricas"; cat "$T/nasa_bordas.avl.out"; fi

echo "== erros"
espera_erro "coluna da consulta sem indice" "nao tem indice" \
    ./trabalho --mode search --reader nasa --input $NASA --index $T/year.avl.idx \
    --query consultas/nasa_multiplas.txt --output "$T/x.csv"
espera_erro "dois indices da mesma coluna" "mesma coluna" \
    ./trabalho --mode search --reader nasa --input $NASA --index $T/year.avl.idx \
    --index $T/year.abb.idx --query consultas/nasa_anos.txt --output "$T/x.csv"
espera_erro "indice de outro dataset" "reader" \
    ./trabalho --mode search --reader sti --input $STI --index $T/year.avl.idx \
    --query consultas/nasa_anos.txt --output "$T/x.csv"
espera_erro "arquivo que nao e indice" "nao e um arquivo de indice" \
    ./trabalho --mode search --reader nasa --input $NASA --index $NASA \
    --query consultas/nasa_anos.txt --output "$T/x.csv"

# Copia da STI: indexa, toca (mtime muda, conteudo igual) e altera um byte.
cp $STI "$T/sti_copia.csv"
./trabalho --mode index --reader sti --input "$T/sti_copia.csv" --tree avl --key UF_ATENDIMENTO \
    --index "$T/copia.idx" > /dev/null
sleep 1; touch "$T/sti_copia.csv"
./trabalho --mode search --reader sti --input "$T/sti_copia.csv" --index "$T/copia.idx" \
    --query consultas/sti_ufs.txt --output "$T/x.csv" > "$T/e.out" 2>&1
if grep -q '^STATUS=OK' "$T/e.out" && grep -q '^DATA_HASH_CHECKED=1' "$T/e.out"; then
    ok "apos touch: hash reconferido e indice aceito"
else falha "apos touch"; cat "$T/e.out"; fi
# Troca "AC;" por "AX;" na primeira linha de dados: mesmo tamanho, outro conteudo.
python3 -c "
import sys; p=sys.argv[1]; b=open(p,'rb').read(); i=b.index(b'\nAC;')+2
open(p,'wb').write(b[:i]+b'X'+b[i+1:])" "$T/sti_copia.csv"
espera_erro "dados alterados com o mesmo tamanho" "mudou" \
    ./trabalho --mode search --reader sti --input "$T/sti_copia.csv" --index "$T/copia.idx" \
    --query consultas/sti_ufs.txt --output "$T/x.csv"
espera_erro "--verify com dados alterados" "mudou" \
    ./trabalho --mode search --reader sti --input "$T/sti_copia.csv" --index "$T/copia.idx" \
    --query consultas/sti_ufs.txt --output "$T/x.csv" --verify

rm -rf "$T"
echo "$((total - falhas))/$total verificacoes ok"
[ $falhas -eq 0 ]
