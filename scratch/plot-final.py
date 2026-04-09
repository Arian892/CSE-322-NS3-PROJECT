#!/usr/bin/env python3
"""
plot-final.py
Run from ns-3-dev root:
    python3 scratch/plot-final.py --input-dir . --out-dir .
"""

import argparse
from pathlib import Path
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

VARIANTS = [
    ("TcpNewReno",     "blue",  "--", "NewReno"),
    ("TcpEnewReno",    "red",   "-",  "EnewReno"),
    ("TcpModEnewReno", "green", "-.", "ModEnewReno"),
]

def load(p):
    df = pd.read_csv(p)
    df.columns = df.columns.str.strip()
    return df

def savefig(path):
    plt.tight_layout()
    plt.savefig(path, dpi=150)
    plt.close()
    print(f"  saved -> {Path(path).name}")

def plot_throughput(inp, out):
    plt.figure(figsize=(10, 6))
    for var, col, ls, lbl in VARIANTS:
        p = Path(inp) / f"trace-{var}-throughput.csv"
        if not p.exists(): print(f"  [skip] {p.name}"); continue
        df = load(p)
        plt.plot(df["Time"], df["Throughput"].cumsum() / df["Time"],
                 color=col, linestyle=ls, linewidth=2, label=lbl)
    plt.xlim(0, 10); plt.ylim(0, 600)
    plt.xlabel("simulation time (in sec)"); plt.ylabel("Throughput (KBytes/s)")
    plt.title("Throughput VS. simulation Time")
    plt.legend(); plt.grid(True)
    savefig(Path(out) / "Figure2-Throughput.png")

def plot_cwnd(inp, out):
    plt.figure(figsize=(10, 6))
    for var, col, ls, lbl in VARIANTS:
        p = Path(inp) / f"trace-{var}-cwnd.csv"
        if not p.exists(): print(f"  [skip] {p.name}"); continue
        df = load(p)
        plt.plot(df["Time"], df["Cwnd"],
                 color=col, linestyle=ls, linewidth=1.5, label=lbl)
    plt.xlim(0, 10); plt.ylim(0, 22)
    plt.xlabel("simulation time (in sec)"); plt.ylabel("cwnd in packet")
    plt.title("Behavior of congestion window")
    plt.legend(); plt.grid(True)
    savefig(Path(out) / "Figure3-Cwnd.png")

def plot_delay(inp, out):
    plt.figure(figsize=(10, 6))
    for var, col, ls, lbl in VARIANTS:
        p = Path(inp) / f"trace-{var}-delay.csv"
        if not p.exists(): print(f"  [skip] {p.name}"); continue
        df = load(p)
        plt.plot(df["Time"], df["Delay"].cumsum(),
                 color=col, linestyle=ls, linewidth=2, label=lbl)
    plt.xlim(0, 10); plt.ylim(0, 2.0)
    plt.xlabel("simulation time (in sec)"); plt.ylabel("delay in (second)")
    plt.title("delay VS. simulation Time")
    plt.legend(); plt.grid(True)
    savefig(Path(out) / "Figure4-Delay.png")

def plot_loss(inp, out):
    plt.figure(figsize=(10, 6))
    for var, col, ls, lbl in VARIANTS:
        p = Path(inp) / f"trace-{var}-loss.csv"
        if not p.exists(): print(f"  [skip] {p.name}"); continue
        df = load(p)
        plt.plot(df["Time"], df["Loss"].cumsum(),
                 color=col, linestyle=ls, linewidth=2, label=lbl)
    plt.xlim(0, 10); plt.ylim(0, 45)
    plt.xlabel("simulation time (in sec)"); plt.ylabel("losses in (KByte/s)")
    plt.title("losses VS. time")
    plt.legend(); plt.grid(True)
    savefig(Path(out) / "Figure5-Loss.png")

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--input-dir", default=".")
    ap.add_argument("--out-dir",   default=".")
    a = ap.parse_args()

    for name, fn in [("Throughput", plot_throughput),
                     ("Cwnd",       plot_cwnd),
                     ("Delay",      plot_delay),
                     ("Loss",       plot_loss)]:
        print(f"Generating Figure -- {name} ...")
        fn(a.input_dir, a.out_dir)
    print("Done.")