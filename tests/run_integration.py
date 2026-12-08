#!/usr/bin/env python3
#
# run_integration.py
#
# Integration test: runs the driver (through the test app) against simulated
# Tasmota devices (one and four relays, one and two channel energy monitors,
# web passwords) and checks the events it sends, that it switches outputs,
# answers register reads/writes and Who is there?, finds a device by
# scanning, and notices a device going offline and coming back.
#
#   run_integration.py <testapp> <tasmota-sim.py>
#
# This file is part of the VSCP (https://www.vscp.org)
#
# The MIT License (MIT)
#
# Copyright (C) 2000-2026 Ake Hedman and contributors,
# the VSCP project <info@vscp.org>

import json
import os
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request

TESTAPP, SIM = sys.argv[1], sys.argv[2]

# Print each result at once: if ctest stops the test on its timeout, what
# was printed so far is still in the test output
sys.stdout.reconfigure(line_buffering=True)
PY = sys.executable

# name: (profile, mac, password, configured)
DEVICES = {
    "basic": ("basic", "A1B2C3000001", "",      True),
    "pow":   ("pow",   "A1B2C3000002", "pw2",   True),
    "dual":  ("dual",  "A1B2C3000003", "",      True),
    "ch4":   ("ch4",   "A1B2C3000004", "gpw",   False),  # found by the scan, global password
    "badpw": ("pow",   "A1B2C3000005", "right", True),
}


def free_port():
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    p = s.getsockname()[1]
    s.close()
    return p


def guid_tail(mac):
    # testapp prints GUID bytes 8-15: ..:<mac>:00:00
    return "..:" + ":".join(mac[i:i + 2] for i in range(0, 12, 2)) + ":00:00"


def start_sim(name, port):
    profile, mac, pw, _ = DEVICES[name]
    args = [PY, SIM, "--port", str(port), "--profile", profile, "--mac", mac]
    if pw:
        args += ["--password", pw]
    p = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    p.stdout.readline()  # "Simulating ..." when listening
    return p


def sim_state(port):
    with urllib.request.urlopen("http://127.0.0.1:%d/sim/requests" % port, timeout=3) as r:
        return json.load(r)


ports = {n: free_port() for n in DEVICES}
started = time.time()
sims = {n: start_sim(n, ports[n]) for n in DEVICES}
print("%d simulators started in %.1f s" % (len(sims), time.time() - started))

cfg = {
    "password": "gpw",
    "scan": ["127.0.0.1/32"],
    "scan-port": ports["ch4"],
    "scan-interval": 2,
    "poll-interval": 1,
    "retry-interval": 1,
    "offline-after": 2,
    "heartbeat-interval": 2,
    "measurement-interval": 0,
    "request-timeout": 1000,
    "zone": 2,
    "mdf-url": "example.org/tasmota.xml",
    # The driver log goes to a file: on the console it would be mixed into the
    # event lines the test app prints
    "logging": {"console-enable": False, "file-enable": True, "file-path": "",
                "file-level": os.environ.get("TASMOTA_TEST_LOG", "info")},
    "devices": [],
}
for n, (profile, mac, pw, configured) in DEVICES.items():
    if not configured:
        continue
    d = {"host": "127.0.0.1:%d" % ports[n], "name": n}
    if n == "basic":
        d.update(index=20, subzone=1)
    elif n == "pow":
        d.update(subzone=7, password=pw)
    elif n == "dual":
        d.update(subzone=9)
    elif n == "badpw":
        d.update(password="wrong")
    cfg["devices"].append(d)

logdir = tempfile.mkdtemp()
LOGFILE = os.path.join(logdir, "driver.log")
cfg["logging"]["file-path"] = LOGFILE

tmp = tempfile.NamedTemporaryFile("w", suffix=".json", delete=False)
json.dump(cfg, tmp)
tmp.close()

app = subprocess.Popen([TESTAPP, tmp.name], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, text=True, bufsize=1)
lines = []
lock = threading.Lock()


def reader():
    for line in app.stdout:
        with lock:
            lines.append(line.rstrip("\n"))


threading.Thread(target=reader, daemon=True).start()


def send(cmd):
    app.stdin.write(cmd + "\n")
    app.stdin.flush()


def log_lines():
    try:
        with open(LOGFILE) as f:
            return f.read().splitlines()
    except OSError:
        return []


def wait_for(pred, what, timeout=10.0, log=False):
    end = time.time() + timeout
    while time.time() < end:
        if log:
            src = log_lines()
        else:
            with lock:
                src = list(lines)
        for i, l in enumerate(src):
            if pred(l):
                return i
        time.sleep(0.05)
    return fail("timed out waiting for " + what)


def has(name, text):
    tail = guid_tail(DEVICES[name][1])
    return lambda l: l.startswith(tail) and text in l


failures = []


class StopTest(Exception):
    """The checks that are left cannot pass"""


def fail(msg):
    failures.append(msg)
    print("FAIL: " + msg)
    return -1


def ok(msg):
    print("ok   " + msg)


try:
    # Discovery and initial state
    for n in ("basic", "pow", "dual", "ch4"):
        if wait_for(has(n, "NEW NODE ONLINE"), n + " online") >= 0:
            ok("%s found and online" % n)
    if failures:
        # Nothing below can pass; stop here and show the logs
        raise StopTest()
    wait_for(has("basic", "NEW NODE ONLINE nickname 20"), "basic pinned index 20") >= 0 and ok("pinned index")
    wait_for(has("basic", "ON channel 0 zone 2 subzone 1"), "basic relay on") >= 0 and ok("one relay (POWER)")
    wait_for(has("ch4", "OFF channel 3 zone 2"), "ch4 relay 4 off") >= 0 and ok("four relays (POWER1-4), found by scan with the global password")
    wait_for(has("pow", "ON channel 0 zone 2 subzone 7"), "pow relay (password)") >= 0 and ok("device with a password")
    wait_for(has("pow", "power meter 0"), "pow power") >= 0 and ok("power")
    wait_for(has("pow", "voltage meter 0 = 230 V"), "pow voltage") >= 0 and ok("voltage")
    wait_for(has("pow", "current meter 0"), "pow current") >= 0 and ok("current")
    wait_for(has("pow", "power factor meter 0"), "pow power factor") >= 0 and ok("power factor")
    wait_for(has("pow", "energy meter 0 = 15"), "pow energy in Wh") >= 0 and ok("energy (kWh to Wh)")
    wait_for(has("dual", "energy meter 1 = 2500 Wh"), "dual channel 2 energy") >= 0 and ok("two channel energy monitor")
    wait_for(has("dual", "power meter 1 = 0 W"), "dual channel 2 power") >= 0 and ok("two channel power")
    wait_for(lambda l: ("127.0.0.1:%d" % ports["badpw"]) in l and "wrong password" in l,
             "wrong password reported", log=True) >= 0 and ok("wrong password reported")
    with lock:
        bad = [l for l in lines if l.startswith(guid_tail(DEVICES["badpw"][1]))]
    if bad:
        fail("device with the wrong password sent events: %s" % bad[0])
    wait_for(has("pow", "HEARTBEAT channel 0 zone 2 subzone 7"), "heartbeat") >= 0 and ok("heartbeat")

    # Control: TurnOff the single relay by zone/subzone
    send("off 0 2 1")
    wait_for(has("basic", "OFF channel 0"), "basic turned off") >= 0 and ok("TurnOff by zone/subzone")
    if sim_state(ports["basic"])["on"][0]:
        fail("simulator relay not off")
    if "Power1 Off" not in sim_state(ports["basic"])["requests"]:
        fail("basic did not get Power1 Off")

    # TurnOn channel 2 everywhere: only the 4 relay board has one (POWER3)
    send("on 2 255 255")
    wait_for(has("ch4", "ON channel 2"), "ch4 relay 3 on") >= 0 and ok("TurnOn channel 2 = Power3, with the global password")
    if "Power3 On" not in sim_state(ports["ch4"])["requests"]:
        fail("ch4 did not get Power3 On")
    for n in ("basic", "pow", "dual"):
        if any(r.startswith("Power3") for r in sim_state(ports[n])["requests"]):
            fail("%s got a Power3 command" % n)

    # Toggle all outputs of the two channel device
    send("toggle 255 2 9")
    wait_for(has("dual", "OFF channel 0"), "dual relay 1 toggled off") >= 0 and \
        wait_for(has("dual", "ON channel 1"), "dual relay 2 toggled on") >= 0 and ok("Toggle all outputs")

    # Register write switches an output (basic nickname 20, register 0 = output 0)
    send("write 20 0 1")
    with lock:
        mark = len(lines)
    end = time.time() + 10
    while time.time() < end and not any(has("basic", "ON channel 0")(l) for l in lines[mark:]):
        time.sleep(0.05)
    if sim_state(ports["basic"])["on"][0]:
        ok("register write switches")
    else:
        fail("register write did not switch")
    send("read 20 16")
    wait_for(has("basic", "REGISTER 0x10 = 1"), "module register") >= 0 and ok("register read (module)")
    send("read 20 17")
    wait_for(has("basic", "REGISTER 0x11 = 1"), "output count register") >= 0 and ok("register read (outputs)")
    send("read 20 145")
    wait_for(has("basic", "REGISTER 0x91 = 20"), "nickname register") >= 0 and ok("register read (nickname)")

    # Who is there
    send("who")
    for n in ("basic", "pow", "dual", "ch4"):
        wait_for(has(n, "WHO IS THERE RESPONSE mdf='example.org/tasmota.xml'"), "who is there " + n)
    ok("who is there answered by all")

    # Offline and back (a device with a password)
    sims["pow"].terminate()
    sims["pow"].wait()
    wait_for(lambda l: "'pow'" in l and "is offline" in l, "pow offline", log=True) >= 0 and ok("offline detected")
    with lock:
        mark = len(lines)
    sims["pow"] = start_sim("pow", ports["pow"])
    end = time.time() + 10
    back = False
    while time.time() < end and not back:
        with lock:
            back = any(has("pow", "NEW NODE ONLINE")(l) for l in lines[mark:])
        time.sleep(0.1)
    if back:
        ok("back online with a new node online event")
    else:
        fail("pow did not come back")

except StopTest:
    pass
finally:
    try:
        send("quit")
        app.wait(timeout=10)
        if app.returncode != 0:
            fail("testapp exited with code %d" % app.returncode)
    except Exception:
        app.kill()
        fail("testapp did not exit")
    for p in sims.values():
        p.terminate()
    os.unlink(tmp.name)
    if failures:
        print("\n--- driver log ---")
        print("\n".join(log_lines()))
    import shutil
    shutil.rmtree(logdir, ignore_errors=True)

if failures:
    print("\n--- testapp output ---")
    print("\n".join(lines))
    print("\n%d failure(s)" % len(failures))
    sys.exit(1)
print("All integration checks passed")
