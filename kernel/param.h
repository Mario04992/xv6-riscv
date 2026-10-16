#define NPROC       64                // maximum number of processes
#define NCPU        8                 // maximum number of CPUs
#define NOFILE      16                // open files per process
#define NFILE       100               // open files per system
#define NINODE      50                // maximum number of active i-nodes
#define NDEV        10                // maximum major device number
#define ROOTDEV     1                 // device number of file system root disk
#define MAXARG      32                // max exec arguments
#define MAXOPBLOCKS 10                // max # of blocks any FS op writes
#define LOGBLOCKS   (MAXOPBLOCKS * 3) // max data blocks in on-disk log
#define NBUF        (MAXOPBLOCKS * 3) // size of disk block cache
#define FSSIZE      2000              // size of file system in blocks
#define MAXPATH     128               // maximum file path name
#define USERSTACK   1                 // user stack pages

// PA2: compile-time scheduling policy. Run this assignment with CPUS=1.
#define SCHED_RR       0
#define SCHED_PRIORITY 1
#define SCHED_POLICY   SCHED_PRIORITY
#define SCHED_AGING    1
#define MAXPRIORITY    49
#define MAXEFFPRIORITY 99
#define AGING_TICKS    1  // Waiting this many ticks adds one priority point.

#if SCHED_POLICY != SCHED_RR && SCHED_POLICY != SCHED_PRIORITY
#error "Unknown SCHED_POLICY"
#endif
#if SCHED_AGING != 0 && SCHED_AGING != 1
#error "SCHED_AGING must be 0 or 1"
#endif
#if AGING_TICKS < 1
#error "AGING_TICKS must be positive"
#endif
