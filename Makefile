CC      = gcc
# _POSIX_C_SOURCE: fseeko/ftello/clock_gettime com -std=c99.
# _FILE_OFFSET_BITS=64: off_t de 64 bits (offsets acima de 2 GB).
CPPFLAGS = -D_POSIX_C_SOURCE=200809L -D_FILE_OFFSET_BITS=64
CFLAGS  = -std=c99 -Wall -Wextra -pedantic -O2
LDLIBS  = -lm

EXEC    = trabalho
FONTES  = $(wildcard src/*.c)
OBJETOS = $(FONTES:src/%.c=obj/%.o)
# Testes usam todos os modulos menos o main.
OBJ_LIB = $(filter-out obj/main.o, $(OBJETOS))

all: $(EXEC)

$(EXEC): $(OBJETOS)
	$(CC) $(CFLAGS) -o $@ $(OBJETOS) $(LDLIBS)

# -MMD -MP: recompila um .c quando um .h que ele inclui muda.
obj/%.o: src/%.c | obj
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

obj:
	mkdir -p obj

-include $(OBJETOS:.o=.d)

# Testes de unidade dos modulos (make teste).
TESTES = tests/teste_base tests/teste_arvores

tests/%: tests/%.c $(OBJ_LIB)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Isrc -o $@ $^ $(LDLIBS)

teste: $(TESTES)
	@for t in $(TESTES); do echo "== $$t"; ./$$t || exit 1; done

# Busca ponta a ponta contra o oraculo de forca bruta (~15 s).
teste-busca: $(EXEC)
	./tests/teste_busca.sh

# Mesmo programa com AddressSanitizer/UBSan, para checar memoria.
debug: CFLAGS = -std=c99 -Wall -Wextra -pedantic -g -O0 -fsanitize=address,undefined
debug: clean $(EXEC)

clean:
	rm -rf obj $(EXEC) $(TESTES)

.PHONY: all teste teste-busca debug clean
