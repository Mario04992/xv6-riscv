#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

#define BIG 8192
#define SMALL 16
#define RECORDS 12
static char data[BIG];
static char readbuf[BIG];

static int
run(char *name, int size1, int ordinary)
{
  char *path = "append_test";
  int go[2], status, bad = 0;
  unlink(path);
  int fd = open(path, O_CREATE | O_TRUNC | O_WRONLY);
  if (fd < 0) return 1;
  if (ordinary) {
    memset(data, 'P', BIG);
    if (write(fd, data, BIG) != BIG) { close(fd); return 1; }
  }
  close(fd);
  if (pipe(go) < 0) return 1;
  for (int who = 0; who < 2; who++) {
    int pid = fork();
    if (pid < 0) exit(1);
    if (pid == 0) {
      close(go[1]);
      char token;
      if (read(go[0], &token, 1) != 1) exit(1);
      close(go[0]);
      int size = who ? size1 : BIG;
      int flags = O_WRONLY | ((ordinary && who) ? 0 : O_APPEND);
      int out = open(path, flags);
      if (out < 0) exit(1);
      memset(data, who ? 'B' : 'A', size);
      for (int k = 0; k < RECORDS; k++)
        if (write(out, data, size) != size) exit(1);
      close(out);
      exit(0);
    }
  }
  close(go[0]);
  if (write(go[1], "gg", 2) != 2) bad = 1;
  close(go[1]);
  for (int i = 0; i < 2; i++) {
    if (wait(&status) < 0 || status != 0) bad = 1;
  }
  fd = open(path, O_RDONLY);
  struct stat st = {0};
  int expected = RECORDS * (BIG + (ordinary ? 0 : size1)) + (ordinary ? BIG : 0);
  if (fd < 0) return 1;
  if (fstat(fd, &st) < 0 || st.size != expected) bad = 1;
  if (ordinary) {
    if (read(fd, readbuf, BIG) != BIG) bad = 1;
    for (int i = 0; i < BIG; i++)
      if (readbuf[i] != (i < RECORDS * SMALL ? 'B' : 'P')) bad = 1;
  }
  int counts[2] = {0, 0};
  char first;
  while (read(fd, &first, 1) == 1) {
    int who = first == 'A' ? 0 : first == 'B' ? 1 : -1;
    if (who < 0 || (ordinary && who)) { bad = 1; break; }
    int size = who ? size1 : BIG;
    if (read(fd, readbuf, size - 1) != size - 1) { bad = 1; break; }
    for (int k = 0; k < size - 1; k++)
      if (readbuf[k] != first) bad = 1;
    counts[who]++;
  }
  if (counts[0] != RECORDS || counts[1] != (ordinary ? 0 : RECORDS)) bad = 1;
  close(fd);
  unlink(path);
  printf("%s: %s (bytes=%d, A=%d, B=%d)\n", name,
         bad ? "FAIL" : "PASS", (int)st.size, counts[0], counts[1]);
  return bad;
}

int
main(void)
{
  int bad = 0;
  bad |= run("large + large", BIG, 0);
  bad |= run("large + small", SMALL, 0);
  bad |= run("large + ordinary writer", SMALL, 1);
  printf("appendtest: %s\n", bad ? "FAILED" : "ALL TESTS PASSED");
  exit(bad);
}
