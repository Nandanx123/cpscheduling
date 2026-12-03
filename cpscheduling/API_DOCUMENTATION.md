# Local C API

The C server binds to `127.0.0.1`. JSON endpoints are served by `backend/server.c`; scheduling, DSA operations, and memory calculations execute in C. JSON requests must use `Content-Type: application/json`.

## Existing scheduling endpoints

| Method | Route | Purpose |
|---|---|---|
| GET | `/api/status` | Backend readiness |
| GET | `/api/scenarios` | Built-in workload scenarios |
| POST | `/api/simulation/start` | Compute a schedule |
| GET | `/api/simulation/state` | Current replay snapshot |
| POST | `/api/simulation/step` | Advance one time unit |
| POST | `/api/simulation/tick` | Advance if playback is resumed |
| POST | `/api/simulation/pause` | Pause replay |
| POST | `/api/simulation/resume` | Resume replay |
| POST | `/api/simulation/seek` | Seek with `{ "time": 4 }` |
| POST | `/api/simulation/reset` | Clear schedule |
| POST | `/api/compare` | Run the workload through each policy |

`/api/simulation/start` accepts `{ algorithm, quantum, aging, preemptive, processes }`. Each process has `{ pid, name, arrival, burst, priority, ioAfter?, ioBurst? }`. One optional I/O burst is supported per process.

## DSA endpoints

| Method | Route | Body / result |
|---|---|---|
| POST | `/api/dsa/start` | `{ "kind": "array", "capacity": 16 }` initializes isolated current state |
| GET | `/api/dsa/state` | State, values/links, counters, operation history |
| POST | `/api/dsa/operation` | `{ "operation": "insert", "value": 7, "position": 0 }` applies one C operation |
| POST | `/api/dsa/previous` | Restores the preceding snapshot |
| POST | `/api/dsa/reset` | Clears the current DSA experiment |

Current kinds include `array`, `singly-linked-list`, `doubly-linked-list`, `circular-linked-list`, `stack`, `queue`, `circular-queue`, `deque`, `priority-queue`, `binary-tree`, `bst`, `min-heap`, `max-heap`, `hash-linear`, `hash-quadratic`, `hash-chain`, `hash-multiplication`, `graph`, `recursion`, and `hanoi`.

Graph `add-edge` and `add-directed-edge` use `position` as the source vertex index and `value` as the target index. `bfs`/`dfs` use `position` as the starting index. Failed operations return the state with a non-empty `error` field and a failed event record.

## Memory endpoints

| Method | Route | Purpose |
|---|---|---|
| GET | `/api/memory/state` | Segments and fragmentation metrics |
| POST | `/api/memory/allocate` | `{ "size": 48, "strategy": "First Fit", "name": "Block A" }` |
| POST | `/api/memory/calloc` | `{ "count": 4, "size": 8, "strategy": "First Fit", "name": "Zeroed block" }` |
| POST | `/api/memory/realloc` | `{ "id": 1, "size": 72 }` |
| POST | `/api/memory/free` | `{ "id": 1 }` |
| POST | `/api/memory/compact` | Compact allocated segments |
| POST | `/api/memory/reset` | Reset the simulated address space |
| POST | `/api/memory/demo` | Load a fragmentation example |

Memory state and DSA state are currently held in process memory and reset when the server exits. Saved CPU workloads are stored in browser local storage. Disk persistence and multi-session isolation are not implemented yet.

## Limits

This is a lightweight local teaching server, not a production multi-user service. It handles one connection at a time and has bounded request/workload sizes. The loopback server and endpoints should only be used with trusted local input.
