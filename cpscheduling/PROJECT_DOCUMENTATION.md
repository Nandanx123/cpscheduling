# SchedulX Architecture and Technical Notes

## Architecture

The C scheduler is the source of truth for algorithm choices, completion times, and the full execution record. `backend/server.c` exposes the resulting schedule through a small loopback-only HTTP/JSON server. The browser advances or seeks a logical clock over the C-generated record; it does not recompute scheduling decisions. The Three.js scene, event audit, and 2D Gantt view all render the returned state/timeline. The left navigation links to each major lab section and can collapse on desktop.

```text
frontend/app.js ── HTTP/JSON ── backend/server.c ── backend/scheduler.c
      │                                  │
      ├── frontend/3d/scene.js           ├── process.c (records and list)
      ├── frontend/3d/gantt3d.js         └── queue.c (FCFS/RR ring queue)
      ├── 2D Gantt + metrics
      ├── backend/dsa.c (C-owned structures and operations)
      └── backend/memory.c (C-owned segment allocator)
```

## Algorithms and rules

| Algorithm | Rule |
|---|---|
| FCFS | FIFO by arrival to the ready queue; non-preemptive |
| SJF | Shortest original burst among ready jobs; non-preemptive |
| SRTF | Shortest remaining burst, reconsidered at each time unit |
| Priority | Lowest numeric value first; configurable preemptive/non-preemptive |
| Round Robin | FIFO rotation with positive configurable quantum |

For SJF, SRTF, and priority ties resolve by arrival time, then lower PID. Simultaneous FCFS/RR arrivals retain workload input order. At an RR quantum boundary, processes arriving at that boundary enter the queue before the yielding process. Priority aging decreases an effective priority by one each `aging_interval` units of ready waiting; zero disables aging. Each process may request at most one I/O burst, serviced by a single FIFO device.

## Metrics conventions

- Turnaround = completion − arrival.
- Waiting = turnaround − CPU burst − I/O service duration. Each process may have one I/O request after a configured amount of CPU service; a single FIFO device handles requests.
- Response = first CPU start − arrival.
- Utilization = busy CPU time divided by elapsed time from time zero, including idle time.
- Throughput = completed processes divided by elapsed time from time zero.
- Context switches count transitions between different process IDs, including across an intervening idle period; initial dispatch is excluded.
- Preemption counts an incomplete running process displaced by another process. RR quantum expiration counts only if another process runs.
- The timeline uses PID `-1` for idle and merges adjacent execution slices for the same PID.

During replay, the API returns the state at the current logical time. The schedule is calculated in full at start and replay only reveals it incrementally. Play sends backend ticks; pause prevents further play ticks; Next Step advances one time unit; the timeline scrubber calls the backend seek endpoint and pauses at the selected time. The event audit lists arrivals, dispatches, idle spans, CPU-yield boundaries, and completions based on the returned C timeline.

## Data structures

- `Process` records are managed by a dynamically allocated linked-list registry in `process.c`.
- `queue.c` implements a bounded circular integer queue. FCFS and Round Robin use it for ready-process ordering.
- SJF, SRTF, and priority use deterministic scans over the process array. A heap is not claimed or currently used.
- The DSA engine currently supports arrays, linked lists, stacks, queues, deques, array priority queue, binary tree/BST, min/max heap, open-addressed and chained hash tables, sorting/searching, graph traversal, recursion examples, and Hanoi. See `DSA_MODULES.md` for implemented and outstanding details.
- The memory lab is a C-owned address-ordered segment allocator for First Fit, Best Fit, Worst Fit, deallocation/coalescing, and compaction. It is not connected to host physical memory.

## API

- `GET /api/status`
- `GET /api/scenarios`
- `POST /api/simulation/start` with `{algorithm, quantum, aging, preemptive, processes}`
- `GET /api/simulation/state`
- `POST /api/simulation/step`, `/tick`, `/pause`, `/resume`, `/reset`
- `POST /api/simulation/seek` with `{time}`
- `POST /api/compare` with a process list and quantum
- `POST /api/dsa/start`, `/api/dsa/operation`, `/api/dsa/previous`, `/api/dsa/reset`; `GET /api/dsa/state`
- `GET /api/memory/state`; `POST /api/memory/allocate`, `/free`, `/compact`, `/reset`, `/demo`

The server binds to 127.0.0.1. It serves the static frontend from `frontend/` and supports one local request at a time. For classroom or production multi-user use, replace the minimal HTTP/JSON layer with a hardened server/parser and concurrency model.

## Verification status and known gaps

The current C test suite covers scheduler policies, I/O scheduling, implemented DSA operations, and memory placement/coalescing/compaction. The Windows `test.bat` build and C tests passed during this development pass. Frontend JavaScript syntax checks passed. End-to-end browser/API synchronization could not be verified here because loopback socket access was denied.

Processes can opt into one I/O burst; blocked processes enter the FIFO waiting queue and return to READY when the simulated device completes service. DSA and memory states are held in server memory; only saved CPU workloads use browser local storage. The DSA feature set and memory API are not yet the full master-prompt scope; see the outstanding items in `DSA_MODULES.md`. No host OS process or hardware monitoring is performed.
