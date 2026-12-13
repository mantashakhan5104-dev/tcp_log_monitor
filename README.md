# Multi-threaded TCP Server + Log Monitor

A small C++ project built to practice the exact skills a production-support /
market-data-infrastructure role needs: multi-threaded C++ over TCP sockets,
mutex-protected shared state, per-request latency measurement, and a
log-analysis tool that flags anomalies the way an on-call engineer would.

## What it does

- **`server`** — a multi-threaded TCP server. Each client connection is
  handled on its own thread. Clients send `PING`, the server responds
  `PONG`, and every connect/request/error/disconnect event is written to a
  shared log file (`logs/server.log`) behind a mutex. About 7% of requests
  are deliberately simulated as malformed, to mimic the kind of flaky
  upstream behavior a production-support engineer actually has to detect —
  not just happy-path traffic.
- **`client`** — a lightweight test client that connects, sends a batch of
  requests with randomized delays, and prints the replies. Run several
  instances at once to exercise concurrency.
- **`scripts/log_monitor.py`** — parses the log file and flags two kinds of
  anomalies, the way you'd triage a real incident:
  1. **Repeated errors** — any client with 3+ ERROR events.
  2. **Latency spikes** — any request whose latency is more than 2 standard
     deviations above that client's own baseline (falls back to an absolute
     threshold if there isn't enough history yet).

## Why this project

This maps directly onto the core of a production-support / market-data
infrastructure JD:

| JD requirement | Where it's covered |
|---|---|
| Modern C++ (11/14/17) | `server.cpp`, `client.cpp` — RAII, `std::thread`, `std::mutex`, `std::chrono` |
| OOP / clean, maintainable code | `Logger` class encapsulates all shared-state logging |
| Threads, synchronization | one thread per client, mutex-protected log writes and console output |
| TCP/IP networking | raw POSIX sockets — bind/listen/accept/send/recv |
| Linux hands-on | built and run entirely via the Linux command line (see below) |
| Analyze logs to find root cause | `log_monitor.py` — parses raw logs and produces a triage report |
| Observability / diagnostic tooling | the log format + monitor script *is* the diagnostic tool |

## Build (Linux)

Requires `g++` (C++17) and `python3`. No external dependencies.

```bash
make            # builds ./server and ./client
```

## Run

**Terminal 1 — start the server:**
```bash
./server 5555
```

**Terminal 2 (and 3, 4...) — run one or more clients:**
```bash
./client 127.0.0.1 5555 20     # host, port, number of requests
```

Run several clients at once (different terminals, or backgrounded with `&`)
to see concurrent connections handled correctly.

**Analyze the logs:**
```bash
python3 scripts/log_monitor.py logs/server.log
```

Example output after some traffic, including a client that hit repeated
errors:

```
============================================================
LOG MONITOR REPORT
============================================================
Clients seen:    4
Total requests:  137
Total errors:    8
------------------------------------------------------------
1 anomaly detected:

 - [REPEATED ERRORS] 127.0.0.1:41816: 5 ERROR events (threshold 3).
   First at 2026-08-31T19:05:26.687Z, last at 2026-08-31T19:05:34.783Z.
============================================================
```

## Log format

`logs/server.log` is comma-separated:

```
timestamp,client_id,event,detail,latency_ms
```

`event` is one of `CONNECT`, `REQUEST`, `ERROR`, `DISCONNECT`.

## Possible extensions

- Add a `STATS` command clients can send to query live server metrics.
- Replace the flat log file with a ring buffer + periodic flush for higher
  throughput.
- Add a `--follow` mode to `log_monitor.py` that tails the log in real time
  instead of doing a one-shot batch analysis.
- Containerize with a minimal Dockerfile to practice deployment as well.

## Clean up

```bash
make clean      # removes binaries and log files
```
