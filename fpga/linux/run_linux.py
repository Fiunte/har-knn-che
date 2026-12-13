#!/usr/bin/env python3
"""run_linux.py - drive the ZedBoard's Linux serial console (stdlib only): wait for the login prompt, log in as
root, record the system facts, run each program given, log everything. Exit 1 if a program printed no
RESULTLINUX line. Usage: run_linux.py [--dev /dev/ttyACM0] [--log file] [--wait s] prog [prog ...]"""
import argparse, os, select, sys, termios, time

def open_tty(dev):
    fd = os.open(dev, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(fd)
    a[0] = 0; a[1] = 0; a[3] = 0                                   # raw input/output/local
    a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    a[4] = a[5] = termios.B115200
    a[6][termios.VMIN] = 0; a[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, a)
    termios.tcflush(fd, termios.TCIOFLUSH)
    return fd

class Console:
    def __init__(self, fd, log):
        self.fd, self.log, self.buf = fd, log, ""
    def send(self, s):
        os.write(self.fd, s.encode())
    def expect(self, pats, timeout, poke=None):
        """read until one of pats appears in the new output; returns its index, or -1 on timeout"""
        end, last_poke = time.time() + timeout, time.time()
        while True:
            hits = [(k, i, p) for i, p in enumerate(pats) for k in [self.buf.find(p)] if k >= 0]
            if hits:                                               # earliest match in what was already read
                k, i, p = min(hits)
                self.buf = self.buf[k + len(p):]
                return i
            if time.time() >= end:
                return -1
            r, _, _ = select.select([self.fd], [], [], 1.0)
            if r:
                try: data = os.read(self.fd, 4096).decode(errors="replace")
                except BlockingIOError: data = ""
                self.buf += data; self.log.write(data); self.log.flush()
            elif poke and time.time() - last_poke > poke:
                self.send("\n"); last_poke = time.time()

PROMPT = "KNNPROMPT# "

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dev", default="/dev/ttyACM0")
    ap.add_argument("--log", default="linux_run.log")
    ap.add_argument("--wait", type=int, default=900, help="seconds to wait for the login prompt")
    ap.add_argument("--timeout", type=int, default=1800, help="seconds per program")
    ap.add_argument("progs", nargs="+")
    a = ap.parse_args()
    with open(a.log, "a") as log:
        c = Console(open_tty(a.dev), log)
        log.write(f"\n===== run_linux.py {time.strftime('%Y-%m-%d %H:%M:%S')} {a.progs}\n")
        if c.expect(["login:"], a.wait, poke=30) < 0:
            print("ERROR: no login prompt"); return 1
        c.send("root\n")
        if c.expect(["Password:", "# "], 30) == 0:
            c.send("root\n")
            if c.expect(["# ", "incorrect"], 30) != 0:
                print("ERROR: login failed"); return 1
        c.send(f"PS1='{PROMPT}'\n"); c.expect([PROMPT], 10); c.expect([PROMPT], 5)
        for cmd in ["uname -a", "nproc", "grep -c ^processor /proc/cpuinfo", "free -m", "cat /proc/cmdline",
                    "grep -i -E 'system ram|reserved' /proc/iomem", "ls -l /usr/bin/knn_linux_*"]:
            c.send(cmd + "\n"); c.expect([PROMPT], 20)
        bad = 0
        for p in a.progs:
            c.send(f"/usr/bin/{p}; echo EXIT=$?\n")
            i = c.expect(["RESULTLINUX", "not found", "EXIT="], a.timeout)
            if i != 0:
                print(f"ERROR: {p}: no RESULTLINUX line"); bad += 1
            c.expect([PROMPT], 120)
        c.send("poweroff\n"); c.expect(["reboot: Power down", "System halted"], 60)
        return 1 if bad else 0

if __name__ == "__main__":
    sys.exit(main())
