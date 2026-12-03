# SchedulX

SchedulX is a local CPU scheduling laboratory with a C11 scheduling engine, an HTTP/JSON API, a responsive browser interface, and an interactive Three.js scene. It does not monitor or control the host computer's real CPU or memory.

## Quick start on Windows 11

1. Install GCC (MSYS2 UCRT64 is recommended) and ensure `gcc` is on `PATH`.
2. Run `setup-three.bat` once while online. It downloads a pinned Three.js version into `frontend/vendor`; the app uses those local files afterward.
3. Run `build.bat`.
4. Run `test.bat`.
5. Run `run.bat`, then open `http://127.0.0.1:8080` if it does not open automatically.

The backend binds to loopback only. Keep its console open while using the app; Ctrl+C stops it. If port 8080 is occupied, stop the other local service or change the port in `run.bat` and the URL. The browser interface, backend, and Three.js assets are served from this project; no Node or Python backend is used.

## Current functionality

- FCFS, SJF, SRTF, priority (preemptive and non-preemptive), and Round Robin in C.
- Configurable RR quantum and priority aging interval; lower numeric priority wins.
- Process workload editing, seven built-in challenge workloads (including I/O contention), browser-local workload saving, step, play, pause, reset, speed control, and same-workload algorithm comparison.
- Persistent left-side lab navigation, random workload generation, simulation timeline seeking, and a scheduler event audit driven by the returned C execution timeline.
- C-generated execution timeline and per-process waiting, turnaround, and response metrics.
- Interactive Three.js processor, process-state objects, orbit/zoom/pan controls, hover details, and a 3D timeline. The 2D Gantt view is generated from the same backend timeline.
- C-owned DSA operations for arrays, linked lists, stacks, queues, circular queues, deques, array priority queues, binary trees, BSTs, min/max heaps, hash tables, sorting/searching, graph traversal, factorial/Fibonacci, and Tower of Hanoi.
- DSA backend event history, one-step undo, returned internal state, operation counts, and Three.js views driven from backend results.
- C-backed memory allocation lab with First Fit, Best Fit, Worst Fit, deallocation, compaction, address ranges, and external fragmentation. It is an educational model, not host RAM monitoring.
- Local REST-style JSON endpoints and automated C tests for CPU scheduling, DSA operations, and memory allocation.

## Build and test from a terminal

On Windows, use `build.bat` and `test.bat`. On a POSIX system with GCC and Make, use:

```sh
make test
```

The scheduling API is declared in `backend/scheduler.h`. `scheduler_run` returns a result owned by the caller; release it using `scheduler_result_destroy`.

## Important limits in this release

Processes can request one I/O service burst; a single FIFO device serves requests and blocked processes return to READY. DSA support is an initial interactive subset, not the complete set of experiments in the master brief. Expression trees, weighted and adjacency-list graphs, linked-list and heap priority queue variants, fine-grained algorithm step traces, recursion call-stack traces, and per-experiment source/viva pages remain incomplete. Memory is a C-backed variable-partition simulation; it does not monitor host RAM or model every C allocation API or internal fragmentation. Experiment state exists in server memory and is not persisted to disk. The ready panel shows eligible process states rather than every internal policy queue position. See [PROJECT_DOCUMENTATION.md](PROJECT_DOCUMENTATION.md) for details.

## Structure

```text
backend/             C11 process model, data structures, scheduler, HTTP server
frontend/            HTML/CSS/JS UI, Three.js modules, local vendor directory
tests/               C unit tests
build.bat             Windows GCC build
test.bat              Windows test runner
run.bat               Local server launcher
setup-three.bat       One-time pinned Three.js download
```
