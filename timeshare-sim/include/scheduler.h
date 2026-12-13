/*
 * scheduler.h
 * ---------------------------------------------------------------------------
 * Public entry point of the scheduler module. main.c parses the command line,
 * fills in a Config, and hands control to run_scheduler().
 * ---------------------------------------------------------------------------
 */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "pcb.h"

/* Configuration assembled by main.c from the command-line arguments. */
typedef struct {
    long quantum_ms;              /* time slice length in milliseconds        */
    int  nproc;                   /* number of processes                      */
    long work[MAX_PROC];          /* work units per process (-w)              */
    int  arrival[MAX_PROC];       /* arrival tick per process (-a)            */
    int  use_color;               /* 1 = ANSI colour on, 0 = plain text       */
} Config;

/* Run the whole simulation. Returns 0 on success. */
int run_scheduler(const Config *cfg);

#endif /* SCHEDULER_H */
