#!/usr/bin/env python3
"""Oraculo de teste: resultado esperado de uma consulta, por forca bruta.

Percorre o CSV inteiro (o que o programa em C NAO pode fazer) e seleciona
os registros que satisfazem algum termo KEY|coluna|valor da consulta, com
a mesma semantica de igualdade do programa:
  - int e double comparados como numeros; bool sem diferenciar caixa
    (true/false/1/0); texto byte a byte;
  - valor vazio casa com campo vazio (chave ausente);
  - valor invalido para o tipo nao casa com nada.
Grava o cabecalho e as linhas originais, na ordem do arquivo, sem repetir.

uso: oraculo_busca.py LEITOR dados.csv consulta.txt saida.csv
"""
import csv
import io
import sys

TIPOS = {
    "nasa": (",", {
        "year": "int", "month": "int", "days_until_approach": "int", "panic_level": "int",
        "distance_au": "double", "velocity_km_s": "double", "absolute_magnitude": "double",
        "risk_score": "double", "sentry_impact_prob": "double", "sentry_torino_scale": "double",
        "sentry_palermo_scale": "double", "sentry_diameter_km": "double",
        "is_past_event": "bool", "is_future_event": "bool", "on_sentry_list": "bool",
    }),
    "sti": (";", {"TOTAL": "int"}),
}


def converter(tipo, texto):
    """Valor comparavel, None para ausente ou a marca INVALIDO."""
    if texto == "":
        return None
    try:
        if tipo == "int":
            return int(texto)
        if tipo == "double":
            v = float(texto)
            return v if v == v and abs(v) != float("inf") else "INVALIDO"
        if tipo == "bool":
            t = texto.lower()
            if t in ("true", "1"):
                return True
            if t in ("false", "0"):
                return False
            return "INVALIDO"
    except ValueError:
        return "INVALIDO"
    return texto  # texto: comparado exatamente


def main():
    leitor, dados, consulta, saida = sys.argv[1:5]
    delim, tipos = TIPOS[leitor]
    termos = []
    with open(consulta, "rb") as f:
        for linha in f.read().decode("latin-1").splitlines():
            if not linha or linha.startswith("#"):
                continue
            _, coluna, valor = linha.split("|", 2)
            tipo = tipos.get(coluna, "texto")
            termos.append((coluna, converter(tipo, valor)))

    bruto = open(dados, "rb").read().decode("latin-1")   # latin-1 preserva os bytes
    linhas = bruto.splitlines(keepends=True)
    cab = next(csv.reader([linhas[0]], delimiter=delim))
    with open(saida, "wb") as out:
        out.write(linhas[0].encode("latin-1"))
        for linha in linhas[1:]:
            campos = next(csv.reader([linha], delimiter=delim))
            for coluna, alvo in termos:
                if alvo == "INVALIDO":
                    continue
                tipo = tipos.get(coluna, "texto")
                if converter(tipo, campos[cab.index(coluna)]) == alvo:
                    out.write(linha.encode("latin-1"))
                    break


if __name__ == "__main__":
    main()
