#!/usr/bin/env python3
"""BrakeLab live dashboard server (Python 3 standard library only).

Two jobs in one small program:
  1. TCP listener: telemd (on QNX or Linux) connects here and sends one JSON
     object per line, 50 times a second.
  2. Web server: serves host/dashboard.html plus a tiny JSON API the page polls.

Run it on the HOST machine (your Ubuntu laptop/VM), not on QNX:
    python3 host/dash_server.py                      # TCP 5555, web 8080, all interfaces
    python3 host/dash_server.py --tcp-port 5555 --http-port 8080 --bind 0.0.0.0
Then open http://localhost:8080 in a browser.

Environment variables do the same as the flags:
    BRAKELAB_DASH_BIND, BRAKELAB_DASH_TCP_PORT, BRAKELAB_DASH_HTTP_PORT

Why bind 0.0.0.0? The QNX QEMU image uses a bridged network (virbr0), so the
VM reaches the host at the bridge IP (usually 192.168.122.1), not localhost.
Listening on all interfaces makes both the Linux dev build and the VM work.

API (all GET, JSON):
    /api/status              connection state, sample count, latest sample
    /api/samples?since=N     samples with seq > N (max 1500 per call)
    /api/runs                completed panic stops (one row per stop)
"""
import argparse
import json
import os
import socketserver
import threading
import time
from collections import deque
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
DASH_FILE = os.path.join(HERE, "dashboard.html")
SURFACES = {0: "dry", 1: "wet", 2: "ice"}
LOST_FRACTION = 0.10   # same rule as `ctl run`: ABS "lost" if fail-safe >10% of the stop


class Store:
    """Thread-safe ring buffer of samples plus panic-stop detection."""

    def __init__(self, maxlen=6000):
        self.lock = threading.Lock()
        self.samples = deque(maxlen=maxlen)
        self.seq = 0
        self.runs = []
        self.clients = 0
        self.bad_lines = 0
        self.started = time.time()
        self.last_rx = 0.0
        self._run = None           # the stop in progress, if any
        self._prev_braking = 0

    def add(self, s):
        with self.lock:
            self.seq += 1
            s["seq"] = self.seq
            s["rx"] = time.time()
            self.last_rx = s["rx"]
            self.samples.append(s)
            self._track_run(s)

    def _track_run(self, s):
        braking = int(s.get("braking", 1 if s.get("pedal", 0) > 0 else 0))
        if braking and not self._prev_braking and s.get("v", 0) > 0.5:
            self._run = {"surface": SURFACES.get(s.get("surface"), "?"),
                         "start_kmh": round(s.get("v", 0) * 3.6, 1),
                         "t0": s.get("t", 0), "n": 0, "failsafe_n": 0,
                         "misses0": s.get("misses", 0)}
        r = self._run
        if r is not None:
            if braking:
                r["n"] += 1
                r["failsafe_n"] += int(s.get("failsafe", 0))
            # The stop is complete when the car is stopped with a stop distance.
            # `ctl run` releases the pedal right after the stop, so the first
            # sample showing it may already have braking == 0.
            if s.get("stopped") and s.get("stop_dist", -1) >= 0 and r["n"] > 0:
                frac = r["failsafe_n"] / max(r["n"], 1)
                self.runs.append({
                    "n": len(self.runs) + 1,
                    "surface": r["surface"],
                    "start_kmh": r["start_kmh"],
                    "stop_dist": round(s["stop_dist"], 2),
                    "time_s": round(s.get("t", 0) - r["t0"], 2),
                    "abs": "LOST (fail-safe)" if frac > LOST_FRACTION else "ON",
                    "failsafe_pct": round(100 * frac, 1),
                    "new_misses": max(0, s.get("misses", 0) - r["misses0"]),
                    "wall_time": time.strftime("%H:%M:%S"),
                })
                self._run = None
            elif not braking:                    # pedal released before stopping: discard
                self._run = None
        self._prev_braking = braking

    def since(self, n, limit=1500):
        with self.lock:
            out = [s for s in self.samples if s["seq"] > n]
            return self.seq, out[-limit:]

    def status(self):
        with self.lock:
            last = self.samples[-1] if self.samples else None
            return {"clients": self.clients,
                    "receiving": bool(last) and time.time() - self.last_rx < 1.0,
                    "samples_total": self.seq,
                    "bad_lines": self.bad_lines,
                    "runs": len(self.runs),
                    "uptime_s": round(time.time() - self.started, 1),
                    "last": last}


STORE = Store()


class TelemHandler(socketserver.StreamRequestHandler):
    """One telemd connection: read newline-delimited JSON until it closes."""

    def handle(self):
        with STORE.lock:
            STORE.clients += 1
        print(f"[dash] telemd connected from {self.client_address[0]}", flush=True)
        try:
            for raw in self.rfile:
                line = raw.strip()
                if not line:
                    continue
                try:
                    obj = json.loads(line)
                    if not isinstance(obj, dict):
                        raise ValueError
                except ValueError:
                    with STORE.lock:
                        STORE.bad_lines += 1     # e.g. a line cut by a dropped sample
                    continue
                STORE.add(obj)
        finally:
            with STORE.lock:
                STORE.clients -= 1
            print(f"[dash] telemd disconnected ({self.client_address[0]})", flush=True)


class TelemServer(socketserver.ThreadingMixIn, socketserver.TCPServer):
    allow_reuse_address = True
    daemon_threads = True


class WebHandler(BaseHTTPRequestHandler):
    def _send(self, code, body, ctype):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def _json(self, obj):
        self._send(200, json.dumps(obj).encode(), "application/json")

    def do_GET(self):
        u = urlparse(self.path)
        if u.path in ("/", "/dashboard.html"):
            try:
                with open(DASH_FILE, "rb") as f:
                    self._send(200, f.read(), "text/html; charset=utf-8")
            except OSError:
                self._send(500, b"dashboard.html missing", "text/plain")
        elif u.path == "/api/status":
            self._json(STORE.status())
        elif u.path == "/api/samples":
            try:
                n = int(parse_qs(u.query).get("since", ["0"])[0])
            except ValueError:
                n = 0
            seq, out = STORE.since(n)
            self._json({"seq": seq, "samples": out})
        elif u.path == "/api/runs":
            with STORE.lock:
                self._json({"runs": list(STORE.runs)})
        else:
            self._send(404, b"not found", "text/plain")

    def log_message(self, fmt, *args):   # keep the console quiet (polling is noisy)
        pass


def main():
    ap = argparse.ArgumentParser(description="BrakeLab live dashboard server")
    ap.add_argument("--bind", default=os.environ.get("BRAKELAB_DASH_BIND", "0.0.0.0"))
    ap.add_argument("--tcp-port", type=int, default=int(os.environ.get("BRAKELAB_DASH_TCP_PORT", "5555")))
    ap.add_argument("--http-port", type=int, default=int(os.environ.get("BRAKELAB_DASH_HTTP_PORT", "8080")))
    a = ap.parse_args()

    tcp = TelemServer((a.bind, a.tcp_port), TelemHandler)
    web = ThreadingHTTPServer((a.bind, a.http_port), WebHandler)
    web.daemon_threads = True
    threading.Thread(target=tcp.serve_forever, daemon=True).start()
    print(f"[dash] waiting for telemd on tcp {a.bind}:{a.tcp_port}", flush=True)
    print(f"[dash] dashboard at http://localhost:{a.http_port}/  (Ctrl+C to stop)", flush=True)
    try:
        web.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        tcp.shutdown()
        web.server_close()


if __name__ == "__main__":
    main()
