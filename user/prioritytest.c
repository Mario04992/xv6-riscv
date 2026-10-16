#include "kernel/types.h"
#include "kernel/param.h"
#include "kernel/pstat.h"
#include "user/user.h"

static struct pstat rows[NPROC];

static void
check(int ok, char *message)
{
  if (!ok) {
    fprintf(2, "prioritytest: FAIL %s\n", message);
    exit(1);
  }
}

int
main(int argc, char **argv)
{
  if (argc == 2 && strcmp(argv[1], "exec") == 0) {
    check(getpriority() == 17, "exec preserves priority");
    printf("PASS fork inheritance and exec preservation (17)\n");
    exit(0);
  }
  int original = getpriority();
  check(setpriority(0) == 0 && getpriority() == 0, "lower boundary");
  check(setpriority(49) == 0 && getpriority() == 49, "upper boundary");
  check(setpriority(-1) == -1 && getpriority() == 49, "reject -1");
  check(setpriority(50) == -1 && getpriority() == 49, "reject 50");
  check(setpriority(2147483647) == -1 && getpriority() == 49, "reject INT_MAX");
  printf("PASS range 0..49 and invalid values leave priority unchanged\n");
  check(getprocs(0) == -1, "null buffer");
  check(getprocs((struct pstat *)~(uint64)0) == -1, "invalid address");
  check(getprocs((struct pstat *)(sbrk(0) - 1)) == -1, "short buffer");
  printf("PASS invalid getprocs buffers\n");
  check(setpriority(17) == 0, "set 17");
  int pid = fork();
  check(pid >= 0, "fork");
  if (pid == 0) {
    check(getpriority() == 17, "inheritance");
    char *args[] = {"prioritytest", "exec", 0};
    exec(args[0], args);
    check(0, "exec");
  }
  int status;
  check(wait(&status) == pid && status == 0, "child exit");
  check(getpriority() == 17, "parent unchanged");
  int count = getprocs(rows);
  check(count > 0 && count <= NPROC, "process count");
  int found = 0;
  for (int i = 0; i < count; i++) {
    if (rows[i].pid == getpid()) {
      check(rows[i].priority == 17 && rows[i].state == RUNNING, "self record");
      check(rows[i].ppid > 0 && rows[i].size > 0, "parent and size");
      found = 1;
    }
    if (rows[i].pid == 1)
      check(rows[i].priority == 0 && rows[i].ppid == 0, "init starts at zero");
  }
  check(found, "self included");
  printf("PASS getprocs self record, parent PID, and init priority\n");

  // A child blocks on a pipe, then changes only its own priority and exits.
  int gate[2], ready[2];
  check(pipe(gate) == 0 && pipe(ready) == 0, "pipes");
  pid = fork();
  check(pid >= 0, "second fork");
  if (pid == 0) {
    close(gate[1]); close(ready[0]);
    char token = 'r';
    check(setpriority(5) == 0, "child changes priority");
    check(write(ready[1], &token, 1) == 1, "ready");
    check(read(gate[0], &token, 1) == 1, "gate");
    exit(7);
  }
  close(gate[0]); close(ready[1]);
  char token;
  check(read(ready[0], &token, 1) == 1, "child ready");
  pause(2);
  count = getprocs(rows);
  found = 0;
  for (int i = 0; i < count; i++)
    if (rows[i].pid == pid) {
      check(rows[i].state == SLEEPING && rows[i].priority == 5,
            "sleeping child's independent priority");
      check(rows[i].ppid == getpid(), "child parent PID");
      found = 1;
    }
  check(found && getpriority() == 17, "parent priority isolation");
  check(write(gate[1], &token, 1) == 1, "wake child");
  struct rusage usage;
  check(wait2(&status, &usage) == pid && status == 7, "wait2 regression");
  close(gate[1]); close(ready[0]);
  check(setpriority(original) == 0, "restore");
  printf("PASS sleeping snapshot, independent priorities, and wait2 status\n");
  printf("prioritytest: ALL PASS\n");
  exit(0);
}
