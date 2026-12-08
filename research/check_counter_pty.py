#!/usr/bin/env python3
"""POSIX PTY smoke test; not a terminal emulator or visual compatibility test."""
import os, pty, select, subprocess, sys, termios, time
master, slave = pty.openpty()
original = termios.tcgetattr(slave)
proc = subprocess.Popen([sys.argv[1]], stdin=slave, stdout=slave, stderr=slave)
received = bytearray()
try:
    deadline = time.monotonic() + 5
    while b'CHARADE COUNTER' not in received:
        assert time.monotonic() < deadline, received
        if select.select([master], [], [], 0.05)[0]:
            received.extend(os.read(master, 65536))
    os.write(master, b'+q')
    while proc.poll() is None:
        assert time.monotonic() < deadline, received
        if select.select([master], [], [], 0.05)[0]:
            received.extend(os.read(master, 65536))
    assert proc.returncode == 0, received
    assert termios.tcgetattr(slave) == original, 'termios not restored'
    print('compact counter PTY: initial frame, key/quit input, clean exit, termios restored')
finally:
    if proc.poll() is None:
        proc.kill()
        proc.wait()
    os.close(master)
    os.close(slave)
