#!/usr/bin/env bash
# Flash each RF configuration in turn and measure it. Results: one JSON line
# per run in $OUT. Usage: ./rf_matrix.sh OUT.jsonl [DURATION_S]
set -u
cd "$(dirname "$0")"
OUT=${1:?output file}
DUR=${2:-120}
ROOT=$(cd .. && pwd)
PY="$ROOT/.venv/bin/python -W ignore"
ESPHOME="$ROOT/.venv/bin/esphome"
DEV=/dev/ttyACM0

# label  yaml  ant_external  power_save  tx_power  ble_interval  ble_window
RUNS=(
  "A1-builtin-light-20     rftest.yaml      false LIGHT 20dB  -     -"
  "A2-builtin-none-20      rftest.yaml      false NONE  20dB  -     -"
  "A3-builtin-high-20      rftest.yaml      false HIGH  20dB  -     -"
  "B1-ufl-light-20         rftest.yaml      true  LIGHT 20dB  -     -"
  "B2-ufl-none-20          rftest.yaml      true  NONE  20dB  -     -"
  "B3-ufl-high-20          rftest.yaml      true  HIGH  20dB  -     -"
  "C1-builtin-none-14      rftest.yaml      false NONE  14dB  -     -"
  "C2-builtin-none-8.5     rftest.yaml      false NONE  8.5dB -     -"
  "C3-ufl-none-8.5         rftest.yaml      true  NONE  8.5dB -     -"
  "D1-builtin-light-ble10  rftest_ble.yaml  false LIGHT 20dB  320ms 30ms"
  "D2-ufl-light-ble10      rftest_ble.yaml  true  LIGHT 20dB  320ms 30ms"
  "D3-builtin-light-ble100 rftest_ble.yaml  false LIGHT 20dB  100ms 100ms"
  "D4-ufl-light-ble100     rftest_ble.yaml  true  LIGHT 20dB  100ms 100ms"
  "D5-builtin-none-ble10   rftest_ble.yaml  false NONE  20dB  320ms 30ms"
  "Z1-builtin-light-20-rep rftest.yaml      false LIGHT 20dB  -     -"
)

for run in "${RUNS[@]}"; do
  read -r label yaml ant ps tx bi bw <<<"$run"
  subs=(-s ant_external "$ant" -s power_save "$ps" -s tx_power "$tx")
  [[ $bi != - ]] && subs+=(-s ble_interval "$bi" -s ble_window "$bw")
  echo "=== $label  $(date +%H:%M:%S)"
  $PY rf_collect.py --clear
  if ! $ESPHOME "${subs[@]}" run "$yaml" --device "$DEV" --no-logs > ".esphome/rf-$label.log" 2>&1; then
    echo "{\"label\": \"$label\", \"error\": \"build or flash failed, see .esphome/rf-$label.log\"}" | tee -a "$OUT"
    continue
  fi
  $PY rf_collect.py "$label" "$DUR" 120 | tee -a "$OUT"
done
echo "=== done $(date +%H:%M:%S)"
