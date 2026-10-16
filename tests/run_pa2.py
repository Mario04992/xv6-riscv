#!/usr/bin/env python3
"""Build/test all three PA2 policies. Requires the xv6 toolchain and pexpect.
Run from any directory: python3 tests/run_pa2.py
Restores param.h and rebuilds the selected configuration even after failure.
"""
import json
import re
import subprocess
from pathlib import Path
import pexpect

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'pa2-results'
OUT.mkdir(exist_ok=True)
PARAM = ROOT / 'kernel/param.h'
original = PARAM.read_text()
allresults = {}

def build():
    with (OUT/'build.log').open('w') as log:
        subprocess.run(['make', 'clean'], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
        subprocess.run(['make', '-j4', 'kernel/kernel', 'fs.img'], cwd=ROOT,
                       stdout=log, stderr=subprocess.STDOUT, check=True)

def command(p, cmd):
    p.sendline(cmd)
    p.expect_exact('$ ')
    result = p.before.replace('\r', '')
    assert 'panic:' not in result and 'FAIL' not in result and 'failed ' not in result, result
    print(cmd + '\n' + result, flush=True)
    return result

try:
    for policy, aging, label in [('SCHED_RR',0,'rr'), ('SCHED_PRIORITY',0,'priority'),
                                  ('SCHED_PRIORITY',1,'aging')]:
        config = re.sub(r'(#define SCHED_POLICY\s+)\S+', r'\g<1>'+policy, original)
        config = re.sub(r'(#define SCHED_AGING\s+)\d+', r'\g<1>'+str(aging), config)
        PARAM.write_text(config)
        build()
        p = pexpect.spawn('make', ['qemu'], cwd=str(ROOT), encoding='utf-8', timeout=180)
        with (OUT/(label+'.txt')).open('w') as log:
            p.logfile = log
            try:
                p.expect_exact('$ ')
                command(p, 'ps')
                assert 'ALL PASS' in command(p, 'prioritytest')
                command(p, 'pexec 12 ps')
                assert '0' in command(p, 'getpriority')
                command(p, 'setpriority 30')
                assert '\n30\n' in command(p, 'getpriority')
                command(p, 'ps')
                command(p, 'setpriority 50')
                assert '\n30\n' in command(p, 'getpriority')
                command(p, 'setpriority 0')
                command(p, 'time sleep 10')
                metrics = {}
                for workload in ['order', 'equal', 'aging']:
                    runs = []
                    for trial in range(3):
                        result = command(p, 'schedtest '+workload)
                        assert 'schedtest: DONE' in result
                        rows = [[int(x) for x in m] for m in re.findall(
                            r'^(\d+) (\d+) (\d+) (\d+) (\d+) (\d+)$', result, re.M)]
                        assert len(rows) == (2 if workload == 'aging' else 3), result
                        if label == 'priority' and workload == 'order':
                            assert [r[2] for r in rows] == [20,10,0], rows
                        if label == 'aging' and workload == 'aging':
                            low = next(r for r in rows if r[1] == 0)
                            high = next(r for r in rows if r[1] == 1)
                            assert low[3] < high[4] and low[4] < high[4], rows
                        runs.append(rows)
                    metrics[workload] = runs
                if label == 'aging':
                    metrics['interactive0'] = command(p, 'schedtest interactive')
                    command(p, 'setpriority 30')
                    metrics['interactive30'] = command(p, 'schedtest interactive')
                    command(p, 'setpriority 0')
                    # Both kernel wait/copyout and process lifecycle regressions.
                    for test in ['copyout', 'forktest', 'exitwait', 'reparent', 'killstatus']:
                        result = command(p, 'usertests '+test)
                        assert 'ALL TESTS PASSED' in result, result
                allresults[label] = metrics
            finally:
                p.sendcontrol('a'); p.send('x')
                p.expect(pexpect.EOF)
                p.close()
    (OUT/'metrics.json').write_text(json.dumps(allresults, indent=2)+'\n')
    print('PA2: ALL POLICY TESTS PASSED', flush=True)
finally:
    PARAM.write_text(original)
    build()
