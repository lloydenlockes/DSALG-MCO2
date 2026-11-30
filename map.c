#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "map.h"

/* ===================== Random number generator (xorshift64*) ===================== */
static unsigned long long rng_state = 88172645463325252ULL;

void seed_rng(unsigned long seed) {
    rng_state = 88172645463325252ULL ^ ((unsigned long long)seed * 2685821657736338717ULL);
    if (rng_state == 0) rng_state = 88172645463325252ULL;
}

/* uniform integer in [0, n-1] */
static int rnd(int n) {
    unsigned long long x = rng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng_state = x;
    return (int)(((x * 2685821657736338717ULL) >> 33) % (unsigned long long)n);
}

/* ===================== Small helpers ===================== */
static const int TYPE_PCT[NUM_TYPES] = {
    PCT_ENEMY, PCT_MYSTERY, PCT_TREASURE, PCT_REST, PCT_MERCHANT
};

const char *type_name(NodeType t) {
    switch (t) {
        case ENEMY:    return "Enemy";
        case MYSTERY:  return "Mystery";
        case TREASURE: return "Treasure";
        case REST:     return "Rest";
        case MERCHANT: return "Merchant";
        default:       return "?";
    }
}

char type_symbol(NodeType t) {
    switch (t) {
        case ENEMY:    return 'E';
        case MYSTERY:  return '?';
        case TREASURE: return 'T';
        case REST:     return 'R';
        case MERCHANT: return '$';
        default:       return '!';
    }
}

int count_type(const Map *m, NodeType t) {
    int i, c = 0;
    for (i = 0; i < m->numNodes; i++)
        if (m->nodes[i].type == t) c++;
    return c;
}

/* Rest / Treasure / Merchant may not be followed by a node of the same type */
static int is_restricted(NodeType t) {
    return t == REST || t == TREASURE || t == MERCHANT;
}

static int span(int a, int b) { return a > b ? a - b : b - a; }

/* ===================== Step 1: choose the columns of every row ===================== */
static int pick_columns(int count, int *cols) {
    int pool[COLS], i, j, k, tmp;
    for (i = 0; i < COLS; i++) pool[i] = i;
    for (i = 0; i < count; i++) {                 /* partial Fisher-Yates shuffle */
        j = i + rnd(COLS - i);
        tmp = pool[i]; pool[i] = pool[j]; pool[j] = tmp;
        cols[i] = pool[i];
    }
    for (i = 1; i < count; i++) {                 /* sort ascending (insertion sort) */
        k = cols[i];
        for (j = i - 1; j >= 0 && cols[j] > k; j--) cols[j + 1] = cols[j];
        cols[j + 1] = k;
    }
    return count;
}

/* ===================== Step 2: edges between two consecutive rows =====================
   A = sorted columns of the lower row, B = sorted columns of the upper row.
   Edges that do not cross, and that cover every node of both rows, always form a
   monotone "staircase" through the grid of index pairs (i, j): from (0,0) to
   (na-1, nb-1), each step moving to (i+1,j), (i,j+1) or (i+1,j+1). Every cell on
   the staircase is an edge A[i] -> B[j] and must span at most MAX_COL_SPAN columns.
   can[i][j] = "the end is still reachable from cell (i,j) using only valid cells",
   then a random walk that only steps on cells with can = 1 builds the edges.
   Returns the number of edges written, or 0 if no valid staircase exists. */
static int link_rows(const int *A, int na, const int *B, int nb, int *fromIdx, int *toIdx) {
    int can[COLS][COLS];
    int i, j, n = 0;

    for (i = na - 1; i >= 0; i--) {
        for (j = nb - 1; j >= 0; j--) {
            if (span(A[i], B[j]) > MAX_COL_SPAN)      can[i][j] = 0;
            else if (i == na - 1 && j == nb - 1)      can[i][j] = 1;
            else can[i][j] = (i + 1 < na            && can[i + 1][j])     ||
                             (j + 1 < nb            && can[i][j + 1])     ||
                             (i + 1 < na && j + 1 < nb && can[i + 1][j + 1]);
        }
    }
    if (!can[0][0]) return 0;

    i = 0; j = 0;
    for (;;) {
        int di[3], dj[3], k = 0, pick;
        fromIdx[n] = i; toIdx[n] = j; n++;
        if (i == na - 1 && j == nb - 1) break;
        if (i + 1 < na            && can[i + 1][j])     { di[k] = 1; dj[k] = 0; k++; }
        if (j + 1 < nb            && can[i][j + 1])     { di[k] = 0; dj[k] = 1; k++; }
        if (i + 1 < na && j + 1 < nb && can[i + 1][j + 1]) { di[k] = 1; dj[k] = 1; k++; }
        pick = rnd(k);
        i += di[pick];
        j += dj[pick];
    }
    return n;
}

/* ===================== Step 3: node types ===================== */
static NodeType pick_type(const int *allowed) {
    int total = 0, t, r;
    for (t = 0; t < NUM_TYPES; t++)
        if (allowed[t]) total += TYPE_PCT[t];
    r = rnd(total);
    for (t = 0; t < NUM_TYPES; t++) {
        if (!allowed[t]) continue;
        if (r < TYPE_PCT[t]) return (NodeType)t;
        r -= TYPE_PCT[t];
    }
    return ENEMY;   /* not reached */
}

/* ===================== generate_map ===================== */
void generate_map(Map *m) {
    int cols[ROWS][COLS], cnt[ROWS];
    int firstId[ROWS];
    int edgeFrom[MAX_NODES * 5], edgeTo[MAX_NODES * 5], numEdges;
    int r, c, i, u, v, ok;
    AdjNode *tail[MAX_NODES];

    /* (a) choose nodes + edges; retry the whole layout if some row pair cannot be linked
           with edges of span <= MAX_COL_SPAN */
    do {
        ok = 1;
        numEdges = 0;
        for (r = 0; r < ROWS; r++) {
            int lo = (r == 0 || r == ROWS - 1) ? END_ROW_MIN_NODES : MID_ROW_MIN_NODES;
            int hi = (r == 0 || r == ROWS - 1) ? END_ROW_MAX_NODES : MID_ROW_MAX_NODES;
            cnt[r] = pick_columns(lo + rnd(hi - lo + 1), cols[r]);
        }
        firstId[0] = 0;
        for (r = 1; r < ROWS; r++) firstId[r] = firstId[r - 1] + cnt[r - 1];

        for (r = 0; r < ROWS - 1 && ok; r++) {
            int fi[COLS * 2], ti[COLS * 2];
            int n = link_rows(cols[r], cnt[r], cols[r + 1], cnt[r + 1], fi, ti);
            if (n == 0) { ok = 0; break; }
            for (i = 0; i < n; i++) {
                edgeFrom[numEdges] = firstId[r]     + fi[i];
                edgeTo[numEdges]   = firstId[r + 1] + ti[i];
                numEdges++;
            }
        }
    } while (!ok);

    /* (b) fill the Map structure: nodes */
    memset(m, 0, sizeof(*m));
    for (r = 0; r < ROWS; r++)
        for (c = 0; c < COLS; c++) m->idAt[r][c] = -1;

    m->numNodes = firstId[ROWS - 1] + cnt[ROWS - 1];
    for (r = 0; r < ROWS; r++) {
        for (i = 0; i < cnt[r]; i++) {
            int id = firstId[r] + i;
            m->nodes[id].row = r;
            m->nodes[id].col = cols[r][i];
            m->idAt[r][cols[r][i]] = id;
        }
    }

    /* (c) edges: adjacency matrix + adjacency list (appended at the tail, so each
           list is in ascending column order) */
    m->numEdges = numEdges;
    for (u = 0; u < m->numNodes; u++) { m->list[u] = NULL; tail[u] = NULL; }
    for (i = 0; i < numEdges; i++) {
        AdjNode *a = (AdjNode *)malloc(sizeof(AdjNode));
        if (a == NULL) { fprintf(stderr, "Out of memory\n"); exit(1); }
        u = edgeFrom[i]; v = edgeTo[i];
        a->to = v; a->next = NULL;
        if (tail[u] == NULL) m->list[u] = a; else tail[u]->next = a;
        tail[u] = a;
        m->matrix[u][v] = 1;
    }

    /* (d) node types, row by row so a node's parents are already typed.
           First row: Enemy only.  Last row: Rest only.
           A Rest/Treasure/Merchant node may not share its type with a parent; the
           row below the last cannot be Rest because every last-row node is Rest. */
    for (v = 0; v < m->numNodes; v++) {
        int allowed[NUM_TYPES], t;
        r = m->nodes[v].row;
        if (r == 0)        { m->nodes[v].type = ENEMY; continue; }
        if (r == ROWS - 1) { m->nodes[v].type = REST;  continue; }
        for (t = 0; t < NUM_TYPES; t++) allowed[t] = 1;
        if (r == ROWS - 2) allowed[REST] = 0;
        for (u = 0; u < v; u++)
            if (m->matrix[u][v] && is_restricted(m->nodes[u].type))
                allowed[m->nodes[u].type] = 0;
        m->nodes[v].type = pick_type(allowed);
    }
}

void free_map(Map *m) {
    int u;
    for (u = 0; u < m->numNodes; u++) {
        AdjNode *p = m->list[u];
        while (p != NULL) {
            AdjNode *nx = p->next;
            free(p);
            p = nx;
        }
        m->list[u] = NULL;
    }
}

/* ===================== validate_map: checks every rule of the specs ===================== */
static int fail(char *err, int size, const char *msg) {
    snprintf(err, (size_t)size, "%s", msg);
    return 0;
}

int validate_map(const Map *m, char *err, int errSize) {
    int rowCount[ROWS] = {0};
    int u, v, w, x, listEdges = 0;

    for (u = 0; u < m->numNodes; u++) rowCount[m->nodes[u].row]++;

    if (rowCount[0] < END_ROW_MIN_NODES || rowCount[0] > END_ROW_MAX_NODES)
        return fail(err, errSize, "first row must have 3-5 nodes");
    if (rowCount[ROWS - 1] < END_ROW_MIN_NODES || rowCount[ROWS - 1] > END_ROW_MAX_NODES)
        return fail(err, errSize, "last row must have 3-5 nodes");
    for (u = 1; u < ROWS - 1; u++)
        if (rowCount[u] < 1) return fail(err, errSize, "a middle row is empty");

    for (u = 0; u < m->numNodes; u++) {
        int hasIn = 0, hasOut = 0;
        if (m->nodes[u].row == 0 && m->nodes[u].type != ENEMY)
            return fail(err, errSize, "first row must be Enemy only");
        if (m->nodes[u].row == ROWS - 1 && m->nodes[u].type != REST)
            return fail(err, errSize, "last row must be Rest only");
        for (v = 0; v < m->numNodes; v++) {
            if (m->matrix[v][u]) hasIn = 1;
            if (!m->matrix[u][v]) continue;
            hasOut = 1;
            if (m->nodes[v].row != m->nodes[u].row + 1)
                return fail(err, errSize, "edge does not go to the next row (or is horizontal)");
            if (span(m->nodes[u].col, m->nodes[v].col) > MAX_COL_SPAN)
                return fail(err, errSize, "edge spans more than 2 columns");
            if (m->nodes[u].type == m->nodes[v].type && is_restricted(m->nodes[u].type))
                return fail(err, errSize, "consecutive Rest/Treasure/Merchant of the same type");
            /* crossing: lower ends u<w but upper ends v>x on the same row pair */
            for (w = 0; w < m->numNodes; w++) {
                if (m->nodes[w].row != m->nodes[u].row) continue;
                for (x = 0; x < m->numNodes; x++) {
                    if (!m->matrix[w][x]) continue;
                    if (m->nodes[u].col < m->nodes[w].col && m->nodes[v].col > m->nodes[x].col)
                        return fail(err, errSize, "two edges intersect");
                }
            }
        }
        if (m->nodes[u].row > 0 && !hasIn)
            return fail(err, errSize, "a node cannot be reached from the first row");
        if (m->nodes[u].row < ROWS - 1 && !hasOut)
            return fail(err, errSize, "a node has no way up to the last row");
    }

    /* list and matrix must describe the same graph; list nodes must be unique per source */
    for (u = 0; u < m->numNodes; u++) {
        AdjNode *p;
        for (p = m->list[u]; p != NULL; p = p->next) {
            AdjNode *q;
            if (!m->matrix[u][p->to]) return fail(err, errSize, "list edge missing in matrix");
            for (q = p->next; q != NULL; q = q->next)
                if (q->to == p->to) return fail(err, errSize, "duplicate connecting node");
            listEdges++;
        }
    }
    if (listEdges != m->numEdges) return fail(err, errSize, "list and matrix edge counts differ");

    snprintf(err, (size_t)errSize, "OK");
    return 1;
}

/* ===================== Printing ===================== */
void print_node(FILE *out, const Map *m, int id) {
    fprintf(out, "(F%d,C%d)%c", m->nodes[id].row + 1, m->nodes[id].col, type_symbol(m->nodes[id].type));
}

void print_adjacency_matrix(FILE *out, const Map *m) {
    int u, v;
    fprintf(out, "ADJACENCY MATRIX (%d x %d, row = from, column = to)\n", m->numNodes, m->numNodes);
    fprintf(out, "     ");
    for (v = 0; v < m->numNodes; v++) fprintf(out, "%2d ", v);
    fprintf(out, "\n");
    for (u = 0; u < m->numNodes; u++) {
        fprintf(out, " %2d |", u);
        for (v = 0; v < m->numNodes; v++) fprintf(out, "%2d ", m->matrix[u][v]);
        fprintf(out, "\n");
    }
}

void print_adjacency_list(FILE *out, const Map *m) {
    int u;
    AdjNode *p;
    fprintf(out, "ADJACENCY LIST (ID (floor,col)type -> IDs of the nodes it connects to)\n");
    for (u = 0; u < m->numNodes; u++) {
        fprintf(out, " %2d ", u);
        print_node(out, m, u);
        fprintf(out, " ->");
        for (p = m->list[u]; p != NULL; p = p->next) fprintf(out, " %d", p->to);
        if (m->list[u] == NULL) fprintf(out, " (none)");
        fprintf(out, "\n");
    }
}

void print_node_grid(FILE *out, const Map *m) {
    int r, c;
    fprintf(out, "NODE TYPE TABLE (E=Enemy  ?=Mystery  T=Treasure  R=Rest  $=Merchant  .=no node)\n");
    fprintf(out, "          ");
    for (c = 0; c < COLS; c++) fprintf(out, " C%d", c);
    fprintf(out, "\n");
    for (r = ROWS - 1; r >= 0; r--) {
        fprintf(out, "  Floor %2d", r + 1);
        for (c = 0; c < COLS; c++) {
            int id = m->idAt[r][c];
            fprintf(out, "  %c", id < 0 ? '.' : type_symbol(m->nodes[id].type));
        }
        fprintf(out, "\n");
    }
}

void print_node_table(FILE *out, const Map *m) {
    int id;
    fprintf(out, "NODE LIST\n");
    fprintf(out, "  ID  Floor  Col  Type\n");
    for (id = 0; id < m->numNodes; id++)
        fprintf(out, " %3d  %5d  %3d  %s\n", id, m->nodes[id].row + 1, m->nodes[id].col,
                type_name(m->nodes[id].type));
}
