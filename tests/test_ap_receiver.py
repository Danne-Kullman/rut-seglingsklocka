import importlib.util
import io
import logging
from pathlib import Path
import socket
import threading
import unittest

spec = importlib.util.spec_from_file_location("receiver", Path(__file__).resolve().parents[1] / "scripts/ap_debug_server.py")
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)

class ReceiverTests(unittest.TestCase):
    def setUp(self):
        self.log = io.StringIO()
        self.handler = logging.StreamHandler(self.log)
        m.logger.addHandler(self.handler)
        m.logger.setLevel(logging.INFO)
        self.server = m.Server(("127.0.0.1", 0), m.Receiver)
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.thread.join()
        m.logger.removeHandler(self.handler)
    def connect(self):
        return socket.create_connection(self.server.server_address, timeout=2)
    def test_fragmented_and_combined_commands(self):
        with self.connect() as c, c.makefile("rb") as f:
            c.sendall(b"AP_DEBUG COU")
            c.sendall(b"RSE +1\n")
            self.assertEqual(f.readline(), b"OK LOGGED\n")
            c.sendall(b"AP_DEBUG COURSE -1\nAP_DEBUG TACK PORT\nAP_DEBUG TACK STARBOARD\n")
            for _ in range(3):
                self.assertEqual(f.readline(), b"OK LOGGED\n")
        self.assertEqual(self.log.getvalue().count("COMMAND |"), 4)
    def test_simulated_status_across_connections(self):
        with self.connect() as c, c.makefile("rb") as f:
            c.sendall(b"AP STATUS\nAP_DEBUG ENGAGE\nAP_DEBUG MODE WIND\n")
            self.assertEqual(f.readline(), b"OK STATUS ON=0 MODE=0\n")
            self.assertEqual(f.readline(), b"OK LOGGED ON=1 MODE=0\n")
            self.assertEqual(f.readline(), b"OK LOGGED ON=1 MODE=1\n")
        with self.connect() as c, c.makefile("rb") as f:
            c.sendall(b"AP STATUS\nAP_DEBUG STANDBY\nAP_DEBUG MODE COMPASS\n")
            self.assertEqual(f.readline(), b"OK STATUS ON=1 MODE=1\n")
            self.assertEqual(f.readline(), b"OK LOGGED ON=0 MODE=1\n")
            self.assertEqual(f.readline(), b"OK LOGGED ON=0 MODE=0\n")

    def test_live_command_is_rejected(self):
        with self.connect() as c, c.makefile("rb") as f:
            c.sendall(b"AP ENGAGE\nAP STATUS\n")
            self.assertEqual(f.readline(), b"ERROR unknown command\n")
            self.assertEqual(f.readline(), b"OK STATUS ON=0 MODE=0\n")
        self.assertNotIn("COMMAND |", self.log.getvalue())

    def test_unknown(self):
        with self.connect() as c, c.makefile("rb") as f:
            c.sendall(b"BAD\n")
            self.assertEqual(f.readline(), b"ERROR unknown command\n")
        self.assertNotIn("COMMAND |", self.log.getvalue())
    def test_oversized(self):
        with self.connect() as c, c.makefile("rb") as f:
            c.sendall(b"x" * 257)
            self.assertEqual(f.readline(), b"ERROR invalid frame\n")
    def test_incomplete(self):
        with self.connect() as c, c.makefile("rb") as f:
            c.sendall(b"AP_DEBUG COURSE +1")
            c.shutdown(socket.SHUT_WR)
            self.assertEqual(f.readline(), b"ERROR invalid frame\n")
        self.assertNotIn("COMMAND |", self.log.getvalue())

if __name__ == "__main__":
    unittest.main()
