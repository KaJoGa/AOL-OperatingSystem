/*
 * main.c
 * ---------------------------------------------------------------------------
 * Command-line front end. Parses options, builds a Config, and starts the
 * scheduler.
 *
 *   -q <ms>        quantum length in milliseconds        (default 400)
 *   -w <a,b,c,...> work units per process                (default 6,3,5,2)
 *   -a <a,b,c,...> arrival tick per process              (default all 0)
 *   -n             no colour (plain text)
 *   -h             help
 *
 * The number of processes is taken from the length of -w (or the default).
 * If -a is shorter than -w, the missing arrivals default to 0.
 *
 * Examples:
 *   ./timeshare                         built-in demo, all arrive at tick 0
 *   ./timeshare -q 1000                 slower quantum, easy to watch
 *   ./timeshare -w 6,3,5,2 -a 0,0,2,4   staggered arrivals (processes join late)
 * ---------------------------------------------------------------------------
 */
#define _POSIX_C_SOURCE 200809L
#include "scheduler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Parse a comma-separated list of longs into out[], up to max items.
   Returns the count parsed. */
static int parse_list(const char *s, long *out, int max)
{
    int n = 0;
    char buf[256];
    strncpy(buf, s, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    for (char *tok = strtok(buf, ","); tok && n < max; tok = strtok(NULL, ","))
        out[n++] = atol(tok);
    return n;
}

static void usage(const char *prog)
{
    printf("Usage: %s [-q ms] [-w w1,w2,...] [-a a1,a2,...] [-n] [-h]\n", prog);
    printf("  -q ms          quantum in milliseconds (default 400)\n");
    printf("  -w list        work units per process  (default 6,3,5,2)\n");
    printf("  -a list        arrival tick per process (default all 0)\n");
    printf("  -n             disable colour output\n");
    printf("  -h             show this help\n");
    printf("\nExamples:\n");
    printf("  %s -q 1000\n", prog);
    printf("  %s -w 6,3,5,2 -a 0,0,2,4\n", prog);
}

int main(int argc, char **argv)
{
    Config cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.quantum_ms = 400;
    cfg.use_color  = isatty(STDOUT_FILENO) ? 1 : 0;   /* colour only on a TTY */

    long work[MAX_PROC]    = {6, 3, 5, 2};
    long arrival[MAX_PROC] = {0, 0, 0, 0};
    int  nwork = 4, narr = 0;

    int opt;
    while ((opt = getopt(argc, argv, "q:w:a:nh")) != -1) {
        switch (opt) {
            case 'q': cfg.quantum_ms = atol(optarg); break;
            case 'w': nwork = parse_list(optarg, work, MAX_PROC); break;
            case 'a': narr  = parse_list(optarg, arrival, MAX_PROC); break;
            case 'n': cfg.use_color = 0; break;
            case 'h': usage(argv[0]); return 0;
            default:  usage(argv[0]); return 1;
        }
    }

    if (cfg.quantum_ms <= 0) cfg.quantum_ms = 400;
    if (nwork <= 0) { fprintf(stderr, "need at least one process\n"); return 1; }
    if (nwork > MAX_PROC) nwork = MAX_PROC;

    cfg.nproc = nwork;
    for (int i = 0; i < nwork; ++i) {
        cfg.work[i]    = work[i] > 0 ? work[i] : 1;         /* at least 1 unit */
        cfg.arrival[i] = (i < narr && arrival[i] > 0) ? (int)arrival[i] : 0;
    }

    return run_scheduler(&cfg);
}
