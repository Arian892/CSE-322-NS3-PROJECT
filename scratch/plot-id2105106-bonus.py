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
    ("Fairness", "Jain Fairness Index"),
]

SWEEP_X = {
    "nodes": ("Nodes", "Number of Nodes"),
    "flows": ("FlowsRequested", "Number of Flows"),
    "pps": ("Pps", "Packets per Second"),
    "speed": ("Speed", "Speed (m/s)"),
}


def load_rows(csv_path: Path):
    rows = []
    with csv_path.open("r", newline="") as file_obj:
        reader = csv.DictReader(file_obj)
        for row in reader:
            row["Nodes"] = int(float(row["Nodes"]))
            row["FlowsRequested"] = int(float(row["FlowsRequested"]))
            row["Pps"] = int(float(row["Pps"]))
            row["Speed"] = float(row["Speed"])
            for key, _ in METRICS:
                row[key] = float(row[key])
            rows.append(row)
    return rows


def plot_summary(csv_path: Path, sweep: str, out_dir: Path):
    if not csv_path.exists():
        return

    rows = load_rows(csv_path)
    x_col, x_label = SWEEP_X[sweep]

    for metric_col, metric_label in METRICS:
        plt.figure(figsize=(9, 5.5))
        for variant, color, style, label in VARIANTS:
            subset = [r for r in rows if r["Variant"] == variant]
            if not subset:
                continue
            subset.sort(key=lambda x: x[x_col])
            x_vals = [r[x_col] for r in subset]
            y_vals = [r[metric_col] for r in subset]
            plt.plot(x_vals, y_vals, color=color, linestyle=style, marker="o", linewidth=2, label=label)

        plt.xlabel(x_label)
        plt.ylabel(metric_label)
        plt.title(f"Bonus Hybrid Cross | {sweep} | {metric_col}")
        plt.grid(True)
        plt.legend()
        out_path = out_dir / "hybrid-cross" / sweep / f"{metric_col}.png"
        out_path.parent.mkdir(parents=True, exist_ok=True)
        plt.tight_layout()
        plt.savefig(out_path, dpi=150)
        plt.close()


def plot_perflow(perflow_csv: Path, out_png: Path, title: str):
    if not perflow_csv.exists():
        return

    flow_ids = []
    throughputs = []
    with perflow_csv.open("r", newline="") as file_obj:
        reader = csv.DictReader(file_obj)
        for row in reader:
            flow_ids.append(int(row["FlowId"]))
            throughputs.append(float(row["ThroughputKbps"]))

    plt.figure(figsize=(9, 5.5))
    plt.bar(flow_ids, throughputs, color="slateblue")
    plt.xlabel("Flow ID")
    plt.ylabel("Per-flow Throughput (Kbps)")
    plt.title(title)
    plt.grid(True, axis="y")
    plt.tight_layout()
    plt.savefig(out_png, dpi=150)
    plt.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--input-dir", required=True)
    parser.add_argument("--out-dir", required=True)
    args = parser.parse_args()

    input_dir = Path(args.input_dir)
    out_dir = Path(args.out_dir)

    for sweep in ["nodes", "flows", "pps", "speed"]:
        csv_path = input_dir / "hybrid-cross" / sweep / "summary.csv"
        plot_summary(csv_path, sweep, out_dir)

        for variant, _, _, label in VARIANTS:
            perflow = input_dir / "hybrid-cross" / sweep / f"perflow-{variant}.csv"
            out_png = out_dir / "hybrid-cross" / sweep / f"PerFlow-{variant}.png"
            plot_perflow(perflow, out_png, f"Bonus Hybrid Cross | {sweep} | {label} per-flow throughput")


if __name__ == "__main__":
    main()
