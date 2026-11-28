#ifndef LEITOR_STI_H
#define LEITOR_STI_H
#include "leitor.h"

/* Esquema do CSV da STI (Policia Federal): separador ';', Windows-1252, CRLF.
 * Os textos nao sao convertidos: chaves e saida usam os bytes originais.
 * Registrado em leitor.c com o nome "sti". */
extern const LEITOR_TIPO LEITOR_STI;

#endif
