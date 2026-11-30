#!/usr/bin/env python3
"""Promedia las ejecuciones por (modo, politica, L, E, K, dur_lec_us, dur_esc_us).
Uso: python3 scripts/resumen.py resultados/e2/e2.csv"""
import csv, sys
from collections import OrderedDict

KEY = ["modo", "politica", "L", "E", "K", "dur_lec_us", "dur_esc_us"]
NUM = ["pared_s", "cpu_s", "max_lect", "fallo_ocupado", "fallo_esp_escr", "fallo_cas",
       "esp_lec_prom_us", "esp_lec_max_us", "esp_esc_prom_us", "esp_esc_max_us", "evidencia"]
grupos = OrderedDict()
with open(sys.argv[1]) as f:
    for fila in csv.DictReader(f):
        grupos.setdefault(tuple(fila[k] for k in KEY), []).append(fila)

print(",".join(KEY + ["n", "correcto", "politica_ok"] + NUM))
for k, filas in grupos.items():
    n = len(filas)
    ok = sum(1 for r in filas if r["correcto"] == "SI")
    pol = [r["politica_ok"] for r in filas]
    pol_s = "NA" if all(p == "NA" for p in pol) else f"{sum(p == 'SI' for p in pol)}/{n}"
    medias = [f"{sum(float(r[c]) for r in filas) / n:.4f}" for c in NUM]
    print(",".join(list(k) + [str(n), f"{ok}/{n}", pol_s] + medias))