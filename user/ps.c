#include "kernel/param.h"
#include "kernel/types.h"
#include "kernel/pstat.h"
#include "user/user.h"

int
main(void)
{
  // NPROC expanded records no longer fit safely on the one-page user stack.
  static struct pstat uproc[NPROC];
  static char *states[] = {
    [UNUSED] = "unused", [USED] = "used", [SLEEPING] = "sleeping",
    [RUNNABLE] = "runnable", [RUNNING] = "running", [ZOMBIE] = "zombie"
  };
  int count = getprocs(uproc);
  if (count < 0) {
    fprintf(2, "ps: getprocs failed\n");
    exit(1);
  }
  uint now = uptime();
  printf("pid\tstate\tsize\tage\tpriority\tcputime\tppid\tname\n");
  for (int i = 0; i < count; i++) {
    struct pstat *p = &uproc[i];
    char *state = (p->state >= UNUSED && p->state <= ZOMBIE)
                    ? states[p->state] : "unknown";
    printf("%d\t%s\t%lu\t", p->pid, state, p->size);
    if (p->state == RUNNABLE)
      printf("%d\t", (uint)(now - p->readytime));
    else
      printf("-\t");
    printf("%d\t%d\t%d\t%s\n", p->priority, p->cputime, p->ppid, p->name);
  }
  exit(0);
}
