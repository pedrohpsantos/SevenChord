"""SevenChord local, read-only live view. Run with the ESP-IDF Python interpreter."""

import argparse
import json
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ASSETS = Path(__file__).resolve().parent.parent / "web"


def parse_frame(raw: bytes) -> dict | None:
    fields = raw.split()
    if len(fields) != 12 or fields[0] != b"~V1":
        return None
    try:
        mode, chord, shift, minor, pitch, *notes = map(int, fields[1:])
    except ValueError:
        return None
    if not (0 <= mode <= 2 and -1 <= chord < 7 and -1 <= shift <= 1 and minor in (0, 1)):
        return None
    if any(n < -1 or n > 127 for n in [pitch, *notes]):
        return None
    return dict(status="live", mode=mode, chord=chord, shift=shift, minor=minor, pitch=pitch, notes=notes)


class Feed:
    def __init__(self) -> None:
        self.condition = threading.Condition()
        self.state = {"status": "waiting"}
        self.version = 0
        self.clients = 0

    def publish(self, state: dict) -> None:
        with self.condition:
            if self.state != state:
                self.state = state
                self.version += 1
                self.condition.notify_all()

    def listen(self, port: str) -> None:
        import serial

        while True:
            with self.condition:
                self.condition.wait_for(lambda: self.clients > 0)
            try:
                with serial.Serial(port=None, baudrate=115200, timeout=0.25) as device:
                    device.dtr = False
                    device.rts = False
                    device.port = port
                    device.open()
                    last = time.monotonic()
                    while self.clients:
                        frame = parse_frame(device.read_until(size=256))
                        if frame is not None:
                            self.publish(frame)
                            last = time.monotonic()
                        elif time.monotonic() - last > 2:
                            self.publish({"status": "waiting"})
            except (serial.SerialException, OSError):
                self.publish({"status": "offline"})
                time.sleep(1)
            else:
                self.publish({"status": "waiting"})


def serve(port: str, http_port: int) -> None:
    feed = Feed()

    class Handler(BaseHTTPRequestHandler):
        def do_GET(self) -> None:
            if self.path == "/events":
                self.send_response(200)
                self.send_header("Content-Type", "text/event-stream")
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                with feed.condition:
                    feed.clients += 1
                    feed.condition.notify_all()
                try:
                    version = -1
                    while True:
                        with feed.condition:
                            changed = feed.condition.wait_for(lambda seen=version: seen != feed.version, timeout=1)
                            version, state = feed.version, feed.state
                        line = f"data: {json.dumps(state)}\n\n" if changed else ": heartbeat\n\n"
                        self.wfile.write(line.encode())
                        self.wfile.flush()
                except OSError:
                    pass  # Browser closed the event stream.
                finally:
                    with feed.condition:
                        feed.clients -= 1
                return
            files = {
                "/": ("index.html", "text/html"),
                "/view.css": ("view.css", "text/css"),
                "/view.js": ("view.js", "application/javascript"),
            }
            if self.path not in files:
                self.send_error(404)
                return
            name, mime = files[self.path]
            content = (ASSETS / name).read_bytes()
            if name == "index.html":
                content = content.replace(b'<html lang="pt-BR">', b'<html lang="pt-BR" data-local-bridge>', 1)
            self.send_response(200)
            self.send_header("Content-Type", mime + "; charset=utf-8")
            self.send_header("Content-Length", str(len(content)))
            self.end_headers()
            self.wfile.write(content)

    with ThreadingHTTPServer(("127.0.0.1", http_port), Handler) as server:
        threading.Thread(target=feed.listen, args=(port,), daemon=True).start()
        print(f"SevenChord: http://127.0.0.1:{http_port} ({port})", flush=True)
        server.serve_forever()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="COM3")
    parser.add_argument("--http-port", type=int, default=8765)
    args = parser.parse_args()
    serve(args.port, args.http_port)
