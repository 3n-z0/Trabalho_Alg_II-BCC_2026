/* clock_gettime e CLOCK_MONOTONIC sao POSIX, nao C99: o Makefile define
 * _POSIX_C_SOURCE para todos os arquivos (fseeko/ftello tambem precisam). */
#include <time.h>
#include "tempo.h"

double tempo_agora_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6;
}
