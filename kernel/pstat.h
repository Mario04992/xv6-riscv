#ifndef XV6_PSTAT_H
#define XV6_PSTAT_H

// Shared with user programs: do not include the kernel-only proc.h there.
enum procstate { UNUSED, USED, SLEEPING, RUNNABLE, RUNNING, ZOMBIE };

struct rusage {
  uint cputime;
};

struct pstat {
  int pid;
  enum procstate state;
  uint64 size;
  int ppid;
  char name[16];               // This process's command name.
  int priority;
  uint readytime;
  uint cputime;
};

#endif
