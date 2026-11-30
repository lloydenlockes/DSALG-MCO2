#ifndef SEARCH_H
#define SEARCH_H

#include "map.h"

/* The four route questions */
typedef enum {
    OBJ_MAX_TREASURE = 0,   /* most Treasure nodes encountered */
    OBJ_MAX_MYSTERY,        /* most Mystery nodes encountered  */
    OBJ_MIN_ENEMY,          /* safest route: fewest Enemy nodes */
    OBJ_MAX_ENEMY,          /* most dangerous route: most Enemy nodes */
    NUM_OBJECTIVES
} Objective;

const char *objective_name(Objective o);

typedef struct {
    int  found;             /* 1 if at least one start-to-end route exists */
    int  count;             /* number of nodes of the objective's type on the best route */
    int  length;            /* number of nodes on the route (always ROWS) */
    int  path[ROWS];        /* node IDs from first row to last row */
} SearchResult;

/* Depth-first search: explicit stack, explores one route to the end, then backtracks. */
SearchResult dfs_search(const Map *m, Objective obj);

/* Breadth-first search: queue, extends all routes one floor at a time. */
SearchResult bfs_search(const Map *m, Objective obj);

/* ---------- Bonus: edge weights + cheapest route ---------- */
typedef struct {
    int found;
    int cost;               /* total weight of the route */
    int length;
    int path[ROWS];
} WeightedResult;

int edge_weight(const Map *m, int u, int v);
WeightedResult cheapest_route(const Map *m);   /* Dijkstra */

#endif
