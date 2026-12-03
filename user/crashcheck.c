// Run 'prepare', interrupt 'run', then reboot the SAME fs.img and run 'check'.
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"
static void ck(int ok) {if(!ok){printf("crashcheck: FAIL\n");exit(1);}}
static int record(char *p, int value) {
  int fd=open(p,O_CREATE|O_TRUNC|O_WRONLY);ck(fd>=0);
  ck(write(fd,&value,sizeof(value))==sizeof(value));close(fd);return value;
}
int main(int argc,char **argv) {
  ck(argc==2);
  struct stat a,b,pa,pb,sub,meta;
  if(strcmp(argv[1],"prepare")==0) {
    ck(mkdir("cc_a")==0 && mkdir("cc_b")==0);
    ck(mkdir("cc_a/sub")==0);
    ck(stat("cc_a/sub",&sub)==0);
    record("cc_ino",sub.ino);record("cc_a/sub/data",12345);
    sync();printf("crashcheck: PREPARED\n");exit(0);
  }
  int ha=stat("cc_a/sub",&a)==0;
  int hb=stat("cc_b/sub",&b)==0;
  ck(ha+hb==1);
  if(strcmp(argv[1],"run")==0) {
    printf("crashcheck: READY\n");
    for(;;) {
      ck(rename(ha?"cc_a/sub":"cc_b/sub",ha?"cc_b/sub":"cc_a/sub")==0);
      ha=!ha;
    }
  }
  ck(strcmp(argv[1],"check")==0);
  int expect, fd=open("cc_ino",O_RDONLY);ck(fd>=0);
  ck(read(fd,&expect,sizeof(expect))==sizeof(expect));close(fd);
  ck((ha?a.ino:b.ino)==expect);
  ck(stat("cc_a",&pa)==0 && stat("cc_b",&pb)==0);
  ck(pa.nlink==1+ha && pb.nlink==1+hb);
  ck(stat(ha?"cc_a/sub/..":"cc_b/sub/..",&meta)==0);
  ck(meta.ino==(ha?pa.ino:pb.ino));
  fd=open(ha?"cc_a/sub/data":"cc_b/sub/data",O_RDONLY);ck(fd>=0);
  ck(read(fd,&expect,sizeof(expect))==sizeof(expect) && expect==12345);close(fd);
  printf("crashcheck: PASS (one name, same inode, data, .., parent links)\n");
  exit(0);
}
