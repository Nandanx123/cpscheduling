#ifndef SCHEDULX_QUEUE_H
#define SCHEDULX_QUEUE_H

#include <stddef.h>

typedef struct {
    int *items;
    size_t capacity, head, count;
} IntQueue;

int queue_init(IntQueue *q, size_t capacity);
void queue_destroy(IntQueue *q);
int queue_is_empty(const IntQueue *q);
int queue_enqueue(IntQueue *q, int value);
int queue_dequeue(IntQueue *q, int *value);

#endif
