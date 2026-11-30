#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "map.h"
#include "search.h"

#define REPEATS 500   /* each search is run this many times; the average is reported */

typedef SearchResult (*SearchFn)(const Map *, Objective);

static Map TheMap;

/* average run time of one call, in microseconds (clock() is too coarse for a single run) */
static double time_search(SearchFn fn, const Map *m, Objective obj, SearchResult *out) {
    clock_t t0, t1;
    int i;
    t0 = clock();
    for (i = 0; i < REPEATS; i++) *out = fn(m, obj);
    t1 = clock();
    return 1e6 * (double)(t1 - t0) / CLOCKS_PER_SEC / REPEATS;
}

static void print_route(FILE *out, const Map *m, const int *path, int len) {
    int i;
    for (i = 0; i < len; i++) {
        if (i > 0) fprintf(out, " -> ");
        print_node(out, m, path[i]);
    }
    fprintf(out, "\n");
}

static void print_report(FILE *out, const Map *m,
                         SearchResult res[2][NUM_OBJECTIVES], double us[2][NUM_OBJECTIVES],
                         const WeightedResult *wr)
{
    int o, i;
    const char *algo[2] = {"DFS", "BFS"};

    fprintf(out, "==================================================================\n");
    fprintf(out, " MCO2 - Spire map generation and traversal\n");
    fprintf(out, "==================================================================\n");
    fprintf(out, "Grid: %d columns x %d floors   Nodes: %d   Edges: %d\n",
             COLS, ROWS, m->numNodes, m->numEdges);
    fprintf(out, "\n");

    fprintf(out, "---- adjacency matrix and adjacency list ----\n\n");
    print_adjacency_matrix(out, m);
    fprintf(out, "\n");
    print_adjacency_list(out, m);

    fprintf(out, "\n---- node types per position ----\n\n");
    print_node_grid(out, m);
    fprintf(out, "\n");
    print_node_table(out, m);

    fprintf(out, "\n---- routes found by DFS and BFS ----\n");
    fprintf(out, "(route notation: (Floor,Column)Type, floor 1 = start, floor %d = end)\n", ROWS);
    for (o = 0; o < NUM_OBJECTIVES; o++) {
        fprintf(out, "\n%s\n", objective_name((Objective)o));
        for (i = 0; i < 2; i++) {
            fprintf(out, "  %s: %d node(s)\n    ", algo[i], res[i][o].count);
            print_route(out, m, res[i][o].path, res[i][o].length);
        }
    }

    fprintf(out, "\n---- comparative runtimes (average of %d runs, microseconds) ----\n", REPEATS);
    fprintf(out, "%-42s %12s %12s\n", "Route", "DFS (us)", "BFS (us)");
    for (o = 0; o < NUM_OBJECTIVES; o++)
        fprintf(out, "%-42s %12.3f %12.3f\n", objective_name((Objective)o), us[0][o], us[1][o]);

    fprintf(out, "\n---- BONUS: weighted edges, cheapest route to the end (Dijkstra) ----\n");
    if (wr->found) {
        fprintf(out, "Total cost: %d\n  ", wr->cost);
        print_route(out, m, wr->path, wr->length);
        fprintf(out, "Edge weights along the route:");
        for (i = 0; i + 1 < wr->length; i++)
            fprintf(out, " %d", edge_weight(m, wr->path[i], wr->path[i + 1]));
        fprintf(out, "\n");
    } else {
        fprintf(out, "No route found.\n");
    }
}

int main(int argc, char *argv[]) {
    char OutputFileName[256];
    char err[128];
    unsigned long seed = 0;
    int o, valid;
    FILE *OutputFile = NULL;
    SearchResult res[2][NUM_OBJECTIVES];
    double us[2][NUM_OBJECTIVES];
    WeightedResult wr;

    /* 1: get the seed and output filename (from the command line, or ask) */
    if (argc >= 3) {
        seed = strtoul(argv[1], NULL, 10);
        snprintf(OutputFileName, sizeof(OutputFileName), "%s", argv[2]);
    } else {
        printf("Enter seed (0 = random map): ");
        if (scanf("%lu", &seed) != 1) {
            printf("Error: Failed to read seed.\n");
            return 1;
        }
        printf("Enter output filename (with extension): ");
        if (scanf("%255s", OutputFileName) != 1) {
            printf("Error: Failed to read output filename.\n");
            return 1;
        }
    }
    if (seed == 0) seed = (unsigned long)time(NULL);

    /* 2: generate the map */
    seed_rng(seed);
    generate_map(&TheMap);
    valid = validate_map(&TheMap, err, sizeof(err));
    /* the rules check is not part of the report; only complain (on stderr) if it ever fails */
    if (!valid) fprintf(stderr, "Warning: generated map breaks a rule: %s\n", err);

    /* 3: run DFS and BFS for the four routes (index 0 = DFS, 1 = BFS), then the bonus */
    for (o = 0; o < NUM_OBJECTIVES; o++) {
        us[0][o] = time_search(dfs_search, &TheMap, (Objective)o, &res[0][o]);
        us[1][o] = time_search(bfs_search, &TheMap, (Objective)o, &res[1][o]);
    }
    wr = cheapest_route(&TheMap);

    /* 4: show on screen and write to the output file */
    print_report(stdout, &TheMap, res, us, &wr);

    OutputFile = fopen(OutputFileName, "w");
    if (OutputFile == NULL) {
        printf("Error: Could not open file %s for writing.\n", OutputFileName);
        free_map(&TheMap);
        return 1;
    }
    print_report(OutputFile, &TheMap, res, us, &wr);
    fclose(OutputFile);

    free_map(&TheMap);
    printf("\nProcess completed successfully. Results saved to %s\n", OutputFileName);
    return 0;
}
