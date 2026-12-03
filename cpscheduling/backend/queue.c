#include "queue.h"
#include <stdlib.h>

int queue_init(IntQueue *q, size_t capacity) {
    if (!q || !capacity) return 0;
    q->items = (int *)malloc(capacity * sizeof(int));
    if (!q->items) return 0;
    q->capacity = capacity; q->head = q->count = 0; return 1;
}
void queue_destroy(IntQueue *q) { if (q) { free(q->items); q->items = NULL; q->capacity = q->head = q->count = 0; } }
int queue_is_empty(const IntQueue *q) { return !q || q->count == 0; }
int queue_enqueue(IntQueue *q, int value) {
    size_t tail;
    if (!q || !q->items || q->count == q->capacity) return 0;
    tail = (q->head + q->count) % q->capacity; q->items[tail] = value; ++q->count; return 1;
}
int queue_dequeue(IntQueue *q, int *value) {
    if (!q || !q->items || !q->count || !value) return 0;
    *value = q->items[q->head]; q->head = (q->head + 1) % q->capacity; --q->count; return 1;
}
