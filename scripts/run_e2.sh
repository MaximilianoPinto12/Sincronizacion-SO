#!/bin/bash
# E2: costo de sincronización. Política escritores, cond vs atomic, con "notraza".
# La configuración sin pausas usa K=10000 (L=8, E=8).
BIN=${BIN:-./rw}; REPS=${REPS:-5}; OUT=${OUT:-resultados/e2}
mkdir -p "$OUT/logs"
CONFIGS=("1 1 20 500 500" "6 2 100 200 500" "2 6 100 500 200" "8 8 10000 0 0" "8 1 200 1000 100")
echo "rep,$($BIN --csv-header)" > "$OUT/e2.csv"
for modo in cond atomic; do
  for cfg in "${CONFIGS[@]}"; do
    for ((r=1; r<=REPS; r++)); do
      tag="${modo}_$(echo "$cfg" | tr ' ' '_')_r$r"
      $BIN $modo escritores $cfg notraza > "$OUT/logs/$tag.txt" 2>&1
      grep '^CSV,' "$OUT/logs/$tag.txt" | sed "s/^CSV,/$r,/" >> "$OUT/e2.csv"
    done
  done
done
echo "Listo: $OUT/e2.csv  (resumen: python3 scripts/resumen.py $OUT/e2.csv)"