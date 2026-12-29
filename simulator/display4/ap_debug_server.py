#!/usr/bin/env python3
"""Watch AP debug server. Run python3 ap_debug_server.py --port 10111.
Logs commands and simulates state. No CAN or physical autopilot output.
"""
import argparse, logging, socketserver, threading

COMMANDS = {"COURSE +1", "COURSE -1", "TACK PORT", "TACK STARBOARD",
            "ENGAGE", "STANDBY", "MODE COMPASS", "MODE WIND", "STATUS"}

# In-memory simulation only.
STATE = {"on": 0, "mode": 0}   # on: 0 standby, 1 auto | mode: 0 compass, 1 wind
LOCK = threading.Lock()

def status():
    return "ON=%d MODE=%d" % (STATE["on"], STATE["mode"])

class Handler(socketserver.StreamRequestHandler):
    def handle(self):
        self.request.settimeout(2)
        try:
            line = self.rfile.readline(80).decode("ascii", "replace").strip()
        except OSError:
            return
        reply = self.process(line)
        logging.info("%s: '%s' -> %s", self.client_address[0], line, reply)
        try:
            self.wfile.write((reply + "\n").encode())
        except OSError:
            pass

    @staticmethod
    def process(line):
        p = line.split()
        if len(p) < 2 or p[0] not in ("AP", "AP_DEBUG"):
            return "ERR SYNTAX"
        if " ".join(p[1:]) not in COMMANDS:
            return "ERR UNKNOWN"
        cmd = " ".join(p[1:])
        with LOCK:
            if cmd == "STATUS":                  # read-only with either prefix
                return "OK STATUS " + status()
            if p[0] == "AP":
                return "ERR NOT_LIVE"
            if cmd == "ENGAGE": STATE["on"] = 1
            elif cmd == "STANDBY": STATE["on"] = 0
            elif cmd == "MODE COMPASS": STATE["mode"] = 0
            elif cmd == "MODE WIND": STATE["mode"] = 1
            return "OK LOGGED " + status()

class Server(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=10111)
    a = ap.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s")
    logging.info("Listening on %d (logging only)", a.port)
    Server(("0.0.0.0", a.port), Handler).serve_forever()
