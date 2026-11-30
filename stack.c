#include <stdio.h>
#include "stack.h"

static void stack_error(const char *msg) {
    fprintf(stderr, "Stack error: %s\n", msg);
}

void CREATE(Stack *S)
{
    S->top = -1;
}

int ISEMPTY(const Stack *S)
{
    return S->top == -1;
}

int ISFULL(const Stack *S)
{
    return S->top == MAX_NODES - 1;
}

void PUSH(Stack *S, int e)
{
    if (ISFULL(S)) {
        stack_error("overflow");
        return;
    }
    S->items[++S->top] = e;
}

int POP(Stack *S)
{
    if (ISEMPTY(S)) {
        stack_error("underflow");
        return -1;
    }
    return S->items[S->top--];
}

int TOP(const Stack *S)
{
    if (ISEMPTY(S)) {
        stack_error("TOP on empty stack");
        return -1;
    }
    return S->items[S->top];
}
