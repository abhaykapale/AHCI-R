#!/usr/bin/env python3
"""Black-box contract tests for the JSON Lines visualization stream."""

from __future__ import annotations

import csv
import json
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path


ALGORITHMS = ("AHCI-R", "RED", "CoDel", "PIE")
COMMON_FIELDS = {"event_type", "schema_version", "simulation_time", "scenario", "algorithm"}


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def run_once(executable: Path, root: Path, name: str) -> tuple[bytes, list[dict]]:
    output = root / f"csv-{name}"
    stream = root / f"events-{name}.jsonl"
    command = [
        str(executable),
        "--seed", "424242",
        "--duration", "0.05",
        "--queue-bytes", "48000",
        "--bandwidth-mbps", "20",
        "--propagation-ms", "10",
        "--intensity", "0.20",
        "--packet-size", "1000",
        "--scenario", "steady",
        "--algorithm", "all",
        "--output", str(output),
        "--stream-json-file", str(stream),
    ]
    completed = subprocess.run(command, check=True, text=True, capture_output=True)
    require("scenario,algorithm,throughput_Mbps" in completed.stdout,
            "file streaming unexpectedly changed normal CLI output")

    raw = stream.read_bytes()
    lines = raw.decode("utf-8").splitlines()
    require(lines, "JSON event stream is empty")
    events = [json.loads(line) for line in lines]
    require(all(COMMON_FIELDS <= event.keys() for event in events),
            "an event is missing a required common field")

    summary = output / "summary.csv"
    require(summary.is_file(), "legacy summary CSV was not created")
    with summary.open(newline="", encoding="utf-8") as handle:
        rows = list(csv.DictReader(handle))
    require(len(rows) == len(ALGORITHMS), "legacy summary CSV has the wrong row count")
    for algorithm in ALGORITHMS:
        require((output / f"steady-{algorithm}-intervals.csv").is_file(),
                f"legacy interval CSV is missing for {algorithm}")
    return raw, events


def verify_run_blocks(events: list[dict]) -> None:
    blocks: list[list[dict]] = []
    current: list[dict] | None = None
    for event in events:
        if event["event_type"] == "simulation_start":
            require(current is None, "simulation_start appeared before the previous run ended")
            current = [event]
        else:
            require(current is not None, "event appeared outside a simulation run")
            current.append(event)
            if event["event_type"] == "simulation_end":
                blocks.append(current)
                current = None
    require(current is None, "final simulation run has no simulation_end")
    require([block[0]["algorithm"] for block in blocks] == list(ALGORITHMS),
            "algorithm run ordering changed")

    for block in blocks:
        algorithm = block[0]["algorithm"]
        require(block[0]["event_type"] == "simulation_start", "run does not start correctly")
        require(block[-1]["event_type"] == "simulation_end", "run does not end correctly")
        require(all(event["algorithm"] == algorithm for event in block),
                "algorithm changed within a run block")
        times = [event["simulation_time"] for event in block]
        require(times == sorted(times), f"event time moved backwards for {algorithm}")
        interval_times = [event["simulation_time"] for event in block
                          if event["event_type"] == "interval_update"]
        require(interval_times == sorted(interval_times),
                f"interval timestamps are not monotonic for {algorithm}")
        require(len(interval_times) == len(set(interval_times)),
                f"interval timestamps are duplicated for {algorithm}")


def verify_offered_packets(events: list[dict]) -> None:
    offered: dict[str, list[tuple[int, int, float]]] = defaultdict(list)
    expected_counts: dict[str, int] = {}
    for event in events:
        if event["event_type"] == "simulation_start":
            expected_counts[event["algorithm"]] = event["offered_packet_count"]
        elif (event["event_type"] == "packet_decision" and
              event["decision_point"] == "arrival"):
            offered[event["algorithm"]].append((
                event["packet_id"], event["packet_size_bytes"], event["packet_created_at"]
            ))

    reference = offered[ALGORITHMS[0]]
    require(reference, "no offered packets were exposed")
    for algorithm in ALGORITHMS:
        require(offered[algorithm] == reference,
                f"offered packet sequence differs for {algorithm}")
        require(len(offered[algorithm]) == expected_counts[algorithm],
                f"offered packet count differs for {algorithm}")
        ids = [item[0] for item in offered[algorithm]]
        require(ids == list(range(1, len(ids) + 1)),
                f"packet IDs were not preserved for {algorithm}")


def verify_algorithm_telemetry(events: list[dict]) -> None:
    intervals = {
        algorithm: next(event for event in events
                        if event["event_type"] == "interval_update" and
                        event["algorithm"] == algorithm)
        for algorithm in ALGORITHMS
    }
    require(intervals["AHCI-R"]["ahci_score"] is not None,
            "AHCI-R telemetry is absent")
    require(intervals["AHCI-R"]["red_probability"] is None,
            "AHCI-R contains manufactured RED telemetry")
    require(intervals["RED"]["red_average_queue_bytes"] is not None,
            "RED telemetry is absent")
    require(intervals["RED"]["ahci_score"] is None,
            "RED contains manufactured AHCI telemetry")
    require(intervals["CoDel"]["codel_sojourn"] is not None,
            "CoDel telemetry is absent")
    require(intervals["CoDel"]["ahci_score"] is None,
            "CoDel contains manufactured AHCI telemetry")
    require(intervals["PIE"]["pie_queue_delay"] is not None,
            "PIE telemetry is absent")
    require(intervals["PIE"]["ahci_score"] is None,
            "PIE contains manufactured AHCI telemetry")


def verify_stdout_mode(executable: Path, root: Path) -> None:
    completed = subprocess.run([
        str(executable), "--seed", "7", "--duration", "0.01",
        "--intensity", "0.05", "--scenario", "steady",
        "--algorithm", "AHCI-R", "--output", str(root / "stdout-csv"),
        "--stream-json",
    ], check=True, text=True, capture_output=True)
    lines = completed.stdout.splitlines()
    require(lines, "--stream-json wrote no standard-output events")
    parsed = [json.loads(line) for line in lines]
    require(parsed[0]["event_type"] == "simulation_start", "stdout stream has no start")
    require(parsed[-1]["event_type"] == "simulation_end", "stdout stream has no end")


def main() -> int:
    require(len(sys.argv) == 2, "usage: test_event_stream.py /path/to/ahci_sim")
    executable = Path(sys.argv[1]).resolve()
    require(executable.is_file(), f"simulator executable not found: {executable}")
    with tempfile.TemporaryDirectory(prefix="ahci-event-test-") as temporary:
        root = Path(temporary)
        first_raw, first_events = run_once(executable, root, "a")
        second_raw, _ = run_once(executable, root, "b")
        require(first_raw == second_raw, "same seed produced different JSON event bytes")
        verify_run_blocks(first_events)
        verify_offered_packets(first_events)
        verify_algorithm_telemetry(first_events)
        verify_stdout_mode(executable, root)
    print("JSON event stream tests passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
