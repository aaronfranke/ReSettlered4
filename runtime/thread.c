/* Guest threads, cooperative: every guest thread runs on a host coroutine
 * of the one host thread (host.h), with its own CPU state, shadow stack,
 * guest stack and TEB. Only one runs at a time, so guest memory and the
 * runtime need no locks.
 *
 * A thread gives way where Windows would block or wait (Sleep, waiting for
 * an object, a contended critical section; thread_wait) and at loop
 * back-edges of the generated code when a timer asks for it
 * (YIELD_CHECK, rt_yield): with more than one runnable thread, the timer
 * thread sets rt_yield_pending every few milliseconds, so a busy thread
 * cannot starve the others, as Windows' preemption would not let it. The
 * switch at a back-edge is safe because the generated code keeps the
 * guest's registers in `cpu` and nothing live in C variables there.
 *
 * Switching stores the running thread's state and loads the next one's;
 * the thread that switches always loads the state of the one it switches
 * to, so a thread finds its own state loaded when it runs again. */
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "rt.h"

#define MAX_THREADS 32
#define HOST_STACK (64u << 20)  /* reserved per guest thread; the C stack of deep guest call chains */
#define TIMESLICE_US 4000

typedef struct {
    bool used, started, done;
    CPU cpu;
    uint32_t *shadow, shadow_top;
    HostCoro *coro;
    uint32_t id, teb, start, param, exit_code;
    int suspend;
    /* what the thread waits for: a deadline (0: none) and a condition (NULL:
     * none); both missing means it only gave way */
    bool waiting;
    uint64_t deadline;
    bool (*ready)(void *ctx);
    void *ctx;
} GThread;

static GThread threads[MAX_THREADS];
static int cur, nalive = 1;
static uint32_t next_id = 1;

/* the timer that asks a busy thread to give way */
static void *slice_timer(void *unused)
{
    (void)unused;
    for (;;) {
        host_sleep_us(TIMESLICE_US);
        if (nalive > 1)
            rt_yield_pending = 1;
    }
    return NULL;
}

void threads_init(uint32_t teb)
{
    GThread *t = &threads[0];
    t->used = t->started = true;
    t->coro = host_coro_main();
    if (!t->coro)
        fatal("cannot turn the host thread into a coroutine");
    t->shadow = rt_shadow;
    t->id = next_id++;
    t->teb = teb;
    if (!host_thread(slice_timer, 64 * 1024))
        fatal("cannot start the time slice timer");
}

uint32_t thread_current_id(void) { return threads[cur].id; }

static bool cond_met(const GThread *t, uint64_t now)
{
    if (!t->used || t->done || t->suspend > 0)
        return false;
    if (!t->started || !t->waiting)
        return true;
    if (t->ready && t->ready(t->ctx))
        return true;
    if (t->deadline && now >= t->deadline)
        return true;
    return !t->ready && !t->deadline;
}

static void switch_to(int i)
{
    GThread *c = &threads[cur], *n = &threads[i];
    c->cpu = cpu;
    c->shadow_top = rt_shadow_top;
    cur = i;
    cpu = n->cpu;
    rt_shadow = n->shadow;
    rt_shadow_top = n->shadow_top;
    host_coro_switch(n->coro);
}

/* another thread that can run now, round robin after the current one */
static int pick_other(uint64_t now)
{
    for (int k = 1; k < MAX_THREADS; k++) {
        int i = (cur + k) % MAX_THREADS;
        if (cond_met(&threads[i], now))
            return i;
    }
    return -1;
}

/* The earliest deadline of any thread. With other threads alive, look
 * again after 1 ms at the latest, since their conditions are checked by
 * polling; alone, sleep through to the deadline. */
static uint64_t next_deadline(uint64_t now)
{
    uint64_t d = nalive > 1 ? now + 1000 : now + 1000000;
    for (int i = 0; i < MAX_THREADS; i++) {
        const GThread *t = &threads[i];
        if (t->used && !t->done && t->waiting && t->deadline && t->deadline < d)
            d = t->deadline;
    }
    return d;
}

bool thread_wait(uint64_t deadline_us, bool (*ready)(void *ctx), void *ctx)
{
    GThread *me = &threads[cur];
    me->waiting = true;
    me->deadline = deadline_us;
    me->ready = ready;
    me->ctx = ctx;
    bool first = true;
    for (;;) {
        uint64_t now = host_time_us();
        /* a plain yield lets the others run once before going on */
        if (!first && cond_met(me, now))
            break;
        if (first && (ready || deadline_us) && cond_met(me, now))
            break;
        first = false;
        int n = pick_other(now);
        if (n >= 0) {
            switch_to(n);
            continue;
        }
        if (cond_met(me, host_time_us()))
            break;
        host_sleep_until_us(next_deadline(host_time_us()));
    }
    me->waiting = false;
    return !ready || ready(ctx);
}

void thread_yield(void)
{
    /* the game polls its message queue all the time; alone, there is
     * nobody to give way to */
    if (nalive > 1)
        thread_wait(0, NULL, NULL);
}

void rt_yield(void)
{
    rt_yield_pending = 0;
    if (nalive > 1)
        thread_yield();
}

static void thread_main(void *arg)
{
    GThread *t = arg;
    t->started = true;
    PUSH32(t->param);
    if (!guest_call(t->start))
        fatal("guest thread %u left through an exception (to 0x%08x)", t->id, cpu.last_ret);
    thread_exit(EAX);
}

_Noreturn void thread_exit(uint32_t code)
{
    GThread *t = &threads[cur];
    t->exit_code = code;
    t->done = true;
    nalive--;
    rt_log("guest thread %u ended with %u", t->id, code);
    if (cur == 0)
        fatal("the main thread called ExitThread");
    for (;;) {
        uint64_t now = host_time_us();
        int n = pick_other(now);
        if (n >= 0)
            switch_to(n);          /* never comes back: done threads are not picked */
        else
            host_sleep_until_us(next_deadline(now));
    }
}

int thread_create(uint32_t start, uint32_t param, uint32_t stack_size, bool suspended, uint32_t *id_out)
{
    int i = 1;
    while (i < MAX_THREADS && threads[i].used && !threads[i].done)
        i++;
    if (i == MAX_THREADS)
        fatal("more than %d guest threads", MAX_THREADS);
    GThread *t = &threads[i];
    /* a finished thread's slot is reused; its coroutine stays (it never
     * runs again) and its stack and TEB are taken over */
    uint32_t *shadow = t->shadow ? t->shadow : calloc(SHADOW_MAX, sizeof *shadow);
    uint32_t stack = stack_size ? (stack_size + 0xffffu) & ~0xffffu : 0x100000u;
    uint32_t lo = region_alloc(0, stack), teb = region_alloc(0, 0x2000);
    if (!shadow || !lo || !teb)
        fatal("out of memory for a guest thread");
    memset(t, 0, sizeof *t);
    t->used = true;
    t->shadow = shadow;
    t->id = next_id++;
    t->start = start;
    t->param = param;
    t->teb = teb;
    t->suspend = suspended ? 1 : 0;
    t->cpu = cpu;               /* segment bases and FPU control as the creator's */
    memset(t->cpu.r, 0, sizeof t->cpu.r);
    t->cpu.r[4].d = lo + stack - 16;    /* ESP */
    t->cpu.sbase[SEG_FS] = teb;
    t->coro = host_coro_new(thread_main, t, HOST_STACK);
    if (!t->coro)
        fatal("cannot create a coroutine for a guest thread");
    teb_init(teb, lo, lo + stack, t->id);
    nalive++;
    *id_out = t->id;
    rt_log("guest thread %u created at 0x%08x (param 0x%x)%s", t->id, start, param, suspended ? ", suspended" : "");
    return i;
}

int thread_by_id(uint32_t id)
{
    for (int i = 0; i < MAX_THREADS; i++)
        if (threads[i].used && threads[i].id == id)
            return i;
    return -1;
}

bool thread_done(int i, uint32_t *code)
{
    if (code)
        *code = threads[i].exit_code;
    return threads[i].done;
}

/* SuspendThread and ResumeThread: the previous suspend count */
int thread_suspend(int i, int delta)
{
    int old = threads[i].suspend;
    if (old + delta >= 0)
        threads[i].suspend = old + delta;
    if (i == cur && threads[i].suspend > 0)
        thread_wait(0, NULL, NULL);     /* a thread suspending itself stops here */
    return old;
}
