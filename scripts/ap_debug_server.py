#!/usr/bin/env python3
"""Log watch commands and simulate AP status in memory."""
import argparse
import logging
from logging.handlers import RotatingFileHandler
from pathlib import Path
import socketserver
from threading import Lock

COMMANDS = {
    'AP_DEBUG COURSE +1', 'AP_DEBUG COURSE -1',
    'AP_DEBUG TACK PORT', 'AP_DEBUG TACK STARBOARD',
}
STATE_COMMANDS = {
    'AP_DEBUG ENGAGE': {'on': 1},
    'AP_DEBUG STANDBY': {'on': 0},
    'AP_DEBUG MODE COMPASS': {'mode': 0},
    'AP_DEBUG MODE WIND': {'mode': 1},
}
logger = logging.getLogger('ap-debug')

class Receiver(socketserver.StreamRequestHandler):
    def handle(self):
        peer = f'{self.client_address[0]}:{self.client_address[1]}'
        self.request.settimeout(30)
        logger.info('CONNECTED | %s', peer)
        try:
            while True:
                raw = self.rfile.readline(257)
                if not raw:
                    break
                if len(raw) > 256 or not raw.endswith(b'\n'):
                    logger.warning('INVALID_FRAME | %s', peer)
                    self.wfile.write(b'ERROR invalid frame\n')
                    break
                command = raw.decode('utf-8', errors='replace').strip()
                if command in COMMANDS:
                    logger.info('COMMAND | %s | %s', peer, command)
                    self.wfile.write(b'OK LOGGED\n')
                elif command in STATE_COMMANDS:
                    logger.info('COMMAND | %s | %s', peer, command)
                    self.wfile.write(self.server.status_reply('OK LOGGED', **STATE_COMMANDS[command]))
                elif command == 'AP STATUS':
                    logger.debug('STATUS | %s', peer)
                    self.wfile.write(self.server.status_reply('OK STATUS'))
                else:
                    logger.warning('UNKNOWN | %s | %r', peer, command)
                    self.wfile.write(b'ERROR unknown command\n')
        except OSError as error:
            logger.info('CONNECTION_END | %s | %s', peer, error)
        finally:
            logger.info('DISCONNECTED | %s', peer)

class Server(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True

    def __init__(self, server_address, handler_class):
        self._lock = Lock()
        self._on = 0
        self._mode = 0
        super().__init__(server_address, handler_class)

    def status_reply(self, prefix, *, on=None, mode=None):
        with self._lock:
            if on is not None:
                self._on = on
            if mode is not None:
                self._mode = mode
            return f'{prefix} ON={self._on} MODE={self._mode}\n'.encode('ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--host', default='0.0.0.0')
    parser.add_argument('--port', type=int, default=10111)
    parser.add_argument('--log', type=Path,
                        default=Path(__file__).resolve().parent / 'ap_commands.log')
    args = parser.parse_args()
    logger.setLevel(logging.INFO)
    formatter = logging.Formatter('%(asctime)s | %(message)s', '%Y-%m-%d %H:%M:%S')
    for handler in (RotatingFileHandler(args.log, maxBytes=5_000_000,
                                        backupCount=3, encoding='utf-8'),
                    logging.StreamHandler()):
        handler.setFormatter(formatter)
        logger.addHandler(handler)
    with Server((args.host, args.port), Receiver) as server:
        logger.info('START | TCP %s:%s | log=%s', args.host, args.port, args.log)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            logger.info('STOP')

if __name__ == '__main__':
    main()
