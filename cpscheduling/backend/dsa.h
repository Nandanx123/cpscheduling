#ifndef SCHEDULX_DSA_H
#define SCHEDULX_DSA_H

#include <stddef.h>

#define DSA_CAPACITY 128
#define DSA_HISTORY 64
#define DSA_EVENTS 64

typedef enum {
    DSA_ARRAY, DSA_SINGLY_LIST, DSA_DOUBLY_LIST, DSA_CIRCULAR_LIST,
    DSA_STACK, DSA_QUEUE, DSA_CIRCULAR_QUEUE, DSA_DEQUE,
    DSA_PRIORITY_QUEUE, DSA_BINARY_TREE, DSA_BST, DSA_MIN_HEAP, DSA_MAX_HEAP,
    DSA_HASH_LINEAR, DSA_HASH_QUADRATIC, DSA_HASH_CHAIN, DSA_HASH_MULTIPLICATION,
    DSA_GRAPH, DSA_RECURSION, DSA_HANOI
} DsaKind;

typedef struct {
    int disk, from, to;
} DsaHanoiMove;
typedef struct {
    int id, value, next, prev, left, right, active;
} DsaNode;

typedef struct {
    int id, value, position, success;
    char operation[40], detail[160];
} DsaEvent;
typedef struct {
    DsaKind kind;
    DsaNode nodes[DSA_CAPACITY];
    int order[DSA_CAPACITY];
    int count, capacity, front, rear, root, next_id;
    int adjacency[DSA_CAPACITY][DSA_CAPACITY];
    int visit_order[DSA_CAPACITY], visit_count;
    DsaHanoiMove hanoi_moves[DSA_CAPACITY];
    int hanoi_move_count, result_valid;
    long long result_value;
    char last_operation[40];
    int last_value, last_position;
    char last_explanation[160];
    char error[120];
    unsigned long comparisons, moves;
    DsaEvent events[DSA_EVENTS];
    int event_count, next_event_id;
} DsaState;

int dsa_init(DsaState *state, DsaKind kind, int capacity);
int dsa_apply(DsaState *state, const char *operation, int value, int position);
int dsa_step_back(DsaState *state, const DsaState *previous);
int dsa_kind_from_name(const char *name, DsaKind *kind);
const char *dsa_kind_name(DsaKind kind);
void dsa_state_json(const DsaState *state, char *out, size_t capacity);

#endif
