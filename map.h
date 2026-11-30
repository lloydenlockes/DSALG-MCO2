#ifndef MAP_H
#define MAP_H

#include <stdio.h>

/* ===================== Tunable map parameters =====================
   Change these (and recompile) to test other map sizes / ratios. */
#define COLS 8                 /* grid width  */
#define ROWS 12                /* grid height (row 0 = start, row ROWS-1 = end) */
#define MAX_COL_SPAN 2         /* an edge may span at most this many columns */

#define END_ROW_MIN_NODES 3    /* first and last row: 3 to 5 nodes */
#define END_ROW_MAX_NODES 5
#define MID_ROW_MIN_NODES 2    /* every other row: at least 1; we use 2..6 */
#define MID_ROW_MAX_NODES 6    /* so the map is not a single-file corridor  */

/* node type chances (percent, must add up to 100) */
#define PCT_ENEMY    40
#define PCT_MYSTERY  25
#define PCT_TREASURE 15
#define PCT_REST     15
#define PCT_MERCHANT  5

#define MAX_NODES (COLS * ROWS)

typedef enum {
    ENEMY = 0, MYSTERY, TREASURE, REST, MERCHANT, NUM_TYPES
} NodeType;

/* one entry of the adjacency list (singly linked list per node) */
typedef struct AdjNode {
    int to;
    struct AdjNode *next;
} AdjNode;

typedef struct {
    int row, col;
    NodeType type;
} Node;

typedef struct {
    int numNodes;
    int numEdges;
    Node nodes[MAX_NODES];              /* nodes are numbered row by row, bottom to top */
    int  idAt[ROWS][COLS];              /* node ID at a grid position, -1 if empty      */
    int  matrix[MAX_NODES][MAX_NODES];  /* adjacency matrix: matrix[u][v]=1 if u -> v   */
    AdjNode *list[MAX_NODES];           /* adjacency list                               */
} Map;

/* ---- random numbers (own generator so a seed gives the same map on any OS) ---- */
void seed_rng(unsigned long seed);

/* ---- map generation ---- */
void generate_map(Map *m);
void free_map(Map *m);
/* returns 1 if the map obeys every rule of the specs, else 0 and writes the reason in err */
int  validate_map(const Map *m, char *err, int errSize);

/* ---- helpers ---- */
const char *type_name(NodeType t);
char        type_symbol(NodeType t);
int         count_type(const Map *m, NodeType t);

/* ---- printing ---- */
void print_adjacency_matrix(FILE *out, const Map *m);
void print_adjacency_list(FILE *out, const Map *m);
void print_node_grid(FILE *out, const Map *m);    /* table: type at each (row, col) */
void print_node_table(FILE *out, const Map *m);   /* table: ID, row, col, type      */
void print_node(FILE *out, const Map *m, int id); /* e.g. (F3,C5)T                  */

#endif
