#include "leitor_nasa.h"

/* Tipos de cada coluna, para a comparacao de chaves. Booleanos aparecem como
 * True/False; os campos sentry_* ficam vazios (chave ausente) quando
 * on_sentry_list e False. */
static const COLUNA COLUNAS[] = {
    {"asteroid_designation", CHAVE_TEXTO},
    {"asteroid_fullname",    CHAVE_TEXTO},
    {"close_approach_date",  CHAVE_TEXTO},   /* "AAAA-MM-DD hh:mm:ss": ordem de texto = cronologica */
    {"year",                 CHAVE_INT},
    {"month",                CHAVE_INT},
    {"distance_au",          CHAVE_DOUBLE},
    {"velocity_km_s",        CHAVE_DOUBLE},
    {"absolute_magnitude",   CHAVE_DOUBLE},
    {"days_until_approach",  CHAVE_INT},
    {"is_past_event",        CHAVE_BOOL},
    {"is_future_event",      CHAVE_BOOL},
    {"risk_score",           CHAVE_DOUBLE},
    {"panic_level",          CHAVE_INT},
    {"threat_category",      CHAVE_TEXTO},
    {"panic_verdict",        CHAVE_TEXTO},
    {"on_sentry_list",       CHAVE_BOOL},
    {"sentry_impact_prob",   CHAVE_DOUBLE},
    {"sentry_torino_scale",  CHAVE_DOUBLE},
    {"sentry_palermo_scale", CHAVE_DOUBLE},
    {"sentry_diameter_km",   CHAVE_DOUBLE}
};

const LEITOR_TIPO LEITOR_NASA = {
    "nasa", ',', sizeof(COLUNAS) / sizeof(COLUNAS[0]), COLUNAS
};
