#!/bin/bash
# run-all.sh
# Place this in the ns-3-dev root and run: bash scratch/run-all.sh
set -euo pipefail

cd "$(dirname "$0")/.."   # always run from ns-3-dev root

echo "===== Building ====="
./ns3 build

for VARIANT in TcpNewReno TcpEnewReno TcpModEnewReno; do
    echo "===== Running $VARIANT ====="
    ./ns3 run "scratch/final-paper-sim --tcpVariant=$VARIANT"
done

echo "===== Plotting ====="
python3 scratch/plot-final.py --input-dir . --out-dir .

echo "===== Done — figures saved in ns-3-dev root ====="