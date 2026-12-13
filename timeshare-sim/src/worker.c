/*
 * worker.c
 * ---------------------------------------------------------------------------
 * The child process ("user program") that the scheduler time-shares.
 *
 * Each child does REAL CPU-bound work: it keeps testing numbers for primality.
 * Every completed unit of work is published to the shared-memory region so the
 * parent can draw a live progress bar and notice when the child is about to
 * finish (enabling the "early yield" when a process ends before its quantum
 * is up).
 *
 * The child only ever runs when the scheduler has resumed it with SIGCONT;
 * when the scheduler sends SIGSTOP, the kernel freezes the child mid-work.
 * That is the actual time-sharing: the kernel, not this code, decides when
 * these instructions execute.
 * ---------------------------------------------------------------------------
 */
#define _POSIX_C_SOURCE 200809L
#include "worker.h"

#include <stdio.h>
#include <unistd.h>

/* A deliberately simple primality test. We do not care about the result; we
   only want honest CPU work whose cost is easy to reason about. */
static int is_prime(long n)
{
    if (n < 2) return 0;
    for (long d = 2; d * d <= n; ++d)
        if (n % d == 0) return 0;
    return 1;
}

/* Roughly how much CPU one "work unit" costs. Each unit counts how many primes
   lie in a window of this many consecutive large numbers. The window is sized
   so a single unit takes on the order of ~100-200 ms on a typical machine,
   which means a 1000 ms quantum spans several units and real preemption (not
   just early-yield) is visible. Tune this if your machine is much faster or
   slower. */
#define WORK_UNIT_WINDOW  40000L
#define WORK_UNIT_BASE    1000000007L   /* start testing from a large prime-ish base */

void worker_run(int slot, const char *name, long work_total, SharedState *shared)
{
    long done = 0;
    long base = WORK_UNIT_BASE + (long)slot * WORK_UNIT_WINDOW;

    while (done < work_total) {
        /* One work unit = scan a window of large numbers and count the primes.
           This is honest, non-trivial CPU work the kernel must schedule; it
           cannot be optimised away because we accumulate the count. */
        volatile long primes = 0;
        long start = base + done * WORK_UNIT_WINDOW;
        for (long n = start; n < start + WORK_UNIT_WINDOW; ++n)
            if (is_prime(n)) primes++;

        done++;
        shared->work_done[slot] = done;   /* publish progress to the parent */

        /* A quiet heartbeat so a viewer can see the child actually running
           during its quantum. Printed occasionally to avoid flooding the log;
           the scheduler's own output is meant to be the main event. */
        printf("        . %s (pid=%d) finished work unit %ld/%ld\n",
               name, (int)getpid(), done, work_total);
        fflush(stdout);
    }

    /* Work finished. Exit normally; the parent will see SIGCHLD and reap us. */
    _exit(0);
}
