#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/pstat.h"
#include "user/user.h"

#define JOBS 3
static struct pstat rows[NPROC];
struct result {
  int job;
  int priority;
  uint response;
  uint turnaround;
  uint cpu;
};

static void
check(int ok, char *what)
{
  if (!ok) {
    fprintf(2, "schedtest: failed %s\n", what);
    exit(1);
  }
}

static uint
cpuused(void)
{
  int count = getprocs(rows);
  for (int i = 0; i < count; i++)
    if (rows[i].pid == getpid())
      return rows[i].cputime;
  check(0, "CPU snapshot");
  return 0;
}

int
main(int argc, char **argv)
{
  if (argc != 2 || (strcmp(argv[1], "order") && strcmp(argv[1], "aging") &&
                    strcmp(argv[1], "interactive") && strcmp(argv[1], "equal"))) {
    fprintf(2, "Usage: schedtest order|aging|interactive|equal\n");
    exit(1);
  }
  int original = getpriority();
  int priorities[JOBS] = {0, 10, 20};
  int budgets[JOBS] = {3, 3, 3};
  int jobs = JOBS;
  if (strcmp(argv[1], "aging") == 0) {
    jobs = 2;
    priorities[0] = 0; priorities[1] = 10;
    budgets[0] = 3; budgets[1] = 65;
  } else if (strcmp(argv[1], "interactive") == 0) {
    jobs = 2;
    priorities[0] = original; priorities[1] = 20;
    budgets[0] = 1; budgets[1] = 30;
  } else if (strcmp(argv[1], "equal") == 0) {
    priorities[0] = priorities[1] = priorities[2] = 10;
  }
  printf("policy=%s aging=%d workload=%s\n",
         SCHED_POLICY == SCHED_RR ? "RR" : "PRIORITY", SCHED_AGING, argv[1]);
  // Parent gets setup priority, ensuring it can release all gates before any
  // lower-priority worker runs. Each worker acknowledges setup before release.
  check(setpriority(49) == 0, "setup priority");
  int ready[2], results[2], gates[JOBS][2];
  check(pipe(ready) == 0 && pipe(results) == 0, "pipes");
  for (int i = 0; i < jobs; i++)
    check(pipe(gates[i]) == 0, "gate pipe");
  for (int i = 0; i < jobs; i++) {
    int pid = fork();
    check(pid >= 0, "fork");
    if (pid == 0) {
      close(ready[0]); close(results[0]);
      for (int j = 0; j < jobs; j++) {
        close(gates[j][1]);
        if (j != i)
          close(gates[j][0]);
      }
      check(setpriority(priorities[i]) == 0, "worker priority");
      char token = 'r';
      check(write(ready[1], &token, 1) == 1, "ready");
      close(ready[1]);
      uint released;
      check(read(gates[i][0], &released, sizeof(released)) == sizeof(released), "release");
      close(gates[i][0]);
      struct result r;
      r.job = i;
      r.priority = getpriority();
      r.response = (uint)uptime() - released;
      uint initial = cpuused();
      // No sleeping: fixed sampled CPU budget, independent of waiting time.
      // getprocs overhead is part of the same CPU workload in every policy.
      volatile uint value = 1;
      uint used;
      do {
        for (int k = 0; k < 50000; k++)
          value = value * 1664525U + 1013904223U;
        used = cpuused() - initial;
      } while (used < (uint)budgets[i]);
      r.cpu = used;
      r.turnaround = (uint)uptime() - released;
      check(write(results[1], &r, sizeof(r)) == sizeof(r), "result");
      close(results[1]);
      exit(0);
    }
  }
  close(ready[1]); close(results[1]);
  for (int i = 0; i < jobs; i++)
    close(gates[i][0]);
  for (int i = 0; i < jobs; i++) {
    char token;
    check(read(ready[0], &token, 1) == 1, "ready read");
  }
  close(ready[0]);
  uint start = uptime();
  for (int i = 0; i < jobs; i++) {
    check(write(gates[i][1], &start, sizeof(start)) == sizeof(start), "release write");
    close(gates[i][1]);
  }
  struct result r[JOBS];
  // Read binary results first; printing during the workload would perturb it.
  for (int i = 0; i < jobs; i++)
    check(read(results[0], &r[i], sizeof(r[i])) == sizeof(r[i]), "result read");
  close(results[0]);
  for (int i = 0; i < jobs; i++) {
    int status;
    check(wait(&status) > 0 && status == 0, "worker exit");
  }
  check(setpriority(original) == 0, "restore priority");
  uint response = 0, turnaround = 0;
  printf("completion_order job priority response turnaround cpu (ticks)\n");
  for (int i = 0; i < jobs; i++) {
    printf("%d %d %d %d %d %d\n", i+1, r[i].job, r[i].priority,
           r[i].response, r[i].turnaround, r[i].cpu);
    response += r[i].response;
    turnaround += r[i].turnaround;
  }
  printf("average response=%d.%d turnaround=%d.%d ticks\n",
         response / jobs, (response * 10 / jobs) % 10,
         turnaround / jobs, (turnaround * 10 / jobs) % 10);
  printf("schedtest: DONE\n");
  exit(0);
}
