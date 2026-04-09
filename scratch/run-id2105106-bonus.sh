#!/bin/bash
set -euo pipefail

OUT_BASE="${1:-results/bonus-hybrid-full-$(date +%Y%m%d-%H%M%S)}"
MODE="${2:-full}"   # quick | full
SIMTIME="${3:-20}"

mkdir -p "$OUT_BASE/hybrid-cross"
for sweep in nodes flows pps speed; do
  mkdir -p "$OUT_BASE/hybrid-cross/$sweep"
  rm -f "$OUT_BASE/hybrid-cross/$sweep/summary.csv" "$OUT_BASE/hybrid-cross/$sweep"/perflow-*.csv
done

echo "====================================="
echo " Building ns-3 (bonus) "
echo "====================================="
./ns3 build

if [[ "$MODE" == "quick" ]]; then
  NODES_VALUES=(20 40 60)
  FLOWS_VALUES=(10 20 30)
  PPS_VALUES=(100 200 300)
  SPEED_VALUES=(5 10 15)
else
  NODES_VALUES=(20 30 40 50 60)
  FLOWS_VALUES=(10 20 30 40 50)
  PPS_VALUES=(50 100 150 200 300)
  SPEED_VALUES=(1 5 10 15 20)
fi

run_case() {
  local sweep="$1"
  local nodes="$2"
  local flows="$3"
  local pps="$4"
  local speed="$5"

  local out_dir="$OUT_BASE/hybrid-cross/$sweep"
  mkdir -p "$out_dir"

  for variant in TcpNewReno TcpEnewReno TcpModEnewReno; do
    echo "[hybrid-cross][$sweep] $variant nodes=$nodes flows=$flows pps=$pps speed=$speed"
    ./ns3 run scratch/tcp-bonus-hybrid-cross -- \
      --tcpVariant="$variant" \
      --outputDir="$out_dir" \
      --nodes="$nodes" \
      --flows="$flows" \
      --pps="$pps" \
      --speed="$speed" \
      --simTime="$SIMTIME"
  done
}

for n in "${NODES_VALUES[@]}"; do
  run_case nodes "$n" 10 100 5
done

for f in "${FLOWS_VALUES[@]}"; do
  run_case flows 20 "$f" 100 5
done

for p in "${PPS_VALUES[@]}"; do
  run_case pps 20 10 "$p" 5
done

for s in "${SPEED_VALUES[@]}"; do
  run_case speed 20 10 100 "$s"
done

echo "====================================="
echo " Generating bonus graphs "
echo "====================================="
python3 scratch/plot-id2105106-bonus.py --input-dir "$OUT_BASE" --out-dir "$OUT_BASE"

echo "====================================="
echo " Done. Bonus outputs in: $OUT_BASE "
echo "====================================="
