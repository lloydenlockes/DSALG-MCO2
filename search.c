#include <stdio.h>
#include <stdlib.h>
#include "search.h"
#include "stack.h"
#include "queue.h"

const char *objective_name(Objective o) {
    switch (o) {
        case OBJ_MAX_TREASURE: return "Most Treasure nodes";
        case OBJ_MAX_MYSTERY:  return "Most Mystery nodes";
        case OBJ_MIN_ENEMY:    return "Safest route (fewest Enemy nodes)";
        case OBJ_MAX_ENEMY:    return "Most dangerous route (most Enemy nodes)";
        default:               return "?";
    }
}

/* ===================== Shared helpers ===================== */
static NodeType target_type(Objective obj) {
    switch (obj) {
        case OBJ_MAX_TREASURE: return TREASURE;
        case OBJ_MAX_MYSTERY:  return MYSTERY;
        default:               return ENEMY;
    }
}

/* 1 if node id counts toward the objective */
static int score(const Map *m, int id, Objective obj) {
    return m->nodes[id].type == target_type(obj);
}

/* is "a" a better count than "b" for this objective? */
static int better(Objective obj, int a, int b) {
    return (obj == OBJ_MIN_ENEMY) ? (a < b) : (a > b);
}

static void record_if_better(SearchResult *best, Objective obj, int count, const int *path, int len) {
    int i;
    if (!best->found || better(obj, count, best->count)) {
        best->found = 1;
        best->count = count;
        best->length = len;
        for (i = 0; i < len; i++) best->path[i] = path[i];
    }
}

static SearchResult empty_result(void) {
    SearchResult r;
    r.found = 0; r.count = 0; r.length = 0;
    return r;
}

/* ===================== Depth-first search =====================
   For every first-row node: push it, then keep going deeper along the first
   unused edge. At the last row the route is complete and is compared with the
   best one so far; then we pop (backtrack) and try the next edge.
   The stack always holds the current route, cursor[d] is the next unused edge
   of the node at depth d, and "count" is kept up to date incrementally. */
SearchResult dfs_search(const Map *m, Objective obj) {
    SearchResult best = empty_result();
    Stack S;
    AdjNode *cursor[ROWS];
    int start, count;

    for (start = 0; start < m->numNodes && m->nodes[start].row == 0; start++) {
        CREATE(&S);
        PUSH(&S, start);
        cursor[0] = m->list[start];
        count = score(m, start, obj);

        while (!ISEMPTY(&S)) {
            int depth = S.top;
            int u = TOP(&S);

            if (m->nodes[u].row == ROWS - 1) {            /* reached the last row */
                record_if_better(&best, obj, count, S.items, depth + 1);
                POP(&S);
                count -= score(m, u, obj);
            } else if (cursor[depth] != NULL) {            /* go deeper */
                int v = cursor[depth]->to;
                cursor[depth] = cursor[depth]->next;
                PUSH(&S, v);
                cursor[depth + 1] = m->list[v];
                count += score(m, v, obj);
            } else {                                       /* no edges left: backtrack */
                POP(&S);
                count -= score(m, u, obj);
            }
        }
    }
    return best;
}

/* ===================== Breadth-first search =====================
   Every queue entry is a partial route: (last node, count so far, link to the
   entry it extends). The queue is processed in FIFO order, so all routes that
   are k floors long are extended before any route that is k+1 long. A route
   that reaches the last row is complete; its nodes are recovered by following
   the parent links. */
typedef struct {
    int node;
    int parent;     /* index of the previous entry, -1 for a first-row node */
    int count;
} PathState;

SearchResult bfs_search(const Map *m, Objective obj) {
    SearchResult best = empty_result();
    PathState *pool = NULL;
    int poolSize = 0, poolCap = 1024;
    Queue Q;
    int start;

    pool = (PathState *)malloc((size_t)poolCap * sizeof(PathState));
    if (pool == NULL || !CREATE_Q(&Q)) {
        fprintf(stderr, "Out of memory\n");
        free(pool);
        return best;
    }

    for (start = 0; start < m->numNodes && m->nodes[start].row == 0; start++) {
        pool[poolSize].node = start;
        pool[poolSize].parent = -1;
        pool[poolSize].count = score(m, start, obj);
        ENQUEUE(&Q, poolSize);
        poolSize++;
    }

    while (!ISEMPTY_Q(&Q)) {
        int s = DEQUEUE(&Q);
        int u = pool[s].node;

        if (m->nodes[u].row == ROWS - 1) {                 /* complete route */
            int path[ROWS], len = 0, k, i;
            for (k = s; k != -1; k = pool[k].parent) path[len++] = pool[k].node;
            for (i = 0; i < len / 2; i++) {                 /* reverse: first row first */
                int t = path[i]; path[i] = path[len - 1 - i]; path[len - 1 - i] = t;
            }
            record_if_better(&best, obj, pool[s].count, path, len);
        } else {
            AdjNode *p;
            for (p = m->list[u]; p != NULL; p = p->next) {
                if (poolSize == poolCap) {
                    PathState *bigger = (PathState *)realloc(pool, (size_t)poolCap * 2 * sizeof(PathState));
                    if (bigger == NULL) { fprintf(stderr, "Out of memory\n"); goto done; }
                    pool = bigger;
                    poolCap *= 2;
                }
                pool[poolSize].node = p->to;
                pool[poolSize].parent = s;
                pool[poolSize].count = pool[s].count + score(m, p->to, obj);
                ENQUEUE(&Q, poolSize);
                poolSize++;
            }
        }
    }
done:
    FREE_Q(&Q);
    free(pool);
    return best;
}

/* ===================== Bonus: edge weights =====================
   Enemy -> any, any -> Enemy ................ 1
   Treasure <-> Mystery ...................... 1
   Treasure -> Rest/Merchant ................. 2
   Rest/Merchant -> Treasure/Mystery ......... 2
   Mystery -> Rest/Merchant .................. 3
   Rest <-> Merchant ......................... 4
   +1 if the edge spans 2 columns.
   Mystery -> Mystery is not in the table; we give it weight 1. */
int edge_weight(const Map *m, int u, int v) {
    NodeType a = m->nodes[u].type, b = m->nodes[v].type;
    int w, d = m->nodes[u].col - m->nodes[v].col;

    if (a == ENEMY || b == ENEMY)                                        w = 1;
    else if ((a == TREASURE && b == MYSTERY) || (a == MYSTERY && b == TREASURE)) w = 1;
    else if (a == TREASURE && (b == REST || b == MERCHANT))              w = 2;
    else if ((a == REST || a == MERCHANT) && (b == TREASURE || b == MYSTERY)) w = 2;
    else if (a == MYSTERY && (b == REST || b == MERCHANT))               w = 3;
    else if ((a == REST && b == MERCHANT) || (a == MERCHANT && b == REST)) w = 4;
    else                                                                 w = 1;

    if (d == 2 || d == -2) w++;
    return w;
}

/* Dijkstra from all first-row nodes (distance 0) to the cheapest last-row node. */
WeightedResult cheapest_route(const Map *m) {
    WeightedResult res;
    int dist[MAX_NODES], prev[MAX_NODES], done[MAX_NODES];
    int i, u, best = -1;

    res.found = 0; res.cost = 0; res.length = 0;
    for (i = 0; i < m->numNodes; i++) {
        dist[i] = -1;               /* -1 = infinity */
        prev[i] = -1;
        done[i] = 0;
        if (m->nodes[i].row == 0) dist[i] = 0;
    }

    for (;;) {
        AdjNode *p;
        u = -1;
        for (i = 0; i < m->numNodes; i++)
            if (!done[i] && dist[i] >= 0 && (u == -1 || dist[i] < dist[u])) u = i;
        if (u == -1) break;
        done[u] = 1;
        for (p = m->list[u]; p != NULL; p = p->next) {
            int w = dist[u] + edge_weight(m, u, p->to);
            if (dist[p->to] < 0 || w < dist[p->to]) { dist[p->to] = w; prev[p->to] = u; }
        }
    }

    for (i = 0; i < m->numNodes; i++)
        if (m->nodes[i].row == ROWS - 1 && dist[i] >= 0 && (best == -1 || dist[i] < dist[best])) best = i;

    if (best != -1) {
        int k, len = 0, j;
        for (k = best; k != -1; k = prev[k]) res.path[len++] = k;
        for (j = 0; j < len / 2; j++) {
            int t = res.path[j]; res.path[j] = res.path[len - 1 - j]; res.path[len - 1 - j] = t;
        }
        res.found = 1; res.cost = dist[best]; res.length = len;
    }
    return res;
}
