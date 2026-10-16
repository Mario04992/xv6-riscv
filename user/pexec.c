#include "kernel/types.h"
#include "kernel/param.h"
#include "user/user.h"

// Adapted from the supplied pexec: validate input and propagate failures.
int
main(int argc, char **argv)
{
  if (argc < 3) {
    fprintf(2, "Usage: pexec <priority 0..49> <command> [args...]\n");
    exit(1);
  }
  int priority = 0;
  if (!argv[1][0])
    exit(1);
  for (char *s = argv[1]; *s; s++) {
    if (*s < '0' || *s > '9' || (priority = priority * 10 + *s - '0') > MAXPRIORITY) {
      fprintf(2, "pexec: priority must be 0..49\n");
      exit(1);
    }
  }
  if (setpriority(priority) < 0)
    exit(1);
  int pid = fork();
  if (pid < 0) {
    fprintf(2, "pexec: fork failed\n");
    exit(1);
  }
  if (pid == 0) {
    exec(argv[2], argv + 2);
    fprintf(2, "pexec: exec %s failed\n", argv[2]);
    exit(1);
  }
  int status;
  if (wait(&status) < 0)
    exit(1);
  exit(status);
}
