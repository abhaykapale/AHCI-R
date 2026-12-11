#!/usr/bin/env python3
"""Generate presentation plots from an AHCI-R interval trace."""

from __future__ import annotations

import argparse
import csv
from pathlib import Path

import matplotlib.pyplot as plt
from matplotlib.ticker import PercentFormatter


STATE_CODE = {"NORMAL": 0, "WARNING": 1, "CONGESTED": 2, "SEVERE": 3}
STATE_LABELS = ["NORMAL", "WARNING", "CONGESTED", "SEVERE"]


def read_trace(path: Path) -> dict[str, list[float] | list[str]]:
    columns: dict[str, list[float] | list[str]] = {}
    with path.open(newline="", encoding="utf-8") as handle:
        reader = csv.DictReader(handle)
        if reader.fieldnames is None:
            raise ValueError(f"Trace has no header: {path}")
        for name in reader.fieldnames:
            columns[name] = []
        for row in reader:
            for name, value in row.items():
                if name in {"scenario", "algorithm", "state"}:
                    columns[name].append(value)
                elif value == "":
                    columns[name].append(float("nan"))
                else:
                    columns[name].append(float(value))
    if not columns.get("time_s"):
        raise ValueError(f"Trace contains no interval rows: {path}")
    return columns


def style_axis(axis: plt.Axes) -> None:
    axis.grid(True, color="#d9dee8", linewidth=0.8, alpha=0.75)
    axis.spines["top"].set_visible(False)
    axis.spines["right"].set_visible(False)


def shade_burst(axis: plt.Axes, start: float | None, end: float | None) -> None:
    if start is not None and end is not None and end > start:
        axis.axvspan(start, end, color="#f59e0b", alpha=0.12, label="Configured burst")


def save_figure(figure: plt.Figure, output_base: Path) -> None:
    figure.savefig(output_base.with_suffix(".png"), dpi=200, bbox_inches="tight")
    figure.savefig(output_base.with_suffix(".pdf"), bbox_inches="tight")
    plt.close(figure)


def plot_delay_queue(data: dict[str, list], output_dir: Path,
                     target_ms: float, burst_start: float | None,
                     burst_end: float | None) -> None:
    time = data["time_s"]
    delay_ms = [value * 1000.0 for value in data["filtered_sojourn_s"]]
    # Occupancy must use configured capacity, reconstructed from
    # remaining_buffer + peak_queue for every row.
    capacities = [remaining + peak for remaining, peak in zip(
        data["remaining_buffer_bytes"], data["peak_queue_bytes"])]
    mean_pct = [100.0 * mean / capacity if capacity > 0 else 0.0
                for mean, capacity in zip(data["mean_queue_bytes"], capacities)]
    peak_pct = [100.0 * peak / capacity if capacity > 0 else 0.0
                for peak, capacity in zip(data["peak_queue_bytes"], capacities)]

    figure, (delay_axis, queue_axis) = plt.subplots(
        2, 1, figsize=(12, 7), sharex=True, constrained_layout=True)
    delay_axis.plot(time, delay_ms, color="#2563eb", linewidth=1.8,
                    label="Filtered local sojourn")
    delay_axis.axhline(target_ms, color="#dc2626", linestyle="--", linewidth=1.3,
                       label=f"Target ({target_ms:g} ms)")
    shade_burst(delay_axis, burst_start, burst_end)
    delay_axis.set_ylabel("Queueing delay (ms)")
    delay_axis.set_title("AHCI-R queueing delay and queue occupancy")
    delay_axis.legend(loc="upper left", frameon=False, ncol=3)
    style_axis(delay_axis)

    queue_axis.plot(time, mean_pct, color="#059669", linewidth=1.6,
                    label="Mean occupancy")
    queue_axis.plot(time, peak_pct, color="#7c3aed", linewidth=1.2, alpha=0.85,
                    label="Peak occupancy")
    shade_burst(queue_axis, burst_start, burst_end)
    queue_axis.set_xlabel("Simulation time (s)")
    queue_axis.set_ylabel("Queue occupancy (%)")
    queue_axis.set_ylim(0, 105)
    queue_axis.yaxis.set_major_formatter(PercentFormatter(xmax=100))
    queue_axis.legend(loc="upper left", frameon=False, ncol=3)
    style_axis(queue_axis)
    save_figure(figure, output_dir / "01-delay-and-queue")


def plot_score_probability(data: dict[str, list], output_dir: Path,
                           burst_start: float | None, burst_end: float | None) -> None:
    figure, axis = plt.subplots(figsize=(12, 5.5), constrained_layout=True)
    axis.plot(data["time_s"], data["ahci_score"], color="#2563eb", linewidth=1.9,
              label="AHCI score")
    axis.plot(data["time_s"], data["effective_probability"], color="#dc2626",
              linewidth=1.6, label="Effective drop/mark probability")
    axis.plot(data["time_s"], data["controller_probability"], color="#f59e0b",
              linewidth=1.0, alpha=0.75, label="Internal controller probability")
    shade_burst(axis, burst_start, burst_end)
    axis.set_title("AHCI-R congestion score and signaling probability")
    axis.set_xlabel("Simulation time (s)")
    axis.set_ylabel("Bounded value")
    axis.set_ylim(-0.02, 1.02)
    axis.legend(loc="upper left", frameon=False, ncol=2)
    style_axis(axis)
    save_figure(figure, output_dir / "02-score-and-probability")


def plot_state_rates(data: dict[str, list], output_dir: Path,
                     burst_start: float | None, burst_end: float | None) -> None:
    offered_mbps = [value * 8.0 / 1_000_000.0
                    for value in data["filtered_arrival_Bps"]]
    service_mbps = [value * 8.0 / 1_000_000.0
                    for value in data["filtered_service_Bps"]]
    state_codes = [STATE_CODE[value] for value in data["state"]]

    figure, (rate_axis, state_axis) = plt.subplots(
        2, 1, figsize=(12, 7), sharex=True, constrained_layout=True,
        gridspec_kw={"height_ratios": [2.2, 1]})
    rate_axis.plot(data["time_s"], offered_mbps, color="#7c3aed", linewidth=1.3,
                   label="Filtered offered rate")
    rate_axis.plot(data["time_s"], service_mbps, color="#059669", linewidth=1.3,
                   label="Filtered service rate")
    shade_burst(rate_axis, burst_start, burst_end)
    rate_axis.set_title("AHCI-R offered/service rate and congestion state")
    rate_axis.set_ylabel("Rate (Mbit/s)")
    rate_axis.legend(loc="upper left", frameon=False, ncol=3)
    style_axis(rate_axis)

    state_axis.step(data["time_s"], state_codes, where="post", color="#111827",
                    linewidth=1.6)
    shade_burst(state_axis, burst_start, burst_end)
    state_axis.set_xlabel("Simulation time (s)")
    state_axis.set_ylabel("State")
    state_axis.set_yticks(range(4), STATE_LABELS)
    state_axis.set_ylim(-0.3, 3.3)
    style_axis(state_axis)
    save_figure(figure, output_dir / "03-state-and-rates")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("trace", type=Path, help="AHCI-R interval CSV")
    parser.add_argument("--output-dir", type=Path, default=Path("plots"))
    parser.add_argument("--target-ms", type=float, default=15.0)
    parser.add_argument("--burst-start", type=float)
    parser.add_argument("--burst-end", type=float)
    args = parser.parse_args()

    args.output_dir.mkdir(parents=True, exist_ok=True)
    data = read_trace(args.trace)
    plot_delay_queue(data, args.output_dir, args.target_ms,
                     args.burst_start, args.burst_end)
    plot_score_probability(data, args.output_dir, args.burst_start, args.burst_end)
    plot_state_rates(data, args.output_dir, args.burst_start, args.burst_end)


if __name__ == "__main__":
    main()
