// Additional allocation-error and replacement checks beyond the provided fstest.
#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"
static char buf[1024];
static void ck(int ok) { if (!ok) { printf("renamecheck: FAIL\n"); exit(1); } }
static uint ino(char *p) { struct stat s; return stat(p, &s)<0 ? 0 : s.ino; }
static void mk(char *p) { int f=open(p,O_CREATE|O_WRONLY); ck(f>=0);close(f); }
int main(void) {
  ck(mkdir("rc_dir")==0);
  mk("rc_src");
  uint src=ino("rc_src");
  // Fill one directory block: two dot entries and 62 links.
  for(int i=0;i<62;i++) {
    char name[]="rc_dir/f00";
    name[8]='0'+i/10;name[9]='0'+i%10;
    ck(link("rc_src",name)==0);
  }
  // Consume remaining blocks without exceeding the per-file maximum.
  int filled=0;
  for(int i=0;i<12;i++) {
    char name[]="rc_fill0";name[7]='a'+i;
    int f=open(name,O_CREATE|O_WRONLY);ck(f>=0);filled++;
    int n=0;
    while(write(f,buf,sizeof(buf))==sizeof(buf)) n++;
    close(f);
    if(n==0)break;
  }
  ck(rename("rc_src","rc_dir/new")==-1);
  ck(ino("rc_src")==src && ino("rc_dir/new")==0);
  ck(rename("rc_src","rc_new")==0); // in-place name edit, no free block needed
  ck(ino("rc_new")==src);
  for(int i=0;i<filled;i++) {char name[]="rc_fill0";name[7]='a'+i;ck(unlink(name)==0);}
  ck(rename("rc_new","rc_dir/new")==0);
  for(int i=0;i<62;i++) {
    char name[]="rc_dir/f00";name[8]='0'+i/10;name[9]='0'+i%10;ck(unlink(name)==0);
  }
  ck(unlink("rc_dir/new")==0);ck(unlink("rc_dir")==0);
  printf("renamecheck: full-disk failure preserves names; same-directory rename needs no space: PASS\n");
  exit(0);
}
