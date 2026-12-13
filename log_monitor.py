#!/usr/bin/env python3
"""
log_monitor.py — reads the TCP server's log file and flags anomalies:

  1. Repeated errors: any client with >= ERROR_THRESHOLD ERROR events.
  2. Latency spikes: any request whose latency exceeds
     mean + SPIKE_STDDEV_MULTIPLIER * stddev for that client's own history
     (falls back to an absolute threshold if there isn't enough history yet).

This is the "analyze logs ... to identify root causes" piece of the
production-support workflow: instead of manually scrolling a log file,
run this after (or during) a server session to get a triage report.

Usage:
    python3 log_monitor.py [path/to/server.log]
"""

import sys
import statistics
from collections import defaultdict

ERROR_THRESHOLD = 3
SPIKE_STDDEV_MULTIPLIER = 2
ABSOLUTE_LATENCY_FALLBACK_MS = 200


def parse_log(path):
    """Yields dict rows: timestamp, client, event, detail, latency_ms."""
    with open(path, "r") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            parts = line.split(",", 4)
            if len(parts) < 5:
                continue
            timestamp, client, event, detail, latency = parts
            yield {
                "timestamp": timestamp,
                "client": client,
                "event": event,
                "detail": detail,
                "latency_ms": int(latency) if latency else None,
            }


def analyze(rows):
    errors_by_client = defaultdict(list)
    latencies_by_client = defaultdict(list)
    requests_by_client = defaultdict(int)
    connects_by_client = defaultdict(int)

    for row in rows:
        client = row["client"]
        if row["event"] == "ERROR":
            errors_by_client[client].append(row)
        elif row["event"] == "REQUEST":
            requests_by_client[client] += 1
            if row["latency_ms"] is not None:
                latencies_by_client[client].append(row["latency_ms"])
        elif row["event"] == "CONNECT":
            connects_by_client[client] += 1

    findings = []

    # 1. Repeated-error clients
    for client, errs in errors_by_client.items():
        if len(errs) >= ERROR_THRESHOLD:
            findings.append(
                f"[REPEATED ERRORS] {client}: {len(errs)} ERROR events "
                f"(threshold {ERROR_THRESHOLD}). First at {errs[0]['timestamp']}, "
                f"last at {errs[-1]['timestamp']}."
            )

    # 2. Latency spikes (per-client, relative to that client's own baseline)
    for client, lats in latencies_by_client.items():
        if len(lats) < 3:
            threshold = ABSOLUTE_LATENCY_FALLBACK_MS
        else:
            mean = statistics.mean(lats)
            stdev = statistics.pstdev(lats) or 1.0
            threshold = mean + SPIKE_STDDEV_MULTIPLIER * stdev

        spikes = [l for l in lats if l > threshold]
        if spikes:
            findings.append(
                f"[LATENCY SPIKE] {client}: {len(spikes)} request(s) exceeded "
                f"{threshold:.1f}ms (max observed {max(spikes)}ms, "
                f"baseline mean {statistics.mean(lats):.1f}ms over {len(lats)} requests)."
            )

    summary = {
        "clients_seen": len(connects_by_client),
        "total_requests": sum(requests_by_client.values()),
        "total_errors": sum(len(v) for v in errors_by_client.values()),
    }

    return findings, summary


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "logs/server.log"
    try:
        rows = list(parse_log(path))
    except FileNotFoundError:
        print(f"Log file not found: {path}")
        print("Run the server and a few clients first (see README.md).")
        sys.exit(1)

    if not rows:
        print(f"No log entries found in {path} yet.")
        sys.exit(0)

    findings, summary = analyze(rows)

    print("=" * 60)
    print("LOG MONITOR REPORT")
    print("=" * 60)
    print(f"Clients seen:    {summary['clients_seen']}")
    print(f"Total requests:  {summary['total_requests']}")
    print(f"Total errors:    {summary['total_errors']}")
    print("-" * 60)

    if not findings:
        print("No anomalies detected.")
    else:
        print(f"{len(findings)} anomal{'y' if len(findings) == 1 else 'ies'} detected:\n")
        for f in findings:
            print(" - " + f)

    print("=" * 60)


if __name__ == "__main__":
    main()
