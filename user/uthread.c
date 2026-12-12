#include "kernel/types.h"
#include "user/user.h"

#define NTHREAD 8
#define STACKSIZE 8192

struct context {
  uint64 ra;
  uint64 sp;
  uint64 s[12];
};

enum state { UNUSED, RUNNABLE, RUNNING, EXITED };

struct thread {
  struct context context;
  void (*fn)(void *);
  void *arg;
  enum state state;
};

static struct thread threads[NTHREAD];
static char stacks[NTHREAD][STACKSIZE] __attribute__((aligned(16)));
static int current;

extern void thread_switch(struct context *, struct context *);

static void
thread_start(void)
{
  void (*fn)(void *) = threads[current].fn;
  fn(threads[current].arg);
  thread_exit();
}

void
thread_init(void)
{
  memset(threads, 0, sizeof(threads));
  current = 0;
  threads[0].state = RUNNING;
}

int
thread_create(void (*fn)(void *), void *arg)
{
  for (int i = 1; i < NTHREAD; i++) {
    if (threads[i].state != UNUSED)
      continue;
    threads[i].fn = fn;
    threads[i].arg = arg;
    threads[i].context.ra = (uint64)thread_start;
    threads[i].context.sp = (uint64)(stacks[i] + STACKSIZE);
    threads[i].state = RUNNABLE;
    return i;
  }
  return -1;
}

void
thread_yield(void)
{
  int old = current;
  int next = -1;

  for (int i = 1; i <= NTHREAD; i++) {
    int id = (old + i) % NTHREAD;
    if (threads[id].state == RUNNABLE) {
      next = id;
      break;
    }
  }
  if (next < 0)
    return;
  threads[old].state = RUNNABLE;
  threads[next].state = RUNNING;
  current = next;
  thread_switch(&threads[old].context, &threads[next].context);
  current = old;
  threads[old].state = RUNNING;
}

void
thread_exit(void)
{
  int old = current;
  int next = -1;

  threads[old].state = EXITED;
  for (int i = 1; i <= NTHREAD; i++) {
    int id = (old + i) % NTHREAD;
    if (threads[id].state == RUNNABLE) {
      next = id;
      break;
    }
  }
  if (next < 0)
    exit(0);
  threads[next].state = RUNNING;
  current = next;
  thread_switch(&threads[old].context, &threads[next].context);
  for (;;)
    thread_yield();
}

int
thread_join(int tid)
{
  if (tid < 0 || tid >= NTHREAD || tid == current ||
      threads[tid].state == UNUSED)
    return -1;
  while (threads[tid].state != EXITED)
    thread_yield();
  threads[tid].state = UNUSED;
  return 0;
}

int
thread_self(void)
{
  return current;
}

void
mutex_lock(struct mutex *m)
{
  while (__sync_lock_test_and_set(&m->locked, 1) != 0)
    thread_yield();
}

void
mutex_unlock(struct mutex *m)
{
  __sync_lock_release(&m->locked);
}
