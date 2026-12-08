# Trabalho_Alg_II-BCC_2026

Projeto 2 da disciplina SCC0202 – Algoritmos e Estruturas de Dados I (Bacharelado em Ciência de Computação, ICMC-USP): **índices em disco com árvores de busca**.

O programa constrói índices sobre uma coluna de um arquivo CSV usando uma de três árvores implementadas pelo grupo — **ABB** (sem balanceamento), **AVL** e **rubro-negra** —, grava o índice em disco e depois o usa para buscar registros **sem carregar o arquivo de dados na memória**: a árvore devolve os offsets (posição em bytes) dos registros, e só esses registros são lidos, com `fseeko`.

- **Indexação:** o CSV é lido um registro por vez; para cada registro, a chave da coluna escolhida e o offset do início da linha são inseridos na árvore. Há **um nó por chave distinta**, com a coleção de offsets de todos os registros que têm essa chave.
- **Busca simples:** um índice e uma ou mais chaves da sua coluna.
- **Busca complexa:** dois ou mais índices de colunas diferentes; o resultado é a **união (OU)** dos termos, sem repetir registros (a identidade de um registro é o seu offset).

## Dados

São as duas bases do Projeto 1:

| | NASA (`dados/asteroids.csv`) | STI (`dados/sti.csv`) |
|---|---|---|
| Conteúdo | aproximações de asteroides, 2020–2100 | movimentos migratórios da Polícia Federal, janeiro de 2026 |
| Registros (sem cabeçalho) | 89.227 | 11.683 |
| Tamanho | 16.643.706 bytes | 368.170 bytes |
| Formato | separador `,`, 20 colunas, ASCII, CRLF | separador `;`, 5 colunas, Windows-1252, CRLF |
| SHA-256 | `be86bc6c2f1fb8670faa691d050c7900f67b2f851bd612f7ed5277cd5c3e54d6` | `1ecdb13cb54689da72d04277be61f92c0a2c6a7612ef0a8a6a52c82979cd7f0a` |
| Origem | e-Disciplinas (`asteroid_dataset_20251019.csv`) | [STI – Sistema de tráfego internacional](https://dados.gov.br/dados/conjuntos-dados/sti---sistema-de-trafego-internacional), arquivo `STI_2026_01.csv` |

Cada coluna tem um tipo, que define como as chaves são comparadas (como inteiro, `999 < 1000`; como texto seria `"1000" < "999"`):

| Leitor | Colunas e tipos |
|---|---|
| `nasa` | **int:** `year`, `month`, `days_until_approach`, `panic_level` · **double:** `distance_au`, `velocity_km_s`, `absolute_magnitude`, `risk_score`, `sentry_*` · **bool:** `is_past_event`, `is_future_event`, `on_sentry_list` · **texto:** `asteroid_designation`, `asteroid_fullname`, `close_approach_date`, `threat_category`, `panic_verdict` |
| `sti` | **int:** `TOTAL` · **texto:** `UF_ATENDIMENTO`, `TIPO`, `CLASSIFICACAO`, `NACIONALIDADE` |

Booleanos aceitam `True`/`False`, `true`/`false` ou `1`/`0`, sem diferenciar maiúsculas. Textos são comparados byte a byte, exatamente como estão no CSV (inclusive espaços e acentos em Windows-1252). **Campo vazio** vira a *chave ausente*: todos os registros com a coluna vazia ficam num mesmo nó, e essa chave é menor que qualquer valor.

## Compilação

```bash
make              # gera ./trabalho
make teste        # testes de unidade (chaves, E/S binaria, leitor, arvores)
make teste-busca  # busca ponta a ponta contra um oraculo de forca bruta (~15 s)
make debug        # ./trabalho com AddressSanitizer/UBSan
make clean
```

Requer `gcc` com C99 e uma biblioteca POSIX (`fseeko`, `ftello`, `getline`, `clock_gettime`); compila sem avisos com `-Wall -Wextra -pedantic`. O Makefile define `_FILE_OFFSET_BITS=64`, para offsets acima de 2 GB.

## Uso

### Indexação

```bash
./trabalho --mode index --reader nasa --input dados/asteroids.csv \
           --tree avl --key year --index indices/ano.avl.idx --limit 0
```

| Opção | Significado |
|---|---|
| `--reader` | `nasa` ou `sti` |
| `--input` | arquivo de dados (CSV) |
| `--tree` | `abb`, `avl` ou `rubro_negra` |
| `--key` | coluna indexada (nome exato do cabeçalho) |
| `--index` | arquivo de índice a criar |
| `--limit N` | indexa só os N primeiros registros (`0` ou ausente = base inteira) |

### Busca

```bash
# simples: um indice
./trabalho --mode search --reader nasa --input dados/asteroids.csv \
           --index indices/ano.avl.idx \
           --query consultas/nasa_anos.txt --output resultados/anos.csv

# complexa: dois ou mais indices, de colunas diferentes
./trabalho --mode search --reader nasa --input dados/asteroids.csv \
           --index indices/ano.avl.idx --index indices/sentry.rb.idx \
           --query consultas/nasa_multiplas.txt --output resultados/multiplas.csv
```

| Opção | Significado |
|---|---|
| `--index` | índice já salvo; pode aparecer várias vezes. A árvore e a coluna vêm do próprio arquivo. Índices de árvores diferentes podem ser combinados. |
| `--query` | arquivo de consultas |
| `--output` | CSV de saída, no formato do original: mesmo cabeçalho, delimitador, colunas e quebra de linha, com as linhas copiadas byte a byte |
| `--verify` | recalcula o hash do arquivo de dados e valida as propriedades de cada árvore carregada (mais lento) |

Toda coluna citada na consulta precisa de um `--index`. Os registros saem **na ordem em que aparecem no arquivo de dados** (offsets crescentes).

### Arquivo de consultas

Um termo por linha:

```
KEY|year|2028
KEY|on_sentry_list|true
```

- O valor é tudo o que vem depois do segundo `|` (os espaços não são cortados; `asteroid_fullname` começa com espaços).
- As consultas são por **igualdade exata**, convertida para o tipo da coluna.
- `KEY|coluna|` (valor vazio) busca os registros com a coluna vazia.
- Chave inexistente dá zero resultados, sem erro. Valor inválido para o tipo (ex.: `year=abc`) gera um aviso e também dá zero resultados.
- Chave repetida na consulta não repete registros na saída.
- Linhas em branco e começando com `#` são ignoradas.
- Para a STI, o arquivo de consultas deve estar em Windows-1252, como os dados (ex.: `consultas/sti_acentos_cp1252.txt`).

## Métricas

O programa imprime as métricas na saída padrão, no formato `NOME=VALOR`; primeiro as pedidas no enunciado, na mesma ordem, depois as extras. Em caso de erro imprime `STATUS=ERRO`, explica a causa na saída de erro e termina com código diferente de zero.

### Indexação

| Métrica | Significado |
|---|---|
| `TREE`, `KEY` | árvore e coluna |
| `INPUT_RECORDS` | registros lidos do CSV |
| `INDEXED_RECORDS` | registros inseridos (menos os de chave inválida para o tipo) |
| `DISTINCT_KEYS` | chaves distintas = nós da árvore |
| `TREE_HEIGHT` | altura final |
| `INSERT_COMPARISONS` | comparações de chave na construção |
| `ROTATIONS` | rotações (AVL e rubro-negra; `0` na ABB) |
| `RECOLORS` | mudanças de cor (só rubro-negra) |
| `BUILD_MS` | tempo **só das inserções na árvore** |
| `SAVE_INDEX_MS` | tempo de gravação do índice |
| `READ_MS` *(extra)* | tempo de ler e separar o CSV, separado de `BUILD_MS` para que o custo de disco não esconda a diferença entre as árvores |
| `INVALID_KEYS` *(extra)* | registros ignorados por chave inválida para o tipo |
| `TOTAL_MS` *(extra)* | tempo total do modo |

### Busca

| Métrica | Significado |
|---|---|
| `INDEX_COUNT` | índices carregados |
| `QUERY_KEYS` | termos da consulta (repetidos contam) |
| `SEARCH_COMPARISONS` | comparações de chave nas buscas |
| `MATCHED_OFFSETS` | offsets encontrados, **com** repetições |
| `OUTPUT_RECORDS` | registros únicos gravados |
| `LOAD_INDEX_MS` | ler os `.idx` e reconstruir as árvores |
| `SEARCH_MS` | **só as descidas nas árvores** |
| `FETCH_MS` | `fseeko` e leitura de cada registro |
| `WRITE_MS` | gravação do CSV de saída |
| `TOTAL_MS` | tempo total do modo |
| `SEARCH_TYPE`, `TREES`, `KEYS` *(extras)* | simples ou complexa; árvore e coluna de cada índice |
| `FOUND_KEYS` *(extra)* | termos que encontraram a chave |
| `DUPLICATES_REMOVED` *(extra)* | `MATCHED_OFFSETS - OUTPUT_RECORDS` |
| `UNION_MS` *(extra)* | juntar, ordenar e eliminar offsets repetidos |
| `VERIFY_MS` *(extra)* | conferir se o arquivo de dados é o indexado (e as árvores, com `--verify`) |
| `DATA_HASH_CHECKED` *(extra)* | `1` se o hash do arquivo de dados foi recalculado |

### Convenções

- **Altura:** árvore vazia = 0, um nó só = 1 (conta **nós** no caminho mais longo).
- **Comparações:** cada comparação de três vias entre chaves (`<`, `=` ou `>`) conta 1.
- **Rotações:** rotações elementares; uma rotação dupla conta 2.
- **Recolorações:** só mudanças efetivas de cor. O nó novo da rubro-negra já nasce vermelho (não conta); pintar de preto uma raiz já preta não conta. Por isso inserir sempre a mesma chave dá `RECOLORS=1` (a primeira raiz, de vermelho para preto).
- Métricas que não se aplicam a uma árvore são `0`.
- Os tempos vêm de um relógio monotônico (`clock_gettime`) em milissegundos. Com poucas chaves, `SEARCH_MS` fica na casa dos microssegundos, perto da resolução do relógio; nesses casos a comparação entre as árvores se apoia em `SEARCH_COMPARISONS`.

## As árvores

As três têm um nó por chave distinta, com o `ITEM` (chave + vetor de offsets), e se apresentam ao resto do programa pela mesma interface (`ARVORE_OPS`, em `arvore.h`). Chave repetida só acrescenta o offset ao nó existente: não cria nó, não rotaciona e não muda cores.

| | ABB | AVL | Rubro-negra |
|---|---|---|---|
| Balanceamento | nenhum | \|h(esq) − h(dir)\| ≤ 1 em todo nó | propriedades de cor (Cormen et al., cap. 13) |
| Metadado por nó | — | altura (folha = 1) | cor e ponteiro para o pai |
| Inserção | iterativa | iterativa, guardando o caminho; sobe atualizando alturas e para na primeira rotação (simples ou dupla) ou quando a altura não muda | iterativa; correção pelos casos "tio vermelho" (recolore e sobe), "zigue-zague" e "em linha" (no máximo 2 rotações) |
| Altura | mantida na inserção | altura da raiz | medida percorrendo a árvore (as rotações mudam profundidades) e guardada até a próxima inserção |
| Altura máxima | n | ≈ 1,44 log₂ n | 2 log₂(n + 1) |

A rubro-negra é a **tradicional** (equivalente a uma árvore 2-3-4), não a *left-leaning*.

Nenhuma operação é recursiva: com chaves que chegam ordenadas (como `year` e `close_approach_date` da NASA, ou `UF_ATENDIMENTO` da STI), a ABB degenera em uma lista com a altura igual ao número de chaves — em `close_approach_date`, 89.094 níveis —, o que estouraria a pilha de execução. Salvar, carregar e validar usam uma pilha explícita (`pilha.c`), e a liberação gira a árvore e libera nó a nó, sem pilha nenhuma.

## Arquivo de índice (`.idx`)

Binário, com inteiros little-endian de tamanho fixo gravados campo a campo (nunca `fwrite` de uma struct, cujo *padding* muda entre máquinas). Nenhum ponteiro é gravado.

```
A. cabeçalho do índice
   "IDX2" | versão u16 | tipo da árvore u8 | tipo da chave u8
   leitor (u16 + bytes) | coluna (u16 + bytes) | posição da coluna u16
   nº de nós u64 | nº de offsets u64 | altura u32
B. identificação do arquivo de dados
   tamanho u64 | mtime i64 | tamanho do cabeçalho u32 | hash do cabeçalho u64
   bytes indexados u64 | hash dos bytes indexados u64 | registros lidos u64 | --limit u64
C. nós, em pré-ordem
   [flags u8] [metadado] [chave] [nº de offsets u32] [offsets i64 ...]
     flags:    bit 0 = tem filho esquerdo, bit 1 = tem filho direito, bit 2 = chave ausente
     metadado: nada (ABB), altura u8 (AVL), cor u8 (rubro-negra: 0 vermelho, 1 preto)
     chave:    int i64 | double (8 bytes IEEE-754) | bool u8 | texto (u32 + bytes) | nada se ausente
D. rodapé
   "FIM2" | checksum u64 (FNV-1a de todos os bytes anteriores)
```

**Como a forma da árvore é reconstruída:** os nós saem em pré-ordem (nó, subárvore esquerda, subárvore direita), e as flags dizem se cada um tem filhos. No carregamento, uma pilha guarda "qual pai está esperando filho, e de que lado": cada nó lido é pendurado nesse lugar, e é aí que nascem os ponteiros novos (e, na rubro-negra, o ponteiro para o pai). Alturas e cores vêm do arquivo e não são recalculadas. Salvar → carregar → salvar produz um arquivo **idêntico byte a byte** (verificado em `make teste`).

**Conferências no carregamento:** número mágico e versão, tipos válidos, nº de nós e de offsets, altura, rodapé e checksum (detecta arquivo truncado ou corrompido). A gravação usa `<índice>.tmp` e só renomeia no fim, para uma falha no meio não deixar um índice quebrado no lugar do antigo.

### O índice ainda vale para este arquivo de dados?

Na indexação, o leitor já passa por todos os bytes do CSV, então o hash FNV-1a desses bytes sai de graça e vai para o bloco B. Na busca, recalculá-lo exigiria ler o CSV inteiro, que é o que a busca deve evitar; por isso a conferência é em camadas:

1. **sempre** (barato): tamanho do arquivo e hash da linha de cabeçalho;
2. **se o `mtime` mudou, ou com `--verify`**: recalcula o hash dos bytes indexados.

Assim, um arquivo editado com o mesmo tamanho é rejeitado ("reconstrua o índice"), e um arquivo apenas copiado ou tocado (data nova, conteúdo igual) é aceito depois da reconferência (`DATA_HASH_CHECKED=1`). Também são rejeitados: índice de outro `--reader`, índice cuja coluna não corresponde ao esquema, dois índices da mesma coluna e offsets que não caem no início de um registro.

## Organização do código

| Módulo | Responsabilidade |
|---|---|
| `main.c` | lê os parâmetros e despacha para a indexação ou a busca |
| `args.c/.h` | leitura e validação da linha de comando |
| `indexacao.c/.h` | modo index: lê o CSV, monta a árvore, salva o índice e imprime as métricas |
| `busca.c/.h` | modo search: carrega e confere os índices, busca, faz a união, lê os registros por offset e grava a saída |
| `consulta.c/.h` | leitura do arquivo de consultas (`KEY\|coluna\|valor`) |
| `arvore.c/.h` | interface comum das árvores (`ARVORE_OPS`) e convenções das métricas |
| `abb.c/.h`, `avl.c/.h`, `rn.c/.h` | os três TADs: inserção, busca, persistência dos nós, validação e liberação |
| `item.c/.h` | `ITEM` de um nó: chave + vetor de offsets |
| `chave.c/.h` | chave tipada (int, double, texto, bool, ausente): conversão, comparação e E/S |
| `indice.c/.h` | formato do `.idx`: gravação, carregamento e conferência do arquivo de dados |
| `binario.c/.h` | E/S binária little-endian e hash FNV-1a |
| `leitor.c/.h` | leitor genérico de CSV: valida o cabeçalho, dá o offset de cada registro e lê um registro por offset |
| `leitor_nasa.c/.h`, `leitor_sti.c/.h` | esquema de cada dataset: delimitador, colunas e tipos |
| `csv.c/.h` | leitura e separação de registros CSV (do Projeto 1) |
| `pilha.c/.h` | pilha genérica, usada no lugar da recursão |
| `tempo.c/.h` | relógio monotônico em milissegundos (do Projeto 1) |

```
src/          codigo-fonte (.c e .h)
tests/        teste_base.c, teste_arvores.c, teste_busca.sh, oraculo_busca.py
dados/        os dois datasets
consultas/    arquivos de consulta de exemplo
indices/      indices gerados (ignorados pelo git)
resultados/   saidas das buscas (ignoradas pelo git)
exemplos/     saidas de exemplo da entrega e o script que as gera
```

Os scripts, dados e análises dos experimentos ficam no pacote da parte 4 da entrega (`parte4_dados_experimentais/`), fora deste repositório.

Para um dataset novo basta criar o seu esquema (`LEITOR_TIPO`, como em `leitor_sti.c`) e registrá-lo em `leitor.c`; para uma árvore nova, implementar `ARVORE_OPS` e registrá-la em `arvore.c`.

## Testes

- **`make teste`**
  - `teste_base`: conversão e comparação de chaves; E/S binária e checksum; leitura dos dois datasets inteiros, relendo **cada** registro com `fseeko` fora de ordem e conferindo que é o mesmo.
  - `teste_arvores` (para cada árvore): inserções aleatórias com repetição comparadas com uma referência; propriedades validadas após **cada** inserção; alturas dentro dos limites teóricos; contagens exatas de rotações e recolorações em casos feitos à mão; 60.000 chaves em ordem; salvar → carregar → salvar idêntico byte a byte; índice corrompido ou truncado rejeitado.
- **`make teste-busca`**: indexa com as três árvores, roda as consultas de `consultas/` e compara a saída, byte a byte, com `tests/oraculo_busca.py` (que filtra o CSV por força bruta) e entre as árvores; confere os erros esperados e a reconferência por hash após um `touch`.

## Exemplos

Executados com os arquivos de `dados/` e as consultas de `consultas/`. Os tempos (`*_MS`) foram omitidos porque variam a cada execução; das saídas são mostradas as primeiras linhas.

As saídas completas desses comandos estão em [`exemplos/`](exemplos/): para cada um, as métricas impressas (`*.txt`, com o comando na primeira linha e os tempos) e o CSV exportado (`*.csv`). Para gerá-las de novo, depois de `make`:

```bash
sh exemplos/gerar.sh
```

### NASA

#### Indexação de `year` com AVL e de `on_sentry_list` com rubro-negra

```bash
./trabalho --mode index --reader nasa --input dados/asteroids.csv --tree avl --key year --index indices/ano.avl.idx --limit 0
```
```
STATUS=OK
TREE=avl
KEY=year
INPUT_RECORDS=89227
INDEXED_RECORDS=89227
DISTINCT_KEYS=81
TREE_HEIGHT=7
INSERT_COMPARISONS=431879
ROTATIONS=74
RECOLORS=0
INVALID_KEYS=0
```

```bash
./trabalho --mode index --reader nasa --input dados/asteroids.csv --tree rubro_negra --key on_sentry_list --index indices/sentry.rb.idx --limit 0
```
```
STATUS=OK
TREE=rubro_negra
KEY=on_sentry_list
INPUT_RECORDS=89227
INDEXED_RECORDS=89227
DISTINCT_KEYS=2
TREE_HEIGHT=2
INSERT_COMPARISONS=94461
ROTATIONS=0
RECOLORS=1
INVALID_KEYS=0
```

#### Busca simples: aproximações em 2028 ou 2031

`consultas/nasa_anos.txt`:
```
KEY|year|2028
KEY|year|2031
```

```bash
./trabalho --mode search --reader nasa --input dados/asteroids.csv --index indices/ano.avl.idx --query consultas/nasa_anos.txt --output resultados/anos.csv
```
```
STATUS=OK
INDEX_COUNT=1
QUERY_KEYS=2
SEARCH_COMPARISONS=10
MATCHED_OFFSETS=2137
OUTPUT_RECORDS=2137
SEARCH_TYPE=simples
TREES=avl
KEYS=year
FOUND_KEYS=2
DUPLICATES_REMOVED=0
DATA_HASH_CHECKED=0
```

`resultados/anos.csv`:
```
asteroid_designation,asteroid_fullname,close_approach_date,year,month,...,sentry_diameter_km
2020 YC4,       (2020 YC4),2028-01-01 05:32:00,2028,1,0.0883972257828774,13.0382705209818,24.77,803,False,True,0.5761276120217058,6,CONCERN,Time to learn survival skills?,False,,,,
2016 AJ9,       (2016 AJ9),2028-01-01 09:40:00,2028,1,0.156405139472692,9.6144710592459,24.18,803,False,True,0.4239107096798629,4,MONITOR,"Worth a tweet, not worth a bunker.",False,,,,
```

#### Busca complexa: ano 2028 **ou** na lista Sentry

`consultas/nasa_multiplas.txt`:
```
KEY|year|2028
KEY|on_sentry_list|true
```

```bash
./trabalho --mode search --reader nasa --input dados/asteroids.csv --index indices/ano.avl.idx --index indices/sentry.rb.idx --query consultas/nasa_multiplas.txt --output resultados/multiplas.csv
```
```
STATUS=OK
INDEX_COUNT=2
QUERY_KEYS=2
SEARCH_COMPARISONS=8
MATCHED_OFFSETS=6383
OUTPUT_RECORDS=6306
SEARCH_TYPE=complexa
TREES=avl,rubro_negra
KEYS=year,on_sentry_list
FOUND_KEYS=2
DUPLICATES_REMOVED=77
DATA_HASH_CHECKED=0
```

Os 77 registros de 2028 que também estão na lista Sentry foram encontrados pelos dois termos e saem uma vez só.

`resultados/multiplas.csv`:
```
asteroid_designation,asteroid_fullname,close_approach_date,year,month,...,sentry_diameter_km
2013 EC20,       (2013 EC20),2020-01-01 03:23:00,2020,1,0.162018693203057,2.79370137646343,29.0,-2119,True,False,0.1891807254818081,2,SAFE,You're fine. Go touch grass.,True,4.7237e-07,0.0,-8.94,0.0054
2020 AC1,       (2020 AC1),2020-01-02 22:50:00,2020,1,0.0053316473162074,6.22399768468044,28.39,-2117,True,False,0.5187872055114496,5,CONCERN,Time to learn survival skills?,True,4.66186e-06,0.0,-8.04,0.007
```

### STI

As linhas da STI abaixo foram convertidas para UTF-8 só para exibição (`iconv -f cp1252 -t utf-8`); os arquivos conservam os bytes originais.

#### Indexação de `UF_ATENDIMENTO` (ABB), `NACIONALIDADE` (AVL) e `TOTAL` (rubro-negra)

```bash
./trabalho --mode index --reader sti --input dados/sti.csv --tree abb --key UF_ATENDIMENTO --index indices/uf.abb.idx
./trabalho --mode index --reader sti --input dados/sti.csv --tree avl --key NACIONALIDADE --index indices/nacionalidade.avl.idx
./trabalho --mode index --reader sti --input dados/sti.csv --tree rubro_negra --key TOTAL --index indices/total.rb.idx
```

| Índice | `DISTINCT_KEYS` | `TREE_HEIGHT` | `INSERT_COMPARISONS` | `ROTATIONS` | `RECOLORS` |
|---|---|---|---|---|---|
| `UF_ATENDIMENTO` (ABB) | 25 | 25 | 193.234 | 0 | 0 |
| `NACIONALIDADE` (AVL) | 198 | 9 | 68.579 | 136 | 0 |
| `TOTAL` (rubro-negra) | 823 | 12 | 75.995 | 502 | 1.929 |

O arquivo está ordenado por UF, então a ABB de `UF_ATENDIMENTO` degenera em uma lista: altura 25 para 25 chaves.

#### Busca simples: atendimentos no Acre ou em Roraima

`consultas/sti_ufs.txt`:
```
KEY|UF_ATENDIMENTO|AC
KEY|UF_ATENDIMENTO|RR
```

```bash
./trabalho --mode search --reader sti --input dados/sti.csv --index indices/uf.abb.idx --query consultas/sti_ufs.txt --output resultados/sti_ufs.csv
```
```
STATUS=OK
INDEX_COUNT=1
QUERY_KEYS=2
SEARCH_COMPARISONS=22
MATCHED_OFFSETS=330
OUTPUT_RECORDS=330
SEARCH_TYPE=simples
TREES=abb
KEYS=UF_ATENDIMENTO
FOUND_KEYS=2
DUPLICATES_REMOVED=0
DATA_HASH_CHECKED=0
```

`resultados/sti_ufs.csv`:
```
UF_ATENDIMENTO;TIPO;CLASSIFICACAO;NACIONALIDADE;TOTAL
AC;ENTRADA;PERMANENTE;ARGENTINA;1
AC;ENTRADA;PERMANENTE;BOLÍVIA;65
AC;ENTRADA;PERMANENTE;CHILE;3
```

#### Busca complexa com três índices (e árvores diferentes)

`consultas/sti_multiplas.txt` — venezuelanos, **ou** Roraima, **ou** nacionalidade vazia, **ou** exatamente 1.000 movimentos:
```
KEY|NACIONALIDADE|VENEZUELA
KEY|UF_ATENDIMENTO|RR
KEY|NACIONALIDADE|
KEY|TOTAL|1000
```

```bash
./trabalho --mode search --reader sti --input dados/sti.csv --index indices/nacionalidade.avl.idx --index indices/uf.abb.idx --index indices/total.rb.idx --query consultas/sti_multiplas.txt --output resultados/sti_multiplas.csv
```
```
STATUS=OK
INDEX_COUNT=3
QUERY_KEYS=4
SEARCH_COMPARISONS=42
MATCHED_OFFSETS=407
OUTPUT_RECORDS=389
SEARCH_TYPE=complexa
TREES=avl,abb,rubro_negra
KEYS=NACIONALIDADE,UF_ATENDIMENTO,TOTAL
FOUND_KEYS=4
DUPLICATES_REMOVED=18
DATA_HASH_CHECKED=0
```

`resultados/sti_multiplas.csv`:
```
UF_ATENDIMENTO;TIPO;CLASSIFICACAO;NACIONALIDADE;TOTAL
AC;ENTRADA;PERMANENTE;VENEZUELA;3
AC;ENTRADA;VISITANTE;VENEZUELA;55
AC;ENTRADA;VISITANTE;VENEZUELA;7
```

### Outras consultas em `consultas/`

| Arquivo | Leitor | O que exercita |
|---|---|---|
| `nasa_bordas.txt` | `nasa` | chave existente, repetida, inexistente e valor inválido para o tipo (`year=abc`) |
| `nasa_complexa4.txt` | `nasa` | quatro colunas de tipos diferentes, com chave ausente e texto com espaço |
| `sti_acentos_cp1252.txt` | `sti` | chaves com acento, no arquivo de consultas em Windows-1252 |

## Observações

- **Pior caso da ABB:** indexar `close_approach_date` da NASA (89.094 chaves distintas, já em ordem cronológica no arquivo) com a ABB leva cerca de 70 s e quase 4 bilhões de comparações; com AVL ou rubro-negra, cerca de 40 a 60 ms (médias de dez repetições na parte experimental).
- **Custo de disco:** na indexação, ler o CSV (`READ_MS`, ~550 ms na NASA) custa muito mais que inserir na árvore (`BUILD_MS`, ~5–60 ms); na busca, ler os registros (`FETCH_MS`) domina o tempo das árvores (`SEARCH_MS`). Por isso esses tempos são medidos separadamente.
- **Índice parcial:** um índice criado com `--limit N` cobre só os N primeiros registros; a busca com ele só encontra registros desse trecho.
