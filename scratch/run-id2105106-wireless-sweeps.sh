#!/bin/bash
set -euo pipefail

OUT_BASE="${1:-results/wireless-v1-full-$(date +%Y%m%d-%H%M%S)}"
MODE="${2:-full}"   # full | quick
SIMTIME="${3:-10}"

mkdir -p "$OUT_BASE"

echo "====================================="
echo " Building ns-3 "
echo "====================================="
./ns3 build

if [[ "$MODE" == "quick" ]]; then
  NODES_VALUES=(20 40)
  FLOWS_VALUES=(10 20)
  PPS_VALUES=(100 200)
  SPEED_VALUES=(5 10)
else
  NODES_VALUES=(20 40 60 80 100)
  FLOWS_VALUES=(10 20 30 40 50)
  PPS_VALUES=(100 200 300 400 500)
  SPEED_VALUES=(5 10 15 20 25)
fi

run_case() {
  local sim_target="$1"
  local topo_name="$2"
  local sweep_name="$3"
  local nodes="$4"
  local flows="$5"
  local pps="$6"
  local speed="$7"

  local csv_path="$OUT_BASE/$topo_name/$sweep_name/summary.csv"
  mkdir -p "$(dirname "$csv_path")"

  for variant in TcpNewReno TcpEnewReno TcpModEnewReno; do
    echo "[$topo_name][$sweep_name] $variant nodes=$nodes flows=$flows pps=$pps speed=$speed"
    ./ns3 run "$sim_target" -- \
      --tcpVariant="$variant" \
      --outputCsv="$csv_path" \
      --nodes="$nodes" \
      --flows="$flows" \
      --pps="$pps" \
      --speed="$speed" \
      --simTime="$SIMTIME"
  done
}

for n in "${NODES_VALUES[@]}"; do
  run_case scratch/tcp-compare-80211-mobile 80211-mobile nodes "$n" 10 100 5
  run_case scratch/tcp-compare-802154-mobile 802154-mobile nodes "$n" 10 100 5
done

for f in "${FLOWS_VALUES[@]}"; do
  run_case scratch/tcp-compare-80211-mobile 80211-mobile flows 20 "$f" 100 5
  run_case scratch/tcp-compare-802154-mobile 802154-mobile flows 20 "$f" 100 5
done

for p in "${PPS_VALUES[@]}"; do
  run_case scratch/tcp-compare-80211-mobile 80211-mobile pps 20 10 "$p" 5
  run_case scratch/tcp-compare-802154-mobile 802154-mobile pps 20 10 "$p" 5
done

for s in "${SPEED_VALUES[@]}"; do
  run_case scratch/tcp-compare-80211-mobile 80211-mobile speed 20 10 100 "$s"
  run_case scratch/tcp-compare-802154-mobile 802154-mobile speed 20 10 100 "$s"
done

echo "====================================="
echo " Generating sweep graphs "
echo "====================================="
python3 scratch/plot-id2105106-wireless.py --input-dir "$OUT_BASE" --out-dir "$OUT_BASE"

echo "====================================="
echo " Done. All sweep outputs in: $OUT_BASE "
echo "====================================="
