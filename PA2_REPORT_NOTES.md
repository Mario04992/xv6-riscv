# PA2 report text and screenshot guide

Mario Gonzalez — mgonzalez123@miners.utep.edu

Working notes, not a submitted report. Use the supplied Word template for the
final report. Insert your actual submission date. These implementation
explanations describe the delivered code. Results in `pa2-results` were produced
by ChatGPT's test environment; rerun locally and label the origin of measurements
accurately. Personal learning/difficulties should be rewritten to reflect your
own experience. Repository: https://github.com/Mario04992/xv6-riscv — branch pa2.

## Task 1 — getprocs and ps

The getprocs system call fills a caller-provided array with up to NPROC process
records and returns the number of records copied, or -1 on an invalid buffer.
The array must have space for NPROC entries. Each record contains the process
PID, state, memory size, parent PID, command name, priority, readytime, and CPU
usage. UNUSED and partially initialized USED slots are omitted.

The implementation adds kgetprocs in kernel/proc.c and connects it through
kernel/defs.h, kernel/sysproc.c, kernel/syscall.h, kernel/syscall.c,
user/user.h, and user/usys.pl. kernel/pstat.h defines the shared output structure
and process-state enum. proc.h includes that shared header instead of defining
a second enum. The supplied ps command was adapted and added to UPROGS.

kgetprocs takes wait_lock before the process lock to protect parent information
and process fields. It releases both locks before copyout transfers a record to
user memory. Each row is a snapshot; the entire array is not an atomic snapshot.
The buffer range is checked before traversal. ps uses a static buffer to avoid
putting the expanded NPROC array on xv6's small user stack.

Screenshot: `ps`, showing init, sh, and ps with their PIDs and parent PIDs.

## Task 2 — Priorities and inheritance

A priority field was added to struct proc. allocproc initializes it to zero,
which also gives init priority zero. kfork copies the parent's base priority to
the child, and exec preserves the existing process priority. getpriority returns
the caller's current priority. setpriority accepts values 0 through 49 and
returns 0 on success or -1 for invalid values, leaving the old value unchanged.
Larger values mean higher priority.

The three syscall connection files and the user declarations/stubs were updated
for getpriority and setpriority. kgetprocs copies the priority into struct pstat,
and ps displays it. The supplied pexec sets its own priority before fork, so its
child inherits that value. Input validation and fork/exec/wait error handling
were added; argv + 2 passes the requested command and arguments without a fixed
local argument array.

prioritytest checks 0 and 49, rejects -1, 50 and INT_MAX, checks fork inheritance,
exec preservation, parent/child independence, process records, invalid buffers,
and the PA1 wait2 exit-status behavior.

Screenshots: `prioritytest` ending in ALL PASS; `pexec 12 ps` showing priority 12
for pexec and its child ps.

## Task 3 — readytime and age

A uint readytime field was added to struct proc and struct pstat. The timestamp
is updated whenever a process enters RUNNABLE: initial process creation, fork,
yield, wakeup from sleep, and kill waking a sleeping process. It is not reset
merely because a scheduler scan sees a process or because an unrelated wakeup
occurs.

For a RUNNABLE process, ps computes age as the current uptime minus the captured
readytime. Other states display a dash. Age measures the current ready-queue
waiting interval rather than total lifetime, total historical waiting, or time
spent sleeping. Unsigned subtraction handles one tick-counter wrap correctly
for intervals shorter than the counter's full range.

The assignment uses one CPU. Taking a process lock disables local interrupts,
so the implementation can read ticks there without acquiring tickslock in the
opposite order to clockintr/wakeup. The Makefile rejects CPUS values other than 1.
This design should not be treated as a general multiprocessor implementation.

Screenshot: `ps` while different-priority matmul jobs are active. Capture at
least one RUNNABLE row with its age; sleeping rows should show a dash. See the
commands in PA2_GUIDE.md.

## Task 4 — Priority scheduling

kernel/param.h defines SCHED_RR and SCHED_PRIORITY, with SCHED_POLICY selecting
the implementation at compile time. The existing round-robin loop remains in
the SCHED_RR branch. With SCHED_PRIORITY selected and SCHED_AGING set to zero,
scheduler scans all RUNNABLE processes and chooses the highest base priority.
It selects again after each context switch rather than continuing to run every
runnable entry in table order.

The chosen process is marked RUNNING and switched to using the existing locking
and context-switch protocol. Equal priorities favor the longest current wait;
exact ties use a rotating scan position. This avoids repeatedly choosing the
same low-index table entry. Timer-driven preemption remains unchanged from PA1.
A priority change does not force an immediate reschedule; selection occurs at
the next scheduling opportunity.

Changes are concentrated in kernel/proc.c (scheduler, fork, allocation and
ready-state transitions), kernel/proc.h, kernel/param.h, and Makefile, in addition
to the syscalls and commands described above.

schedtest order releases three prepared children with priorities 0, 10 and 20
and equal three-tick CPU workloads. In the no-aging priority configuration, the
priority-20 job must complete before priority 10, which must complete before
priority 0. schedtest equal checks progress for equal-priority competitors.

Screenshot: build with SCHED_PRIORITY and SCHED_AGING 0; capture `schedtest order`
and its completion order. Also capture `schedtest equal`.

Learning point: selecting a higher-priority process requires comparing all ready
candidates before the switch. Merely adding a priority field to the original
round-robin loop does not implement priority scheduling.
Implementation difficulty: preserve the existing lock/swtch invariants and
avoid an extra lock held across sched. State whether this was something you
personally debugged or something you reviewed in the assisted implementation.

## Task 5 — Aging and evaluation

With SCHED_AGING set to one, the effective priority is:

    min(99, base_priority + (current_ticks - readytime) / AGING_TICKS)

AGING_TICKS is one in the delivered configuration. Aging applies only to ready
processes. The base priority does not change. The next transition to RUNNABLE
starts a new waiting interval, so a process does not retain its old waiting
bonus after receiving service. Effective priority is capped at 99, while the
base-priority syscalls accept only 0 through 49.

The aging workload releases a short priority-0 job requiring three sampled CPU
ticks and a priority-10 job requiring 65 sampled CPU ticks. Without aging, the
short low-priority job waits for the high-priority job to finish. With aging, its
waiting bonus lets it run while the high-priority job is still active. The
no-aging experiment demonstrates prolonged waiting for a finite workload;
unbounded starvation is a risk if higher-priority work never stops, not
something a finite trace proves by itself.

Response time is measured from the common gate-release timestamp to the first
useful worker execution after that release. Turnaround is measured from release
to completing the workload, just before sending the result and exiting. Fork
and setup are excluded. CPU budgets use each worker's PA1 counter, with polling
overhead included consistently. Results are buffered through pipes and printed
by the parent after completion. This avoids console output during the workload.

Compare round-robin, priority without aging, and priority with aging using the
same workloads. Report averages over the jobs and the number of repeated trials.
Tick quantization and emulator load can cause small run-to-run differences.
Aging improves responsiveness for low-priority work in this experiment, but it
is not guaranteed to improve every average or every job's completion time.
Round-robin may have a better mean response for this workload because it does
not enforce the same priority preference.

Screenshots: `schedtest aging` under all three configurations, with the policy
label and complete table visible. Copy locally measured response and turnaround
values into your report; the supplied results table documents the separate
ChatGPT-environment runs.

## Task 6 — Reflection prompts

Use your own experience to explain:
- The difference between base priority and effective priority.
- Why readytime is reset on each new ready interval.
- The tradeoff between priority preference and fairness.
- Why a meaningful scheduler test needs synchronized arrivals and consistent work.
- Which application, compilation, testing or Git steps you performed and what
  you found difficult. Do not claim to have personally encountered a debugging
  problem solely because it appears in these notes.

## Extra credit — Shell priority builtins

getpriority and setpriority are handled inside the interactive shell before it
forks a command. An external executable could change only its own priority,
which would disappear when it exits. The builtin changes the shell itself, and
subsequently forked commands inherit the new priority. The commands validate
their standalone syntax and reject invalid priorities.

schedtest interactive compares a short one-tick job using the inherited shell
priority with a 30-tick background-style CPU job at priority 20. Run it first
with shell priority zero and then with shell priority 30. The job-0 response
shows how raising the inherited priority improves service for short interactive
work. This is a controlled response-time proxy, not a keyboard-latency test.

Screenshots: `setpriority 30`, `getpriority`, and `ps` showing priority 30 for sh
and ps; then both `schedtest interactive` tables. Restore shell priority zero.

## Resources and AI assistance

Resources used were the PA2 assignment and report template, the supplied ps.c
and pexec.c programs, the MIT xv6-riscv source, and the PA1 implementation.
OpenAI ChatGPT generated the initial PA2 kernel and user-program changes,
including syscall wiring, process snapshots, priority inheritance, readytime
tracking, compile-time scheduler selection, aging, shell builtins, test programs,
and these report notes. ChatGPT compiled and ran the implementation in its own
environment and supplied a patch, automated tests, and captured results.

Add an accurate description of what you personally reviewed, changed, applied,
compiled and tested. Identify your own screenshots and measurements separately
from the supplied environment results. Include the final pa2 commit identifier
only after you have committed the implementation in your repository.

## Measured reference table (ChatGPT environment)

| Workload | Policy | Mean response | Mean turnaround | Low-priority response range |
|---|---|---:|---:|---:|
| order | Round-robin | 1.00 | 9.33 | 0–0 |
| order | Priority, no aging | 3.00 | 6.00 | 6–6 |
| order | Priority + aging | 3.00 | 6.00 | 6–6 |
| equal | Round-robin | 1.00 | 9.00 | 0–0 |
| equal | Priority, no aging | 1.00 | 9.00 | 0–0 |
| equal | Priority + aging | 1.00 | 9.00 | 0–0 |
| aging | Round-robin | 0.50 | 37.00 | 0–0 |
| aging | Priority, no aging | 32.50 | 66.50 | 65–65 |
| aging | Priority + aging | 5.00 | 55.50 | 10–10 |

See pa2-results/SUMMARY.md for the full interpretation and additional results.
