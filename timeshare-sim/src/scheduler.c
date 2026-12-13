/*
 * scheduler.c
 * ---------------------------------------------------------------------------
 * The parent process: a preemptive Round-Robin scheduler for real child
 * processes, driven by a timer and signals.
 *
 * MECHANISMS (the two the assessment asks for)
 *   TIMER  : setitimer(ITIMER_REAL) fires SIGALRM every quantum. Each SIGALRM
 *            is one scheduler "tick" and triggers a context switch.
 *   SIGNALS: SIGSTOP preempts the running child, SIGCONT dispatches the next
 *            one, SIGCHLD reports a finished child, SIGINT (Ctrl+C) triggers a
 *            clean shutdown that kills every surviving child.
 *
 * SAFETY
 *   Signal handlers do almost nothing: they only set a volatile sig_atomic_t
 *   flag. The main loop sleeps in sigsuspend() and does all the real work
 *   (printing, editing the PCB table, sending signals) with signals blocked,
 *   so there is no race between the handler and the loop and nothing
 *   async-signal-unsafe (like printf) runs inside a handler.
 * ---------------------------------------------------------------------------
 */
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE          /* for MAP_ANONYMOUS, SA_RESTART on glibc */
#include "scheduler.h"
#include "worker.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>

/* ---- flags set by signal handlers; read by the main loop ----------------- */
static volatile sig_atomic_t flag_alarm = 0;  /* a quantum elapsed            */
static volatile sig_atomic_t flag_child = 0;  /* a child changed state/exited */
static volatile sig_atomic_t flag_int   = 0;  /* Ctrl+C pressed               */

/* ---- scheduler state (only touched by the main loop) --------------------- */
static PCB         table[MAX_PROC];
static int         nproc   = 0;
static int         alive   = 0;      /* processes not yet TERMINATED          */
static int         arrived = 0;      /* processes whose arrival tick has come */
static int         current = -1;     /* index of the RUNNING process, or -1   */
static int         tick    = 0;      /* elapsed quanta                        */
static long        quantum_ms = 400;
static SharedState *shared  = NULL;

/* Gantt history: which process (by id) ran during each tick; 0 means idle. */
static int gantt[GANTT_MAX];
static int gantt_len = 0;

/* ---- ANSI colour, switched off automatically when output is not a TTY ---- */
static const char *C_RESET="", *C_DIM="", *C_RUN="", *C_RDY="", *C_NEW="",
                  *C_DONE="", *C_HEAD="", *C_EVT="";
static void setup_colour(int on)
{
    if (!on) return;
    C_RESET="\033[0m"; C_DIM="\033[2m"; C_RUN="\033[1;32m"; C_RDY="\033[33m";
    C_NEW="\033[36m"; C_DONE="\033[1;30m"; C_HEAD="\033[1;37m"; C_EVT="\033[1;35m";
}

/* ======================================================================== */
/* Signal handlers: tiny and async-signal-safe.                             */
/* ======================================================================== */
static void h_alarm(int s){ (void)s; flag_alarm = 1; }
static void h_child(int s){ (void)s; flag_child = 1; }
static void h_int  (int s){ (void)s; flag_int   = 1; }

/* ======================================================================== */
/* Timer control                                                            */
/* ======================================================================== */
static void arm_timer(long ms)
{
    struct itimerval t;
    t.it_value.tv_sec  = ms / 1000;
    t.it_value.tv_usec = (ms % 1000) * 1000;
    t.it_interval      = t.it_value;           /* repeat every quantum */
    setitimer(ITIMER_REAL, &t, NULL);
}
static void disarm_timer(void)
{
    struct itimerval t; memset(&t, 0, sizeof(t));
    setitimer(ITIMER_REAL, &t, NULL);
}

/* ======================================================================== */
/* Display helpers                                                          */
/* ======================================================================== */
static const char *state_str(ProcState s)
{
    switch (s) {
        case NEW:        return "NEW";
        case READY:      return "READY";
        case RUNNING:    return "RUNNING";
        default:         return "TERMINATED";
    }
}
static const char *state_colour(ProcState s)
{
    switch (s) {
        case NEW:        return C_NEW;
        case READY:      return C_RDY;
        case RUNNING:    return C_RUN;
        default:         return C_DONE;
    }
}

/* A 10-cell progress bar showing work_done / work_total. */
static void print_bar(long done, long total)
{
    int cells = 10;
    int filled = total > 0 ? (int)((done * cells) / total) : 0;
    if (filled > cells) filled = cells;
    int pct = total > 0 ? (int)((done * 100) / total) : 0;
    putchar('[');
    for (int i = 0; i < cells; ++i) putchar(i < filled ? '#' : '-');
    printf("] %3d%%", pct);
}

static void print_table(void)
{
    printf("  %sPID     NAME  STATE       PROGRESS           WORK      SW%s\n",
           C_HEAD, C_RESET);
    for (int i = 0; i < nproc; ++i) {
        PCB *p = &table[i];
        p->work_done = shared->work_done[i];      /* refresh from shared mem */
        printf("  %-6d  %-4s  %s%-10s%s  ",
               (int)p->pid, p->name,
               state_colour(p->state), state_str(p->state), C_RESET);
        print_bar(p->work_done, p->work_total);
        printf("  %4ld/%-4ld  %d%s\n",
               p->work_done, p->work_total, p->context_switches,
               (p->state == RUNNING ? "  <= ON CPU" : ""));
    }
}

/* ======================================================================== */
/* Round-robin queue helpers                                                */
/* ======================================================================== */
static int next_ready(int from)
{
    for (int step = 1; step <= nproc; ++step) {
        int i = (from + step) % nproc;
        if (table[i].state == READY) return i;
    }
    if (from >= 0 && table[from].state == READY) return from;
    return -1;
}

/* Release any process whose arrival tick has now come: NEW -> READY. */
static void admit_arrivals(void)
{
    for (int i = 0; i < nproc; ++i) {
        if (table[i].state == NEW && table[i].arrival_tick <= tick) {
            table[i].state = READY;
            arrived++;
            printf("  %s* %s arrived and joined the READY queue%s\n",
                   C_EVT, table[i].name, C_RESET);
        }
    }
}

/* Dispatch a process: mark RUNNING, resume with SIGCONT, (re)start the timer
   so the new process gets a full, fresh quantum. */
static void dispatch(int idx)
{
    current = idx;
    table[idx].state = RUNNING;
    table[idx].context_switches++;
    if (table[idx].start_tick < 0) table[idx].start_tick = tick;
    printf("  %sDISPATCH%s %s gets the CPU (SIGCONT), fresh %ldms quantum\n",
           C_EVT, C_RESET, table[idx].name, quantum_ms);
    kill(table[idx].pid, SIGCONT);
    arm_timer(quantum_ms);
}

/* Reap exited children (non-blocking). Marks them TERMINATED and records when.
   Returns the number reaped. */
static int reap(void)
{
    int status, reaped = 0;
    pid_t pid;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        for (int i = 0; i < nproc; ++i) {
            if (table[i].pid == pid && table[i].state != TERMINATED) {
                table[i].state = TERMINATED;
                table[i].finish_tick = tick;
                table[i].work_done = shared->work_done[i];
                alive--;
                reaped++;
                printf("  %sEXIT%s     %s finished all work -> reaped via "
                       "SIGCHLD (no zombie)\n", C_EVT, C_RESET, table[i].name);
                if (current == i) current = -1;
            }
        }
    }
    return reaped;
}

/* Kill every still-living child (used on Ctrl+C clean shutdown). */
static void kill_all(void)
{
    for (int i = 0; i < nproc; ++i) {
        if (table[i].state != TERMINATED) {
            kill(table[i].pid, SIGCONT);   /* a stopped child can't die first */
            kill(table[i].pid, SIGKILL);
            waitpid(table[i].pid, NULL, 0);
        }
    }
}

/* ======================================================================== */
/* Final report: Gantt chart + scheduling metrics                           */
/* ======================================================================== */
static void print_report(void)
{
    printf("\n%s=== GANTT CHART (one cell = one quantum) ===%s\n",
           C_HEAD, C_RESET);
    printf("  ");
    for (int t = 0; t < gantt_len; ++t) {
        if (gantt[t] == 0) printf("| idle ");
        else               printf("| P%-3d ", gantt[t]);
    }
    printf("|\n  ");
    for (int t = 0; t <= gantt_len; ++t) printf("%-6d", t);
    printf("(tick)\n");

    printf("\n%s=== SCHEDULING METRICS ===%s\n", C_HEAD, C_RESET);
    printf("  (times are in ticks; arrival is when the process entered)\n");
    printf("  NAME  ARRIVAL  START  FINISH  TURNAROUND  WAITING  RESPONSE\n");
    double sum_turn = 0, sum_wait = 0, sum_resp = 0;
    int counted = 0;
    for (int i = 0; i < nproc; ++i) {
        PCB *p = &table[i];
        if (p->finish_tick < 0) continue;       /* not finished (e.g. Ctrl+C) */
        int turnaround = p->finish_tick - p->arrival_tick;
        int response   = p->start_tick  - p->arrival_tick;
        /* waiting = time spent in the system but not running.
           running time (in ticks) is finish - start minus nothing here, so
           waiting = turnaround - (ticks it actually held the CPU). We measure
           CPU ticks as context_switches is not exact; instead derive waiting
           as turnaround - response - (burst-1) is fragile. Keep it simple and
           robust: waiting = turnaround - cpu_ticks, where cpu_ticks counts the
           quanta it ran. We approximate cpu_ticks by context_switches. */
        int cpu_ticks  = p->context_switches;   /* quanta it was dispatched   */
        int waiting    = turnaround - cpu_ticks;
        if (waiting < 0) waiting = 0;
        printf("  %-4s  %7d  %5d  %6d  %10d  %7d  %8d\n",
               p->name, p->arrival_tick, p->start_tick, p->finish_tick,
               turnaround, waiting, response);
        sum_turn += turnaround; sum_wait += waiting; sum_resp += response;
        counted++;
    }
    if (counted > 0) {
        printf("  %s---------------------------------------------------------%s\n",
               C_DIM, C_RESET);
        printf("  AVG %25.2f  %7.2f  %8.2f\n",
               sum_turn/counted, sum_wait/counted, sum_resp/counted);
    }
}

/* ======================================================================== */
/* The scheduler                                                            */
/* ======================================================================== */
int run_scheduler(const Config *cfg)
{
    quantum_ms = cfg->quantum_ms;
    nproc      = cfg->nproc;
    setup_colour(cfg->use_color);

    /* ---- shared memory so children can report progress -------------------- */
    shared = mmap(NULL, sizeof(SharedState), PROT_READ | PROT_WRITE,
                  MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared == MAP_FAILED) { perror("mmap"); return 1; }
    memset(shared, 0, sizeof(SharedState));

    printf("%s==============================================================%s\n",
           C_HEAD, C_RESET);
    printf(" TIME-SHARING SIMULATION  |  Round-Robin  |  quantum=%ldms  |  %d procs\n",
           quantum_ms, nproc);
    printf(" timer: setitimer/SIGALRM   switch: SIGSTOP/SIGCONT   reap: SIGCHLD\n");
    printf("%s==============================================================%s\n",
           C_HEAD, C_RESET);

    /* ---- install handlers with a shared mask so they don't interrupt each
            other mid-update ------------------------------------------------- */
    struct sigaction sa; memset(&sa, 0, sizeof(sa));
    sigemptyset(&sa.sa_mask);
    sigaddset(&sa.sa_mask, SIGALRM);
    sigaddset(&sa.sa_mask, SIGCHLD);
    sigaddset(&sa.sa_mask, SIGINT);
    sa.sa_flags = SA_RESTART;

    sa.sa_handler = h_alarm; sigaction(SIGALRM, &sa, NULL);
    sa.sa_flags  |= SA_NOCLDSTOP;                 /* no SIGCHLD on STOP/CONT */
    sa.sa_handler = h_child; sigaction(SIGCHLD, &sa, NULL);
    sa.sa_flags  &= ~SA_NOCLDSTOP;
    sa.sa_handler = h_int;   sigaction(SIGINT,  &sa, NULL);

    /* Block these signals; we will only accept them while parked in
       sigsuspend(). This removes the race where a signal arrives between
       checking a flag and going to sleep. */
    sigset_t block, idle_mask, old;
    sigemptyset(&block);
    sigaddset(&block, SIGALRM);
    sigaddset(&block, SIGCHLD);
    sigaddset(&block, SIGINT);
    sigprocmask(SIG_BLOCK, &block, &old);
    idle_mask = old;                              /* mask to use inside sigsuspend */

    /* ---- create children: fork, immediately SIGSTOP, wait until stopped --- */
    for (int i = 0; i < nproc; ++i) {
        fflush(stdout);                           /* avoid duplicated buffers */
        pid_t pid = fork();
        if (pid < 0) { perror("fork"); return 1; }
        if (pid == 0) {
            /* child: unblock signals we inherited blocked, then park */
            char cname[NAME_LEN];
            snprintf(cname, NAME_LEN, "P%d", i + 1);
            sigprocmask(SIG_SETMASK, &old, NULL);
            raise(SIGSTOP);                       /* wait for the first SIGCONT */
            worker_run(i, cname, cfg->work[i], shared);
            _exit(0);                             /* unreachable */
        }
        /* parent: fill the PCB */
        PCB *p = &table[i];
        p->id = i + 1;
        snprintf(p->name, NAME_LEN, "P%d", i + 1);
        p->pid = pid;
        p->work_total = cfg->work[i];
        p->work_done = 0;
        p->arrival_tick = cfg->arrival[i];
        p->start_tick = -1;
        p->finish_tick = -1;
        p->context_switches = 0;
        p->state = NEW;                           /* becomes READY on arrival */
        alive++;

        /* Wait until the child is really stopped before moving on, so every
           process starts cleanly parked in the queue (no startup race). */
        int status;
        waitpid(pid, &status, WUNTRACED);
    }

    /* ---- admit anyone arriving at tick 0 and dispatch the first ----------- */
    admit_arrivals();
    printf("\n%sInitial state (tick 0):%s\n", C_HEAD, C_RESET);
    print_table();

    int first = next_ready(-1);
    if (first >= 0) {
        printf("\n%s------ tick %d ------%s\n", C_DIM, tick, C_RESET);
        dispatch(first);
    } else {
        /* No one has arrived yet; start the clock so ticks still advance. */
        arm_timer(quantum_ms);
    }

    /* ---- main scheduling loop -------------------------------------------- */
    while (alive > 0) {
        sigsuspend(&idle_mask);                   /* sleep until a signal */

        if (flag_int) {                           /* Ctrl+C: clean shutdown */
            flag_int = 0;
            printf("\n%s[SIGINT] Ctrl+C: killing all children, no orphans left%s\n",
                   C_EVT, C_RESET);
            disarm_timer();
            kill_all();
            break;
        }

        /* A child finished before its quantum was up -> early yield. */
        if (flag_child) {
            flag_child = 0;
            int finisher = current;               /* who was on the CPU */
            int r = reap();
            if (r > 0) {
                /* The process that just finished held the CPU for this slice;
                   record that slice in the Gantt and count it as one tick. */
                if (finisher >= 0 && gantt_len < GANTT_MAX) {
                    gantt[gantt_len++] = table[finisher].id;
                    tick++;
                }
                if (alive > 0) {
                    int nxt = next_ready(current);
                    if (nxt >= 0) {
                        printf("  %s(early yield: %s finished before its quantum "
                               "ended)%s\n", C_DIM, table[finisher].name, C_RESET);
                        dispatch(nxt);
                    } else {
                        current = -1;
                        printf("  %sIDLE%s     no READY process (waiting for "
                               "arrivals)\n", C_EVT, C_RESET);
                        arm_timer(quantum_ms);
                    }
                    print_table();
                }
            }
        }

        /* A full quantum elapsed -> normal preempt + context switch. */
        if (flag_alarm) {
            flag_alarm = 0;

            /* The running process held the CPU for this whole slice: record it
               in the Gantt and count the tick. */
            if (gantt_len < GANTT_MAX)
                gantt[gantt_len++] = (current >= 0) ? table[current].id : 0;
            tick++;
            printf("\n%s------ tick %d ------%s\n", C_DIM, tick, C_RESET);

            /* Newly arriving processes enter the queue at this tick. */
            admit_arrivals();

            /* Preempt whoever was running. */
            if (current >= 0 && table[current].state == RUNNING) {
                kill(table[current].pid, SIGSTOP);
                table[current].state = READY;
                printf("  %sPREEMPT%s  %s used its quantum -> SIGSTOP, back to "
                       "READY\n", C_EVT, C_RESET, table[current].name);
            }

            /* A child might have exited exactly at the boundary. */
            reap();

            /* Pick and dispatch the next READY process (round-robin). */
            int start = (current >= 0) ? current : -1;
            int nxt   = next_ready(start);
            if (nxt >= 0) {
                dispatch(nxt);
            } else if (alive > 0) {
                current = -1;
                printf("  %sIDLE%s     no READY process (waiting for arrivals)\n",
                       C_EVT, C_RESET);
                arm_timer(quantum_ms);            /* keep the clock ticking */
            }

            print_table();
        }
    }

    disarm_timer();
    printf("\n%s==============================================================%s\n",
           C_HEAD, C_RESET);
    printf(" Simulation finished after %d ticks.\n", tick);
    printf("%s==============================================================%s\n",
           C_HEAD, C_RESET);

    print_report();

    munmap(shared, sizeof(SharedState));
    return 0;
}
