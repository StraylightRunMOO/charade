import os,pty,fcntl,termios,struct,subprocess,time,select,sys
p,s=pty.openpty();fcntl.ioctl(s,termios.TIOCSWINSZ,struct.pack('HHHH',24,80,0,0));before=termios.tcgetattr(s)
env=os.environ.copy();env.update(TERM='xterm-256color',COLORTERM='truecolor',LC_ALL='C.UTF-8')
proc=subprocess.Popen([sys.argv[1]],stdin=s,stdout=s,stderr=s,env=env)
buf=bytearray()
def wait_for(needle,timeout=4):
    start=len(buf);end=time.monotonic()+timeout
    while time.monotonic()<end:
        if needle in buf[start:]:return
        if select.select([p],[],[],.1)[0]:buf.extend(os.read(p,65536))
        if proc.poll() is not None:break
    raise RuntimeError(f'expected {needle!r} got {buf[-1000:]!r}')
try:
    wait_for(b'LIVE COMPONENTS');os.write(p,b'+');wait_for(b'70');os.write(p,b'\t');wait_for(b'UNICODE INPUT');os.write(p,b'xyz');wait_for(b'xyz');os.write(p,b'\t');wait_for(b'DCS framing');os.write(p,b'\x11');proc.wait(timeout=5);assert proc.returncode==0,proc.returncode;assert termios.tcgetattr(s)==before,'termios not restored';print('PTY lab: initial frame, progress, tab, text edit, protocol tab, Ctrl-Q, termios restoration PASS')
finally:
    if proc.poll() is None:proc.kill();proc.wait()
    os.close(p);os.close(s)
