#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Exercise the supervisor with disposable panels on a private session bus."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time


def wait(predicate, seconds=5):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.05)
    raise AssertionError(predicate)


def start(panel):
    reply = subprocess.check_output(["gdbus", "call", "--session", "--dest", "org.akpt.Supervisor",
                                     "--object-path", "/Supervisor", "--method", "org.akpt.Supervisor.start",
                                     panel, str(layout)], env=env, text=True, timeout=3)
    return reply.strip() == "(true,)"


def operation(method, *args):
    return subprocess.check_output(["gdbus", "call", "--session", "--dest", "org.akpt.Supervisor",
                                    "--object-path", "/Supervisor", "--method",
                                    "org.akpt.Supervisor." + method, *args], env=env, text=True, timeout=3)


def ready():
    subprocess.run(["gdbus", "wait", "--session", "--timeout", "5", "org.akpt.Supervisor"],
                   check=True, env=env)


with tempfile.TemporaryDirectory() as directory:
    home = Path(directory)
    service = home / "akpt-service"
    shutil.copy2(sys.argv[1], service)
    panel = home / "akpt-panel"
    panel.write_text("""#!/bin/sh
echo $$ >> "$XDG_CONFIG_HOME/$4.pid"
case "$4" in
  fail) exit 1 ;;
  clean) exit 0 ;;
  *) exec sleep 60 ;;
esac
""")
    panel.chmod(0o700)
    layout = home / "akpt/layout.json"
    layout.parent.mkdir()
    sample = json.loads(Path(__file__).with_name("runtime-layout.json").read_text())
    sample["panels"] = [dict(sample["panels"][0], id=name) for name in ["clean", "stay", "fail", "peer"]]
    layout.write_text(json.dumps(sample))
    env = dict(os.environ, XDG_CONFIG_HOME=directory, RUNTIME_DIRECTORY=directory)
    state = home / "running.json"
    stay = home / "stay.pid"
    real = "--systemd" in sys.argv
    unit = f"akpt-test-{os.getpid()}"
    if real:
        # A private bus keeps this test separate from the desktop. The transient
        # unit uses exec readiness because systemd cannot see that private bus.
        user = dict(os.environ, DBUS_SESSION_BUS_ADDRESS=os.environ["TEST_USER_BUS"])
        subprocess.run(["systemd-run", "--user", "--collect", "--unit=" + unit, "--property=Type=exec",
                        "--property=Restart=on-failure", "--property=RestartSec=2",
                        "--property=RuntimeDirectory=" + unit, "--property=RuntimeDirectoryPreserve=restart",
                        "--property=KillMode=process", "--setenv=XDG_CONFIG_HOME=" + directory,
                        "--setenv=DBUS_SESSION_BUS_ADDRESS=" + env["DBUS_SESSION_BUS_ADDRESS"],
                        service, "--managed"], check=True, env=user)
        state = Path(env["XDG_RUNTIME_DIR"]) / unit / "running.json"
    else:
        process = subprocess.Popen([service, "--managed"], env=env)
    try:
        ready()
        interface = subprocess.check_output(["gdbus", "introspect", "--session", "--dest",
                                             "org.akpt.Supervisor", "--object-path", "/Supervisor"],
                                            env=env, text=True, timeout=3)
        assert "statesChanged" in interface, interface
        assert not start("unknown")
        assert start("stay") and start("stay") and start("clean")
        wait(lambda: stay.exists() and (home / "clean.pid").exists() and json.loads(state.read_text()) == ["stay"])
        assert len(stay.read_text().splitlines()) == 1
        def kill_child():
            pid = int(stay.read_text().splitlines()[-1])
            assert Path(f"/proc/{pid}/exe").resolve().name == "sleep"
            os.kill(pid, 9)

        assert start("peer")
        kill_child()
        wait(lambda: "Recovering" in operation("panelStates"))
        assert "true" in operation("stop", "stay")
        assert json.loads(state.read_text()) == ["peer"]
        time.sleep(2.3)
        assert len(stay.read_text().splitlines()) == 1
        assert start("stay")
        wait(lambda: len(stay.read_text().splitlines()) == 2)
        assert "true" in operation("stop", "stay")
        kill_child()
        wait(lambda: "stay" not in operation("panelStates"))
        assert json.loads(state.read_text()) == ["peer"]
        assert start("stay")
        wait(lambda: len(stay.read_text().splitlines()) == 3)
        assert "true" in operation("restart", "stay")
        assert start("stay") and start("stay")
        kill_child()
        wait(lambda: len(stay.read_text().splitlines()) == 4)
        assert "true" in operation("stop", "peer")
        wait(lambda: "peer" not in operation("panelStates"))
        print("Stop during recovery, crash during stop and coalesced restart passed")
        if real:
            subprocess.run(["systemctl", "--user", "kill", "--kill-whom=main", "--signal=KILL", unit],
                           env=user, check=True)
        else:
            process.kill()
            process.wait(timeout=3)
            process = subprocess.Popen([service, "--managed"], env=env)
        wait(lambda: len(stay.read_text().splitlines()) == 5, 8)
        assert len((home / "clean.pid").read_text().splitlines()) == 1
        print("Recovered only the running panel after supervisor failure")
        assert start("fail")
        wait(lambda: (home / "fail.pid").exists() and json.loads(state.read_text()) == ["stay"], 13)
        assert len((home / "fail.pid").read_text().splitlines()) == 5
        assert len(stay.read_text().splitlines()) == 5
        assert "Failed" in operation("panelStates")
        operation("stopAll")
        assert json.loads(state.read_text()) == []
        kill_child()
        wait(lambda: "stay" not in operation("panelStates"))
        print("Five failures stopped retries without restarting the healthy panel")
    finally:
        if real:
            subprocess.run(["systemctl", "--user", "stop", unit], check=True, env=user)
        else:
            subprocess.run([service, "--stop"], check=True, env=env, timeout=6)
            assert process.wait(timeout=3) == 0
