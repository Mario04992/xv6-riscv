#!/usr/bin/env python3
"""Run the required PA5 regression checks on three CPUs.
Requires the xv6 compiler, QEMU, make, and Python package pexpect.
Run from the repository: python3 tests/run_pa5.py
Use --baseline to reproduce E2 on the chunk-only append implementation.
The baseline switch is restored even on failure; a final rebuild follows it.
"""
import argparse
from pathlib import Path
import subprocess
import pexpect

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'pa5-results'
OUT.mkdir(exist_ok=True)

def build(clean=False):
    with (OUT / 'build.log').open('w') as log:
        if clean:
            subprocess.run(['make', 'clean'], cwd=ROOT, stdout=log,
                           stderr=subprocess.STDOUT, check=True)
        subprocess.run(['make', '-j4', 'kernel/kernel', 'fs.img'], cwd=ROOT,
                       stdout=log, stderr=subprocess.STDOUT, check=True)

def run(label, commands, expect_fail=False):
    p = pexpect.spawn('make', ['qemu', 'CPUS=3'], cwd=str(ROOT),
                      encoding='utf-8', timeout=900)
    with (OUT / (label + '.txt')).open('w') as log:
        p.logfile_read = log
        try:
            p.expect_exact('$ ')
            for cmd, expected in commands:
                print(cmd, flush=True)
                p.sendline(cmd)
                p.expect_exact('$ ')
                result = p.before.replace('\r', '')
                print(result, flush=True)
                if expected not in result:
                    raise RuntimeError('Missing expected result: ' + expected)
                if not expect_fail and ('FAIL' in result or 'panic:' in result):
                    raise RuntimeError('Test failure; see ' + str(OUT))
        finally:
            p.sendcontrol('a')
            p.send('x')
            try:
                p.expect(pexpect.EOF, timeout=10)
            finally:
                p.close(force=True)

parser = argparse.ArgumentParser()
parser.add_argument('--baseline', action='store_true')
args = parser.parse_args()
if args.baseline:
    source = ROOT / 'kernel/file.c'
    original = source.read_text()
    assert '#define LARGE_APPEND_ATOMIC 1' in original
    try:
        source.write_text(original.replace('#define LARGE_APPEND_ATOMIC 1',
                                           '#define LARGE_APPEND_ATOMIC 0'))
        build(True)
        # Interleavings depend on scheduling; a passing run does not prove
        # contiguity. Keep the output, without pretending failure is guaranteed.
        run('append-before', [('appendtest', 'appendtest:')], expect_fail=True)
    finally:
        source.write_text(original)
        build(True)

checks = [('fstest append', 'ALL 4 TESTS PASSED'),
          ('fstest rename', 'ALL 9 TESTS PASSED'),
          ('fstest', 'ALL 13 TESTS PASSED'),
          ('appendtest', 'appendtest: ALL TESTS PASSED'),
          ('renamecheck', 'PASS'),
          ('usertests -q', 'ALL TESTS PASSED')]
build()
run('regression', checks)
build(True)
run('regression-clean', checks)
print('PA5 checks passed before and after make clean.')
