#!/bin/bash
# E1: corrección y prioridades. 4 casos x 5 configuraciones x REPS ejecuciones (con traza).
# Uso: scripts/run_e1.sh        (BIN=./rw REPS=5 por defecto)
BIN=${BIN:-./rw}; REPS=${REPS:-5}; OUT=${OUT:-resultados/e1}
mkdir -p "$OUT/logs"
CONFIGS=("1 1 20 500 500" "6 2 100 200 500" "2 6 100 500 200" "8 8 100 0 0" "8 1 200 1000 100")
CASOS=("cond lectores" "cond escritores" "cond fifo" "atomic escritores")
echo "rep,$($BIN --csv-header)" > "$OUT/e1.csv"
for caso in "${CASOS[@]}"; do
  for cfg in "${CONFIGS[@]}"; do
    for ((r=1; r<=REPS; r++)); do
      tag="$(echo "$caso $cfg" | tr ' ' '_')_r$r"
      $BIN $caso $cfg > "$OUT/logs/$tag.txt" 2>&1
      grep '^CSV,' "$OUT/logs/$tag.txt" | sed "s/^CSV,/$r,/" >> "$OUT/e1.csv"
    done
  done
done
echo "Listo: $OUT/e1.csv"