#ifndef QUEUE_H
#define QUEUE_H

/* ---------- Queue of ints (growable array, FIFO) ----------
   Used by BFS. BFS keeps one entry per partial path, and the number of
   partial paths depends on the generated map, so the array grows on demand. */
typedef struct {
    int *items;
    int  head;       /* index of the next item to dequeue */
    int  tail;       /* index where the next item is enqueued */
    int  capacity;
} Queue;

int  CREATE_Q(Queue *Q);              /* returns 1 on success, 0 on failure */
int  ISEMPTY_Q(const Queue *Q);
int  ENQUEUE(Queue *Q, int elem);     /* returns 1 on success, 0 on failure */
int  DEQUEUE(Queue *Q);               /* returns -1 if the queue is empty */
void FREE_Q(Queue *Q);

#endif
