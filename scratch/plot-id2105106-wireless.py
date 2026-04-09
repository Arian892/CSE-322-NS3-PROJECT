#!/usr/bin/env python3
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

VARIANTS = [
    ("TcpNewReno", "blue", "--", "NewReno"),
    ("TcpEnewReno", "red", "-", "EnewReno"),
    ("TcpModEnewReno", "green", "-.", "ModEnewReno"),
]

METRICS = [
    ("ThroughputKbps", "Throughput (Kbps)"),
    ("DelayMs", "End-to-End Delay (ms)"),
    ("PDR", "Packet Delivery Ratio"),
    ("DropRatio", "Packet Drop Ratio"),
    ("EnergyJ", "Energy Consumption (J)"),
]

SWEEP_X = {
    "nodes": ("Nodes", "Number of Nodes"),
    "flows": ("Flows", "Number of Flows"),
    "pps": ("Pps", "Packets per Second"),
    "speed": ("Speed", "Speed (m/s)"),
}


def plot_one(csv_path: Path, topology: str, sweep: str, out_dir: Path):
    if not csv_path.exists():
        return

    rows = []
    with csv_path.open("r", newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            row["Nodes"] = int(float(row["Nodes"]))
            row["Flows"] = int(float(row["Flows"]))
            row["Pps"] = int(float(row["Pps"]))
            row["Speed"] = float(row["Speed"])
            row["ThroughputKbps"] = float(row["ThroughputKbps"])
            row["DelayMs"] = float(row["DelayMs"])
            row["PDR"] = float(row["PDR"])
            row["DropRatio"] = float(row["DropRatio"])
            row["EnergyJ"] = float(row["EnergyJ"])
            rows.append(row)

    x_col, x_label = SWEEP_X[sweep]

    for metric_col, metric_label in METRICS:
        plt.figure(figsize=(9, 5.5))

        for variant, color, style, label in VARIANTS:
            sub = [r for r in rows if r["Variant"] == variant]
            if not sub:
                continue
            sub.sort(key=lambda r: r[x_col])
            x_vals = [r[x_col] for r in sub]
            y_vals = [r[metric_col] for r in sub]
            plt.plot(x_vals, y_vals, color=color, linestyle=style, linewidth=2, marker="o", label=label)

        plt.xlabel(x_label)
        plt.ylabel(metric_label)
        plt.title(f"{topology} | Sweep: {sweep} | Metric: {metric_col}")
        plt.grid(True)
        plt.legend()
        out_path = out_dir / topology / sweep / f"{metric_col}.png"
        out_path.parent.mkdir(parents=True, exist_ok=True)
        plt.tight_layout()
        plt.savefig(out_path, dpi=150)
        plt.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--input-dir", required=True)
    parser.add_argument("--out-dir", required=True)
    args = parser.parse_args()

    input_dir = Path(args.input_dir)
    out_dir = Path(args.out_dir)

    for topology in ["80211-mobile", "802154-mobile"]:
        for sweep in ["nodes", "flows", "pps", "speed"]:
            csv_path = input_dir / topology / sweep / "summary.csv"
            plot_one(csv_path, topology, sweep, out_dir)


if __name__ == "__main__":
    main()
