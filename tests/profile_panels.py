#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare release builds on the same isolated two-output software compositor."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time


def wait(predicate):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        result = predicate()
        if result:
            return result
        time.sleep(.04)
    raise TimeoutError(predicate)


def pid(name):
    reply = subprocess.run(["gdbus", "call", "--session", "--dest", "org.freedesktop.DBus",
                            "--object-path", "/org/freedesktop/DBus", "--method",
                            "org.freedesktop.DBus.GetConnectionUnixProcessID", name],
                           capture_output=True, text=True, timeout=2)
    return int(reply.stdout.split()[1].rstrip(",)")) if not reply.returncode else None


def metrics(process):
    proc = Path("/proc") / str(process)
    fields = (proc / "stat").read_text().rsplit(")", 1)[1].split()
    mem = (proc / "smaps_rollup").read_text() + (proc / "status").read_text()
    def kb(key):
        return int(re.search(r"^" + key + r":\s+(\d+)", mem, re.M)[1])
    fds = list((proc / "fd").iterdir())
    return [(int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK"),
            kb("Rss"), kb("Private_Clean") + kb("Private_Dirty"), kb("Pss"), kb("VmHWM"),
            len(fds), kb("Threads"), sum("inotify" in os.readlink(fd) for fd in fds if fd.is_symlink())]


def profile(folder):
    runtime = Path(os.environ["XDG_RUNTIME_DIR"])
    layout = runtime / "config/akpt/layout.json"
    layout.parent.mkdir(parents=True)
    data = json.loads(Path(__file__).with_name("runtime-layout.json").read_text())
    sample = data["panels"].pop()
    names = []
    with subprocess.Popen(["kwin_wayland", "--virtual", "--width", "1280", "--height", "800",
                           "--output-count", "2", "--no-lockscreen", "--no-global-shortcuts",
                           "--no-kactivities", "--socket", "akpt-test"]) as kwin:
        try:
            wait(lambda: (runtime / "akpt-test").is_socket())
            os.environ["WAYLAND_DISPLAY"] = "akpt-test"
            print("panels start_ms cpu_percent rss_kib private_kib pss_kib sum_peak_kib fds threads inotify")
            for i in range(4):
                key = "bench-" + str(i)
                data["panels"].append(dict(sample, id=key, display=f"Virtual-{i%2}",
                                           edge="top" if i >= 2 else "bottom", mirrorDisplays=False))
                temp = layout.with_suffix(".tmp")
                temp.write_text(json.dumps(data))
                temp.replace(layout)
                names.append("org.akpt.PanelRuntime.p" + hashlib.sha256(key.encode()).hexdigest()[:20])
                start = time.monotonic()
                subprocess.run([folder / "akpt-manager", "--start-saved"], check=True, timeout=10)
                wait(lambda: pid(names[-1]))
                elapsed = time.monotonic() - start
                time.sleep(2)
                procs = [pid(n) for n in names]
                before = sum(metrics(p)[0] for p in procs)
                t = time.monotonic()
                time.sleep(10)
                cpu, *totals = map(sum, zip(*(metrics(p) for p in procs)))
                print(i+1, round(elapsed*1000), round((cpu-before)*100/(time.monotonic()-t), 2), *totals, flush=True)
            old = procs[0]
            assert Path(f"/proc/{old}/exe").resolve() == folder / "akpt-panel"
            start = time.monotonic()
            os.kill(old, 9)
            wait(lambda: pid(names[0]) not in (None, old))
            print("recovery_ms", round((time.monotonic()-start)*1000))
            assert procs[1:] == [pid(n) for n in names[1:]]
        finally:
            subprocess.run([folder / "akpt-service", "--stop"], timeout=8)
            kwin.terminate()


if __name__ == "__main__":
    if sys.argv[1] == "--isolated":
        profile(Path(sys.argv[2]))
    else:
        with tempfile.TemporaryDirectory() as home:
            env = dict(PATH=os.environ["PATH"], HOME=home, XDG_RUNTIME_DIR=home,
                       XDG_CONFIG_HOME=home + "/config", XDG_DATA_HOME=home + "/data",
                       XDG_CACHE_HOME=home + "/cache", LIBGL_ALWAYS_SOFTWARE="1",
                       QT_QUICK_BACKEND="software", GIO_USE_VFS="local", LANG="C.UTF-8")
            subprocess.run(["dbus-run-session", "--", sys.executable, __file__, "--isolated",
                            Path(sys.argv[1]).resolve()], env=env, check=True, timeout=110)
