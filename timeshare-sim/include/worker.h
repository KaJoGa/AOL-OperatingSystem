/*
 * worker.h
 * ---------------------------------------------------------------------------
 * The child-process side of the simulation: the "user program" that the
 * scheduler time-shares. It does real CPU-bound work and reports progress
 * through the shared-memory region.
 * ---------------------------------------------------------------------------
 */
#ifndef WORKER_H
#define WORKER_H

#include "pcb.h"

/*
 * Entry point for a child process. Never returns (the loop ends only when the
 * scheduler kills the child once its work_total is reached).
 *
 *   slot       : index of this process in the shared arrays (0-based)
 *   name       : label such as "P2", used in the child's heartbeat line
 *   work_total : how many work units this process must complete
 *   shared     : mmap()'d region where the child publishes its progress
 */
void worker_run(int slot, const char *name, long work_total, SharedState *shared);

#endif /* WORKER_H */
