# Measured PA2 results

These are actual QEMU executions in the ChatGPT environment, not Mario's local results.
QEMU 8.2.2; GCC 13.3.0; one CPU; three repetitions per workload and policy.
All values are xv6 ticks. Means below include every job in all three trials.
The response interval begins at the common release barrier; turnaround ends at workload completion.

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

## Interpretation

Without aging, the order workload completes priority 20, then 10, then 0. Equal-priority jobs all make progress.
In the aging workload, priority 0 competes with priority 10. Aging reduces the low-priority job's response time and allows it to complete before the long higher-priority job.
Round-robin responds sooner to the low-priority job in this workload because it ignores priority preference. Aging balances waiting against priority; it is not universally faster.

## Interactive-priority experiment

Shell priority 0:
```text
schedtest interactive
policy=PRIORITY aging=1 workload=interactive
completion_order job priority response turnaround cpu (ticks)
1 1 20 0 31 30
2 0 0 20 31 1
average response=10.0 turnaround=31.0 ticks
schedtest: DONE
```

Shell priority 30:
```text
schedtest interactive
policy=PRIORITY aging=1 workload=interactive
completion_order job priority response turnaround cpu (ticks)
1 0 30 0 1 1
2 1 20 1 31 30
average response=0.5 turnaround=16.0 ticks
schedtest: DONE
```

Job 0 uses the inherited shell priority; job 1 has priority 20. This measures a short-job response proxy, not physical keyboard latency.

## Validation

- prioritytest passed under all three configurations.
- Tests include valid/invalid priority ranges, unchanged priority after rejection, fork inheritance, exec preservation, parent/child isolation, getprocs buffer errors, parent PIDs, sleeping state, and PA1 wait2 exit status.
- Priority-order and aging assertions passed in tests/run_pa2.py.
- Shell getpriority/setpriority inheritance and rejection of 50 passed.
- time sleep 10 retained PA1 behavior.
- xv6 usertests: copyout, forktest, exitwait, reparent, killstatus passed with priority + aging.
- See smoke.txt for additional ps age display, pexec errors, and PA1 matmul executions.

The entire xv6 usertests suite was not run. The delivered scheduler supports the required one-CPU configuration.
