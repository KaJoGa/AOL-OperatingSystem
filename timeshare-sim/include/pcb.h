/*
 * pcb.h
 * ---------------------------------------------------------------------------
 * Shared definitions for the time-sharing simulation:
 *   - process states
 *   - the Process Control Block (PCB) the scheduler keeps per process
 *   - the shared-memory region children use to report their progress
 *   - a few global constants
 * ---------------------------------------------------------------------------
 */
#ifndef PCB_H
#define PCB_H

#include <sys/types.h>   /* pid_t */

#define MAX_PROC     8   /* most processes we will ever schedule           */
#define NAME_LEN     8   /* room for "P1".."P8" plus the null terminator   */
#define GANTT_MAX  512   /* most ticks we remember for the Gantt chart     */

/*
 * Process state, using the same words as an OS textbook.
 *   NEW        : created (forked) but its arrival time has not come yet.
 *   READY      : waiting in the queue for its turn on the CPU.
 *   RUNNING    : currently holding the CPU (resumed with SIGCONT).
 *   TERMINATED : finished its work and has been reaped.
 */
typedef enum { NEW, READY, RUNNING, TERMINATED } ProcState;

/*
 * The slice of shared memory each child writes to so the parent can read the
 * child's live progress. Children have a separate address space after fork(),
 * so this mmap()'d region is how they communicate ("IPC").
 */
typedef struct {
    long work_done[MAX_PROC];   /* work units each child has completed so far */
} SharedState;

/*
 * Process Control Block: everything the scheduler needs to track one process.
 */
typedef struct {
    int       id;                 /* 1-based index, used for the name "P<id>" */
    char      name[NAME_LEN];     /* "P1", "P2", ...                          */
    pid_t     pid;                /* real OS process id from fork()           */
    ProcState state;

    long work_total;              /* total work units this process must do    */
    long work_done;               /* latest value copied from shared memory   */

    int  arrival_tick;            /* tick at which this process "arrives"      */
    int  start_tick;              /* first tick it got the CPU (-1 until then) */
    int  finish_tick;             /* tick at which it terminated (-1 until)    */
    int  context_switches;        /* how many times it was dispatched          */
} PCB;

#endif /* PCB_H */
