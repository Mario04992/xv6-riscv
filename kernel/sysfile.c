//
// File-system system calls.
// Mostly argument checking, since we don't trust
// user code, and calls into file.c and fs.c.
//

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "stat.h"
#include "spinlock.h"
#include "proc.h"
#include "fs.h"
#include "sleeplock.h"
#include "file.h"
#include "fcntl.h"

// Fetch the nth word-sized system call argument as a file descriptor
// and return both the descriptor and the corresponding struct file.
static int
argfd(int n, int *pfd, struct file **pf)
{
  int fd;
  struct file *f;

  argint(n, &fd);
  if (fd < 0 || fd >= NOFILE || (f = myproc()->ofile[fd]) == 0)
    return -1;
  if (pfd)
    *pfd = fd;
  if (pf)
    *pf = f;
  return 0;
}

// Allocate a file descriptor for the given file.
// Takes over file reference from caller on success.
static int
fdalloc(struct file *f)
{
  int fd;
  struct proc *p = myproc();

  for (fd = 0; fd < NOFILE; fd++) {
    if (p->ofile[fd] == 0) {
      p->ofile[fd] = f;
      return fd;
    }
  }
  return -1;
}

uint64
sys_dup(void)
{
  struct file *f;
  int fd;

  if (argfd(0, 0, &f) < 0)
    return -1;
  if ((fd = fdalloc(f)) < 0)
    return -1;
  filedup(f);
  return fd;
}

uint64
sys_read(void)
{
  struct file *f;
  int n;
  uint64 p;

  argaddr(1, &p);
  argint(2, &n);
  if (argfd(0, 0, &f) < 0)
    return -1;
  return fileread(f, p, n);
}

uint64
sys_write(void)
{
  struct file *f;
  int n;
  uint64 p;

  argaddr(1, &p);
  argint(2, &n);
  if (argfd(0, 0, &f) < 0)
    return -1;

  return filewrite(f, p, n);
}

uint64
sys_close(void)
{
  int fd;
  struct file *f;

  if (argfd(0, &fd, &f) < 0)
    return -1;
  myproc()->ofile[fd] = 0;
  fileclose(f);
  return 0;
}

uint64
sys_fstat(void)
{
  struct file *f;
  uint64 st; // user pointer to struct stat

  argaddr(1, &st);
  if (argfd(0, 0, &f) < 0)
    return -1;
  return filestat(f, st);
}

// Create the path new as a link to the same inode as old.
static uint64
do_link(void)
{
  char name[DIRSIZ], new[MAXPATH], old[MAXPATH];
  struct inode *dp, *ip;

  if (argstr(0, old, MAXPATH) < 0 || argstr(1, new, MAXPATH) < 0)
    return -1;

  begin_op();
  if ((ip = namei(old)) == 0) {
    end_op();
    return -1;
  }

  ilock(ip);
  if (ip->type == T_DIR) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  if (ip->nlink >= NLINK_MAX) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  ip->nlink++;
  iupdate(ip);
  iunlock(ip);

  if ((dp = nameiparent(new, name)) == 0)
    goto bad;
  ilock(dp);
  // dp may have been unlinked while we resolved it; linking into an
  // orphaned directory leaks ip (itrunc discards the record without
  // dropping ip->nlink).  create() has the same guard.
  if (dp->nlink == 0) {
    iunlockput(dp);
    goto bad;
  }
  if (dp->dev != ip->dev || dirlink(dp, name, ip->inum) < 0) {
    iunlockput(dp);
    goto bad;
  }
  iunlockput(dp);
  iput(ip);

  end_op();

  return 0;

bad:
  ilock(ip);
  ip->nlink--;
  iupdate(ip);
  iunlockput(ip);
  end_op();
  return -1;
}

// Is the directory dp empty except for "." and ".." ?
static int
isdirempty(struct inode *dp)
{
  int off;
  struct dirent de;

  for (off = 2 * sizeof(de); off < dp->size; off += sizeof(de)) {
    if (readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      panic("isdirempty: readi");
    if (de.inum != 0)
      return 0;
  }
  return 1;
}

static uint64
do_unlink(void)
{
  struct inode *ip, *dp;
  struct dirent de;
  char name[DIRSIZ], path[MAXPATH];
  uint off;

  if (argstr(0, path, MAXPATH) < 0)
    return -1;

  begin_op();
  if ((dp = nameiparent(path, name)) == 0) {
    end_op();
    return -1;
  }

  ilock(dp);

  // Cannot unlink "." or "..".
  if (namecmp(name, ".") == 0 || namecmp(name, "..") == 0)
    goto bad;

  if ((ip = dirlookup(dp, name, &off)) == 0)
    goto bad;
  ilock(ip);

  if (ip->nlink < 1)
    panic("unlink: nlink < 1");
  if (ip->type == T_DIR && !isdirempty(ip)) {
    iunlockput(ip);
    goto bad;
  }

  memset(&de, 0, sizeof(de));
  if (writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
    panic("unlink: writei");
  if (ip->type == T_DIR) {
    dp->nlink--;
    iupdate(dp);
  }
  iunlockput(dp);

  ip->nlink--;
  iupdate(ip);
  iunlockput(ip);

  end_op();

  return 0;

bad:
  iunlockput(dp);
  end_op();
  return -1;
}

static struct inode *
create(char *path, short type, short major, short minor)
{
  struct inode *ip, *dp;
  char name[DIRSIZ];

  if ((dp = nameiparent(path, name)) == 0)
    return 0;

  ilock(dp);

  if (dp->nlink == 0) {
    iunlockput(dp);
    return 0;
  }

  // a new directory's ".." would push dp->nlink past its maximum
  if (type == T_DIR && dp->nlink >= NLINK_MAX) {
    iunlockput(dp);
    return 0;
  }

  if ((ip = dirlookup(dp, name, 0)) != 0) {
    iunlockput(dp);
    ilock(ip);
    if (type == T_FILE && (ip->type == T_FILE || ip->type == T_DEVICE))
      return ip;
    iunlockput(ip);
    return 0;
  }

  if ((ip = ialloc(dp->dev, type)) == 0) {
    iunlockput(dp);
    return 0;
  }

  ilock(ip);
  ip->major = major;
  ip->minor = minor;
  ip->nlink = 1;
  iupdate(ip);

  if (type == T_DIR) { // Create . and .. entries.
    // No ip->nlink++ for ".": avoid cyclic ref count.
    if (dirlink(ip, ".", ip->inum) < 0 || dirlink(ip, "..", dp->inum) < 0)
      goto fail;
  }

  if (dirlink(dp, name, ip->inum) < 0)
    goto fail;

  if (type == T_DIR) {
    // now that success is guaranteed:
    dp->nlink++; // for ".."
    iupdate(dp);
  }

  iunlockput(dp);

  return ip;

fail:
  // something went wrong. de-allocate ip.
  ip->nlink = 0;
  iupdate(ip);
  iunlockput(ip);
  iunlockput(dp);
  return 0;
}

static uint64
do_open(void)
{
  char path[MAXPATH];
  int fd, omode;
  struct file *f;
  struct inode *ip;
  int n;

  argint(1, &omode);
  if ((n = argstr(0, path, MAXPATH)) < 0)
    return -1;

  begin_op();

  if (omode & O_CREATE) {
    ip = create(path, T_FILE, 0, 0);
    if (ip == 0) {
      end_op();
      return -1;
    }
  } else {
    if ((ip = namei(path)) == 0) {
      end_op();
      return -1;
    }
    ilock(ip);
    if (ip->type == T_DIR && omode != O_RDONLY) {
      iunlockput(ip);
      end_op();
      return -1;
    }
  }

  if (ip->type == T_DEVICE && (ip->major < 0 || ip->major >= NDEV)) {
    iunlockput(ip);
    end_op();
    return -1;
  }

  if ((f = filealloc()) == 0 || (fd = fdalloc(f)) < 0) {
    if (f)
      fileclose(f);
    iunlockput(ip);
    end_op();
    return -1;
  }

  if (ip->type == T_DEVICE) {
    f->type = FD_DEVICE;
    f->major = ip->major;
  } else {
    f->type = FD_INODE;
    f->off = 0;
  }
  f->ip = ip;
  f->append = (omode & O_APPEND) != 0;
  f->readable = !(omode & O_WRONLY);
  f->writable = (omode & O_WRONLY) || (omode & O_RDWR);

  if ((omode & O_TRUNC) && ip->type == T_FILE) {
    itrunc(ip);
  }

  iunlock(ip);
  end_op();

  return fd;
}

static uint64
do_mkdir(void)
{
  char path[MAXPATH];
  struct inode *ip;

  begin_op();
  if (argstr(0, path, MAXPATH) < 0 || (ip = create(path, T_DIR, 0, 0)) == 0) {
    end_op();
    return -1;
  }
  iunlockput(ip);
  end_op();
  return 0;
}

static uint64
do_mknod(void)
{
  struct inode *ip;
  char path[MAXPATH];
  int major, minor;

  begin_op();
  argint(1, &major);
  argint(2, &minor);
  if ((argstr(0, path, MAXPATH)) < 0 ||
      (ip = create(path, T_DEVICE, major, minor)) == 0) {
    end_op();
    return -1;
  }
  iunlockput(ip);
  end_op();
  return 0;
}

uint64
sys_chdir(void)
{
  char path[MAXPATH];
  struct inode *ip;
  struct proc *p = myproc();

  begin_op();
  if (argstr(0, path, MAXPATH) < 0 || (ip = namei(path)) == 0) {
    end_op();
    return -1;
  }
  ilock(ip);
  if (ip->type != T_DIR) {
    iunlockput(ip);
    end_op();
    return -1;
  }
  iunlock(ip);
  iput(p->cwd);
  end_op();
  p->cwd = ip;
  return 0;
}

uint64
sys_exec(void)
{
  char path[MAXPATH], *argv[MAXARG];
  int i;
  uint64 uargv, uarg;

  argaddr(1, &uargv);
  if (argstr(0, path, MAXPATH) < 0) {
    return -1;
  }
  memset(argv, 0, sizeof(argv));
  for (i = 0;; i++) {
    if (i >= NELEM(argv)) {
      goto bad;
    }
    if (fetchaddr(uargv + sizeof(uint64) * i, (uint64 *)&uarg) < 0) {
      goto bad;
    }
    if (uarg == 0) {
      argv[i] = 0;
      break;
    }
    argv[i] = kalloc();
    if (argv[i] == 0)
      goto bad;
    if (fetchstr(uarg, argv[i], PGSIZE) < 0)
      goto bad;
  }

  int ret = kexec(path, argv);

  for (i = 0; i < NELEM(argv) && argv[i] != 0; i++)
    kfree(argv[i]);

  return ret;

bad:
  for (i = 0; i < NELEM(argv) && argv[i] != 0; i++)
    kfree(argv[i]);
  return -1;
}

uint64
sys_pipe(void)
{
  uint64 fdarray; // user pointer to array of two integers
  struct file *rf, *wf;
  int fd0, fd1;
  struct proc *p = myproc();

  argaddr(0, &fdarray);
  if (pipealloc(&rf, &wf) < 0)
    return -1;
  fd0 = -1;
  if ((fd0 = fdalloc(rf)) < 0 || (fd1 = fdalloc(wf)) < 0) {
    if (fd0 >= 0)
      p->ofile[fd0] = 0;
    fileclose(rf);
    fileclose(wf);
    return -1;
  }
  if (copyout(p->pagetable, p->sz, fdarray, (char *)&fd0, sizeof(fd0)) < 0 ||
      copyout(p->pagetable, p->sz, fdarray + sizeof(fd0), (char *)&fd1,
              sizeof(fd1)) < 0) {
    p->ofile[fd0] = 0;
    p->ofile[fd1] = 0;
    fileclose(rf);
    fileclose(wf);
    return -1;
  }
  return 0;
}

// Enter before reserving log space; a waiting mutator owns no transaction.
uint64
sys_open(void)
{
  fs_mutation_lock();
  uint64 result = do_open();
  fs_mutation_unlock();
  return result;
}

// Enter before reserving log space; a waiting mutator owns no transaction.
uint64
sys_link(void)
{
  fs_mutation_lock();
  uint64 result = do_link();
  fs_mutation_unlock();
  return result;
}

// Enter before reserving log space; a waiting mutator owns no transaction.
uint64
sys_unlink(void)
{
  fs_mutation_lock();
  uint64 result = do_unlink();
  fs_mutation_unlock();
  return result;
}

// Enter before reserving log space; a waiting mutator owns no transaction.
uint64
sys_mkdir(void)
{
  fs_mutation_lock();
  uint64 result = do_mkdir();
  fs_mutation_unlock();
  return result;
}

// Enter before reserving log space; a waiting mutator owns no transaction.
uint64
sys_mknod(void)
{
  fs_mutation_lock();
  uint64 result = do_mknod();
  fs_mutation_unlock();
  return result;
}

// Walk upward with exactly one inode lock at a time. mutation_gate keeps
// all '..' links and directory membership stable throughout validation.
static int
below(struct inode *node, struct inode *ancestor)
{
  struct inode *p = idup(node);
  for (;;) {
    if (p == ancestor) {
      iput(p);
      return 1;
    }
    ilock(p);
    if (p->type != T_DIR || p->nlink == 0) {
      iunlockput(p);
      return -1;
    }
    struct inode *up = dirlookup(p, "..", 0);
    iunlock(p);
    if (up == 0) {
      iput(p);
      return -1;
    }
    if (up == p) {
      iput(up);
      iput(p);
      return 0;
    }
    iput(p);
    p = up;
  }
}

// Names, membership, and types cannot change under mutation_gate. Resolve
// and validate before taking multiple locks; never perform a path walk while
// holding them. Parents precede children. The two parents are ordered by
// ancestry (ancestor first), or inode number when unrelated.
uint64
sys_rename(void)
{
  char old[MAXPATH], new[MAXPATH], oname[DIRSIZ], nname[DIRSIZ];
  struct inode *op = 0, *np = 0, *ip = 0, *tp = 0, *first, *second;
  uint oo = 0, no = 0;
  int result = -1, isdir, targetdir = 0, parents_locked = 0;
  int children_locked = 0, np_below_op;
  struct dirent de;

  if (argstr(0, old, MAXPATH) < 0 || argstr(1, new, MAXPATH) < 0)
    return -1;
  fs_mutation_lock();
  begin_op();
  op = nameiparent(old, oname);
  np = nameiparent(new, nname);
  if (!op || !np || op->dev != np->dev ||
      namecmp(oname, ".") == 0 || namecmp(oname, "..") == 0 ||
      namecmp(nname, ".") == 0 || namecmp(nname, "..") == 0)
    goto out;

  ilock(op);
  if (op->nlink != 0)
    ip = dirlookup(op, oname, &oo);
  iunlock(op);
  if (!ip)
    goto out;
  ilock(np);
  int linked = np->nlink != 0;
  if (linked)
    tp = dirlookup(np, nname, &no);
  iunlock(np);
  if (!linked)
    goto out;
  if (ip == tp) {
    result = 0;
    goto out;
  }
  ilock(ip);
  isdir = ip->type == T_DIR;
  iunlock(ip);
  if (tp) {
    ilock(tp);
    targetdir = tp->type == T_DIR;
    int empty = !targetdir || isdirempty(tp);
    iunlock(tp);
    if (isdir != targetdir || !empty)
      goto out;
  }
  // Also rules out ip == np, and ancestor-target cases before re-locking
  // an inode already held as a parent.
  if (isdir && below(np, ip) != 0)
    goto out;
  if (tp == op || tp == np || ip == op || ip == np)
    goto out;
  if (isdir && op != np && !targetdir) {
    ilock(np);
    int full = np->nlink >= NLINK_MAX;
    iunlock(np);
    if (full)
      goto out;
  }
  np_below_op = below(np, op);
  int op_below_np = below(op, np);
  if (np_below_op < 0 || op_below_np < 0)
    goto out;
  first = op;
  second = np;
  if (op != np && (op_below_np || (!np_below_op && np->inum < op->inum))) {
    first = np;
    second = op;
  }
  ilock(first);
  if (second != first)
    ilock(second);
  parents_locked = 1;
  ilock(ip);
  if (tp)
    ilock(tp);
  children_locked = 1;

  // Within one directory, an unused name can reuse the original slot.
  // No allocation is needed even if the disk/directory is otherwise full.
  if (op == np && !tp) {
    memset(&de, 0, sizeof(de));
    de.inum = ip->inum;
    strncpy(de.name, nname, DIRSIZ);
    if (writei(op, 0, (uint64)&de, oo, sizeof(de)) != sizeof(de))
      panic("rename same directory");
    result = 0;
    goto out;
  }

  // Only insertion may need allocation. Do it first. A failed dirlink
  // leaves no visible entry; bmap rolls back a new unused indirect block.
  if (!tp) {
    if (dirlink(np, nname, ip->inum) < 0)
      goto out;
  } else {
    memset(&de, 0, sizeof(de));
    de.inum = ip->inum;
    strncpy(de.name, nname, DIRSIZ);
    // Existing directory slots require no allocation and use kernel memory.
    if (writei(np, 0, (uint64)&de, no, sizeof(de)) != sizeof(de))
      panic("rename target");
  }
  memset(&de, 0, sizeof(de));
  if (writei(op, 0, (uint64)&de, oo, sizeof(de)) != sizeof(de))
    panic("rename source");
  if (isdir && op != np) {
    de.inum = np->inum;
    strncpy(de.name, "..", DIRSIZ);
    if (writei(ip, 0, (uint64)&de, sizeof(de), sizeof(de)) != sizeof(de))
      panic("rename dotdot");
    op->nlink--;
    iupdate(op);
  }
  // Apply the net delta once, including replacement, to avoid even a
  // transient short overflow when the new parent is at NLINK_MAX.
  if (isdir && (op != np || targetdir)) {
    np->nlink += (op != np) - targetdir;
    iupdate(np);
  }
  if (tp) {
    tp->nlink--;
    iupdate(tp);
  }
  result = 0;
out:
  if (children_locked) {
    if (tp)
      iunlock(tp);
    iunlock(ip);
  }
  if (parents_locked) {
    if (second != first)
      iunlock(second);
    iunlock(first);
  }
  // Reclaim the overwritten inode in THIS transaction, unless still open.
  if (tp) iput(tp);
  if (ip) iput(ip);
  if (np) iput(np);
  if (op) iput(op);
  end_op();
  fs_mutation_unlock();
  return result;
}
