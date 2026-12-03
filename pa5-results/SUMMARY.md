# PA5 verification

Execution environment: assistant workspace, QEMU 10.0.13, 3 virtual CPUs,
round-robin scheduler. Base: GitHub pa2 commit
08089cbd8e62f2e6a5e429db93fcaa7876fc46de.

- First build: fstest ALL 13 TESTS PASSED; appendtest ALL TESTS PASSED;
  unmodified usertests -q ALL TESTS PASSED (first.txt).
- Chunk-only baseline: large+large and large+small FAIL, expected for E2;
  LARGE_APPEND_ATOMIC=0 (baseline.txt). This is not the final configuration.
- Final clean build: fstest append 4/4; fstest rename 9/9; fstest 13/13;
  appendtest 3/3; renamecheck PASS; mv file/directory demonstrations;
  unmodified usertests -q ALL TESTS PASSED (clean-final.txt).
- Six forced-QEMU-termination/reboot trials: all PASS. Same fs.img reused
  across each crash/reboot. Two reboots replayed the log (crash.txt).
  These trials do not exhaust every possible crash point.

The final source has LARGE_APPEND_ATOMIC=1. Both provided fstest.c and the
repository's usertests.c are unchanged. No test results are attributed to
execution on the student's laptop.

Additional test commands in xv6: appendtest, renamecheck.
Crash experiment: crashcheck prepare; crashcheck run; terminate QEMU without
rebuilding fs.img; boot the same image; crashcheck check. The host experiment
used SIGKILL after 0.03, 0.07, 0.15, 0.27, 0.41 and 0.61 seconds after READY.
