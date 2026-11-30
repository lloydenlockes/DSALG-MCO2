#include <stdio.h>
#include <stdlib.h>
#include "queue.h"

#define QUEUE_START_CAPACITY 256

int CREATE_Q(Queue *Q)
{
    Q->items = (int *)malloc(QUEUE_START_CAPACITY * sizeof(int));
    Q->head = 0;
    Q->tail = 0;
    Q->capacity = (Q->items != NULL) ? QUEUE_START_CAPACITY : 0;
    return Q->items != NULL;
}

int ISEMPTY_Q(const Queue *Q)
{
    return Q->head == Q->tail;
}

int ENQUEUE(Queue *Q, int e)
{
    if (Q->tail == Q->capacity) {
        int *bigger = (int *)realloc(Q->items, (size_t)Q->capacity * 2 * sizeof(int));
        if (bigger == NULL) {
            fprintf(stderr, "Queue error: out of memory\n");
            return 0;
        }
        Q->items = bigger;
        Q->capacity *= 2;
    }
    Q->items[Q->tail++] = e;
    return 1;
}

int DEQUEUE(Queue *Q)
{
    if (ISEMPTY_Q(Q)) {
        fprintf(stderr, "Queue error: underflow\n");
        return -1;
    }
    return Q->items[Q->head++];
}

void FREE_Q(Queue *Q)
{
    free(Q->items);
    Q->items = NULL;
    Q->head = Q->tail = Q->capacity = 0;
}
