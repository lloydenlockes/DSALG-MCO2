#ifndef STACK_H
#define STACK_H

#include "map.h"

/* ---------- Stack of node IDs (array based) ----------
   Capacity MAX_NODES is more than enough: a path never holds more than
   ROWS nodes. Used by the iterative DFS to hold the current path. */
typedef struct {
    int items[MAX_NODES];
    int top;               /* index of top element, -1 when empty */
} Stack;

void CREATE(Stack *S);
int  ISEMPTY(const Stack *S);
int  ISFULL(const Stack *S);
void PUSH(Stack *S, int elem);
int  POP(Stack *S);
int  TOP(const Stack *S);

#endif
