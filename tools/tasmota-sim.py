#!/usr/bin/env python3
#
# tasmota-sim.py
#
# A small simulator of the Tasmota HTTP command API (GET /cm?cmnd=...), for
# testing the vscpl2drv-tasmota driver without real devices. One process
# simulates one device.
#
#   tasmota-sim.py --port 8081 --profile pow
#   tasmota-sim.py --port 8082 --profile ch4 --password secret
#
# Profiles:
#   basic   Sonoff Basic: one relay (POWER), no energy monitor
#   pow     Sonoff POW R2: one relay with an energy monitor
#   dual    Two relays with a two channel energy monitor (per channel values
#           as arrays, one voltage), as a Shelly 2.5 running Tasmota
#   ch4     Sonoff 4CH: four relays (POWER1-POWER4), no energy monitor
#
# Commands: Status 0, Status 10, Status 11, Power<n> [On|Off|Toggle|1|0|2].
# With --password every command needs user=admin&password=<password>, and
# gets {"WARNING":"Need user=<username>&password=<password>"} without it, as
# a real device with a web password.
#
# Power readings wander a little on every status request and the energy
# counters grow, so the driver sees changes.
#
# This file is part of the VSCP (https://www.vscp.org)
#
# The MIT License (MIT)
#
# Copyright (C) 2000-2026 Ake Hedman and contributors,
# the VSCP project <info@vscp.org>

import argparse
import json
import os
import random
import socketserver
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

# profile: (module, module name, relays, energy channels)
PROFILES = {
    "basic": (1, "Sonoff Basic", 1, 0),
    "pow":   (43, "Sonoff Pow R2", 1, 1),
    "dual":  (0, "Shelly 2.5", 2, 2),
    "ch4":   (23, "Sonoff 4CH", 4, 0),
}

ARGS = None
DEV = None


class Device:
    def __init__(self, profile, mac):
        self.module, self.module_name, relays, self.channels = PROFILES[profile]
        self.mac = mac
        self.on = [i == 0 for i in range(relays)]
        self.power = [40.0 + 20 * i for i in range(self.channels)]
        self.total = [1.5 + i for i in range(self.channels)]   # kWh
        self.requests = []                                      # commands seen
        self.lock = threading.Lock()
        self.started = time.time()

    def key(self, n):
        # One relay: "POWER", several: "POWER1", "POWER2" ...
        return "POWER" if len(self.on) == 1 else "POWER%d" % n

    def sts(self):
        d = {"Time": time.strftime("%Y-%m-%dT%H:%M:%S"),
             "UptimeSec": int(time.time() - self.started), "Heap": 25}
        for i, on in enumerate(self.on):
            d[self.key(i + 1)] = "ON" if on else "OFF"
        d["Wifi"] = {"AP": 1, "SSId": "sim", "RSSI": 80, "Signal": -60}
        return d

    def sns(self):
        d = {"Time": time.strftime("%Y-%m-%dT%H:%M:%S")}
        if not self.channels:
            return d
        for i in range(self.channels):
            if self.on[i]:
                self.power[i] = max(1.0, self.power[i] + random.uniform(-2, 2))
                self.total[i] += self.power[i] / 3600000.0 * 5
        power = [round(p if self.on[i] else 0, 1) for i, p in enumerate(self.power)]
        current = [round(p / 230.0, 3) for p in power]
        factor = [0.9 if p else 0.0 for p in power]
        total = [round(t, 3) for t in self.total]
        one = self.channels == 1
        d["ENERGY"] = {
            "TotalStartTime": "2024-01-01T00:00:00",
            "Total": total[0] if one else total,
            "Yesterday": 0.5 if one else [0.5] * self.channels,
            "Today": 0.1 if one else [0.1] * self.channels,
            "Power": power[0] if one else power,
            "Factor": factor[0] if one else factor,
            "Voltage": 230,
            "Current": current[0] if one else current,
        }
        return d

    def status0(self):
        return {
            "Status": {"Module": self.module, "DeviceName": "Tasmota",
                       "FriendlyName": ["Tasmota"] + ["Tasmota%d" % (i + 2) for i in range(len(self.on) - 1)],
                       "Topic": "tasmota_%s" % self.mac[6:], "ButtonTopic": "0",
                       "Power": "".join("1" if o else "0" for o in reversed(self.on))},
            "StatusFWR": {"Version": "15.1.0(sim)", "BuildDateTime": "2025-10-11T13:00:08",
                          "Hardware": "ESP8266EX"},
            "StatusNET": {"Hostname": "tasmota-%s-0000" % self.mac[6:], "IPAddress": ARGS.bind,
                          "Mac": ":".join(self.mac[i:i + 2] for i in range(0, 12, 2)),
                          "Webserver": 2, "HTTP_API": 1},
            "StatusSNS": self.sns(),
            "StatusSTS": self.sts(),
        }

    def command(self, cmnd):
        words = cmnd.split()
        if not words:
            return {"Command": "Unknown"}
        name, arg = words[0].lower(), (words[1].lower() if len(words) > 1 else "")
        if name == "status":
            if arg == "0":
                return self.status0()
            if arg in ("8", "10"):
                return {"StatusSNS": self.sns()}
            if arg == "11":
                return {"StatusSTS": self.sts()}
            return {"Command": "Unknown"}
        if name.startswith("power"):
            num = name[5:] or "1"
            if not num.isdigit() or not 1 <= int(num) <= len(self.on):
                return {"Command": "Unknown"}
            i = int(num) - 1
            if arg in ("on", "1"):
                self.on[i] = True
            elif arg in ("off", "0"):
                self.on[i] = False
            elif arg in ("toggle", "2"):
                self.on[i] = not self.on[i]
            elif arg:
                return {"Command": "Error"}
            return {self.key(i + 1): "ON" if self.on[i] else "OFF"}
        return {"Command": "Unknown"}


class Handler(BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        if ARGS.verbose:
            super().log_message(fmt, *args)

    def reply(self, obj):
        body = json.dumps(obj).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        url = urlparse(self.path)
        q = {k: v[0] for k, v in parse_qs(url.query).items()}
        if url.path == "/sim/requests":  # test helper, not a Tasmota endpoint
            return self.reply({"requests": DEV.requests, "on": DEV.on})
        if url.path != "/cm":
            self.send_error(404)
            return
        if ARGS.password and (q.get("user") != "admin" or q.get("password") != ARGS.password):
            return self.reply({"WARNING": "Need user=<username>&password=<password>"})
        cmnd = q.get("cmnd", "")
        with DEV.lock:
            DEV.requests.append(cmnd)  # without the password
            return self.reply(DEV.command(cmnd))


class Server(ThreadingHTTPServer):
    def server_bind(self):
        # HTTPServer.server_bind() looks up the host name of the address
        # (socket.getfqdn), which can take many seconds on macOS. The name is
        # not used.
        socketserver.TCPServer.server_bind(self)
        self.server_name = ARGS.bind
        self.server_port = self.server_address[1]


def main():
    global ARGS, DEV
    ap = argparse.ArgumentParser(description="Tasmota HTTP API simulator")
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--bind", default="127.0.0.1")
    ap.add_argument("--profile", choices=sorted(PROFILES), default="pow")
    ap.add_argument("--mac", default=None, help="12 hex digits (default: random)")
    ap.add_argument("--password", default="")
    ap.add_argument("--verbose", action="store_true")
    ARGS = ap.parse_args()
    DEV = Device(ARGS.profile, (ARGS.mac or "AABBCC" + os.urandom(3).hex()).upper())
    srv = Server((ARGS.bind, ARGS.port), Handler)
    print("Simulating %s (%s, MAC %s) on %s:%d" % (ARGS.profile, DEV.module_name, DEV.mac,
                                                 ARGS.bind, srv.server_address[1]), flush=True)
    srv.serve_forever()


if __name__ == "__main__":
    main()
