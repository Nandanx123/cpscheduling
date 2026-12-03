# DSA Laboratory: implementation status

## Backend execution model

`backend/dsa.c` owns the experiment state and operations. The API retains one current experiment and up to 64 pre-operation snapshots. Each operation returns the resulting state, stable node IDs where applicable, comparison/move counters, and a bounded event log. The browser renders those returned records in 3D and in the state/event panels; it does not calculate results.

The current selector includes arrays, three linked-list variants, stack, queue, circular queue, deque, an ordered-array priority queue, binary tree, BST, min/max heap, three hash collision modes, adjacency-matrix graph, recursion, and Hanoi.

## Current operation coverage

| Area | Implemented in C | Still outstanding |
|---|---|---|
| Arrays | Insert, delete by index, update, traversal, linear and binary search, bubble/selection/insertion/merge/quick sort | Animated per-comparison steps; measured timing; merge/quick partition event traces |
| Linked lists | Singly, doubly, circular; insert/delete by position, search, reverse, backend links and stable node IDs | Dedicated insert-at-head/tail API names, backward traversal UI, per-link operation events |
| Stack | Push, pop, peek, bounded overflow/underflow | Explicit isEmpty/isFull operations and call-stack experiment view |
| Queue | Enqueue, dequeue, front/rear | Explicit isEmpty/isFull outputs; independent linked-list queue implementation |
| Circular queue | Ring indices, wraparound, enqueue/dequeue, front/rear | Animated pointer movement and individual occupancy slots in the 3D view |
| Deque | Circular storage; insert/delete from either end | Full UI explanation and pointer visualization |
| Priority queue | Array-backed ascending priority order, insertion and peek | Deletion UI, linked-list and heap-backed variants; configurable tie policy |
| Trees | Level-order binary tree insertion/deletion; BST insert/search/delete; inorder/preorder/postorder | Expression tree, iterative traversals, tree builder controls and traversal-by-step playback |
| Heaps | Min/max heap insert, delete-root, peek | Build-heap, heapify, heap array/tree synchronization and step events |
| Hashing | Division and multiplication bucket methods; linear/quadratic probing; separate chaining; insert/search/delete | Collision trace panel, quadratic probing behavior for every capacity, table resizing |
| Graphs | Directed/undirected unweighted adjacency matrix; BFS and DFS | Adjacency lists, weights, recursive DFS, isolated/disconnected traversal UI, visited queue/stack snapshots |
| Recursion | C factorial and Fibonacci results with call-count metric | Per-call stack frames, base-case/return events, recursive search experiment |
| Tower of Hanoi | C generates legal moves for up to 7 disks; Three.js derives rod state from those returned moves | Play/pause/step through the move sequence and recursive call trace |
| Memory | C variable-partition allocator: First/Best/Worst Fit, free/coalesce, compaction, external fragmentation | Static allocation, malloc/calloc/realloc demonstrations, internal fragmentation, allocation failure injection |

## Visualization and learning content still required

The DSA page presently provides a general operation selector, returned-state JSON, an operation log, and Three.js views for arrays, lists, trees, heaps, graphs, hash slots, stacks, and Hanoi. It does not yet provide the complete per-experiment definition, algorithm walkthrough, C source listing, viva questions, dedicated controls, or visual event animation required by the master prompt. The current single page also still needs the four-entry homepage and dedicated category/experiment navigation.

Operation counts are deterministic counters from the C engine. They are not measured wall-clock benchmarks. The UI labels theoretical complexity separately from those counts. No benchmark timing claims are made.
