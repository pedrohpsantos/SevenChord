r"""SevenChord local live view bridge (SSE telemetry + validated jingle control).

Run with the ESP-IDF Python interpreter (`.\scripts\dev.ps1 live-view -Port COM3`).
"""

from __future__ import annotations

import argparse
import json
import queue
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any

ASSETS = Path(__file__).resolve().parent.parent / "web"
MAX_JINGLE_SONGS = 1
MAX_CMD_BODY_BYTES = 128


def parse_frame(raw: bytes) -> dict[str, Any] | None:
    fields = raw.split()
    if len(fields) not in (12, 14) or fields[0] != b"~V1":
        return None
    try:
        nums = [int(f) for f in fields[1:]]
    except ValueError:
        return None
    mode, chord, shift, minor, pitch = nums[:5]
    notes = nums[5:11]
    jingle = nums[11] if len(nums) == 13 else -1
    repeat = nums[12] if len(nums) == 13 else 0
    if not (0 <= mode <= 2 and -1 <= chord < 7 and -1 <= shift <= 1 and minor in (0, 1)):
        return None
    if any(n < -1 or n > 127 for n in [pitch, *notes]):
        return None
    if not (-1 <= jingle <= 8 and repeat in (0, 1)):
        return None
    return dict(
        status="live",
        mode=mode,
        chord=chord,
        shift=shift,
        minor=minor,
        pitch=pitch,
        notes=notes,
        jingle=jingle,
        repeat=repeat,
    )


def format_jingle_command(payload: Any) -> bytes | None:
    """Validate a JSON jingle command from the browser and encode its USB wire line."""
    if not isinstance(payload, dict):
        return None
    action = payload.get("action")
    repeat = payload.get("repeat")
    if not isinstance(repeat, bool):
        return None
    rep = 1 if repeat else 0
    if action == "repeat":
        return f"~R {rep}\n".encode("ascii")
    if action == "stop":
        return f"~J -1 {rep}\n".encode("ascii")
    if action == "play":
        song = payload.get("song")
        if isinstance(song, bool) or not isinstance(song, int) or not (0 <= song < MAX_JINGLE_SONGS):
            return None
        return f"~J {song} {rep}\n".encode("ascii")
    return None


def is_allowed_origin(origin: str | None, http_port: int) -> bool:
    """Allow same-origin loopback requests only (prevents cross-site local bridge control)."""
    if origin is None:
        return True
    return origin in (f"http://127.0.0.1:{http_port}", f"http://localhost:{http_port}")


class Feed:
    def __init__(self) -> None:
        self.condition = threading.Condition()
        self.state: dict[str, Any] = {"status": "waiting"}
        self.version = 0
        self.clients = 0
        self.tx_queue: queue.SimpleQueue[bytes] = queue.SimpleQueue()

    def publish(self, state: dict[str, Any]) -> None:
        with self.condition:
            if self.state != state:
                self.state = state
                self.version += 1
                self.condition.notify_all()

    def enqueue(self, wire: bytes) -> None:
        self.tx_queue.put(wire)

    def listen(self, port: str) -> None:
        import serial

        while True:
            with self.condition:
                self.condition.wait_for(lambda: self.clients > 0)
            try:
                with serial.Serial(port=None, baudrate=115200, timeout=0.05) as device:
                    device.dtr = False
                    device.rts = False
                    device.port = port
                    device.open()
                    last = time.monotonic()
                    while self.clients:
                        while True:
                            try:
                                wire = self.tx_queue.get_nowait()
                            except queue.Empty:
                                break
                            device.write(wire)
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
        def _send_json(self, code: int, body: dict[str, Any]) -> None:
            raw = json.dumps(body).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(raw)))
            self.end_headers()
            self.wfile.write(raw)

        def do_POST(self) -> None:
            if self.path != "/jingle":
                self.send_error(404)
                return
            if not is_allowed_origin(self.headers.get("Origin"), http_port):
                self._send_json(403, {"ok": False, "error": "forbidden origin"})
                return
            try:
                length = int(self.headers.get("Content-Length", "0"))
            except ValueError:
                self._send_json(400, {"ok": False, "error": "invalid length"})
                return
            if length <= 0 or length > MAX_CMD_BODY_BYTES:
                self._send_json(400, {"ok": False, "error": "body out of range"})
                return
            try:
                payload = json.loads(self.rfile.read(length).decode("utf-8"))
            except (UnicodeDecodeError, json.JSONDecodeError):
                self._send_json(400, {"ok": False, "error": "invalid json"})
                return
            wire = format_jingle_command(payload)
            if wire is None:
                self._send_json(400, {"ok": False, "error": "invalid jingle command"})
                return
            feed.enqueue(wire)
            self._send_json(200, {"ok": True})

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
                "/protocol.js": ("protocol.js", "application/javascript"),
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
