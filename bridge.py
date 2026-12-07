#!/usr/bin/env python3
"""Most mezi Arduinem (USB) a Safari. Stačí Python 3, nic se neinstaluje.

Spuštění:  python3 bridge.py            (port se najde sám)
           python3 bridge.py /dev/cu.usbmodem1101
"""
import glob, json, os, re, select, sys, termios, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

PAGE = Path(__file__).with_name("index.html")
events = []          # [(id, řádek z Arduina)]
lock = threading.Lock()
serial_fd = None


def find_port():
    if len(sys.argv) > 1:
        return sys.argv[1]
    for pattern in ("/dev/cu.usbmodem*", "/dev/cu.usbserial*", "/dev/cu.wchusbserial*"):
        ports = sorted(glob.glob(pattern))
        if ports:
            return ports[0]
    return None


def open_serial(port):
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0                                                   # iflag
    attrs[1] = 0                                                   # oflag
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL        # cflag
    attrs[3] = 0                                                   # lflag
    attrs[4] = attrs[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    return fd


def add_event(line):
    with lock:
        events.append((events[-1][0] + 1 if events else 1, line))
        del events[:-50]


def serial_loop():
    global serial_fd
    while True:
        port = find_port()
        try:
            if not port:
                raise OSError("Arduino nenalezeno")
            serial_fd = open_serial(port)
            print("Připojeno:", port)
            buf = b""
            while True:
                select.select([serial_fd], [], [])
                data = os.read(serial_fd, 256)
                if not data:
                    raise OSError("Arduino odpojeno")
                buf += data
                while b"\n" in buf:
                    raw, buf = buf.split(b"\n", 1)
                    line = raw.decode("ascii", "ignore").strip()
                    if line:
                        print("Arduino:", line)
                        add_event(line)
        except (OSError, termios.error) as e:
            print("Sériový port:", e)
            if serial_fd is not None:
                os.close(serial_fd)
                serial_fd = None
            time.sleep(2)


class Handler(BaseHTTPRequestHandler):
    def reply(self, code, body=b"", ctype="text/plain"):
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/":
            self.reply(200, PAGE.read_bytes(), "text/html; charset=utf-8")
        elif self.path == "/events":
            with lock:
                data = {"connected": serial_fd is not None, "events": events[:]}
            self.reply(200, json.dumps(data).encode(), "application/json")
        else:
            self.reply(404)

    def do_POST(self):
        # vlastní hlavička = cizí web nemůže poslat "OK" na pozadí
        if self.path != "/cmd" or self.headers.get("X-RFID") != "1":
            return self.reply(403)
        cmd = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()
        if not re.fullmatch(r"PIN|NEW|ADD|REG|OK|DENY|WIPE|IDLE|CLEAR|CFG:[01]{3}", cmd) or serial_fd is None:
            return self.reply(400)
        os.write(serial_fd, (cmd + "\n").encode())
        self.reply(200)

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    threading.Thread(target=serial_loop, daemon=True).start()
    http_port = int(os.environ.get("HTTP_PORT", 8000))
    print(f"Otevři v Safari:  http://localhost:{http_port}")
    ThreadingHTTPServer(("127.0.0.1", http_port), Handler).serve_forever()
