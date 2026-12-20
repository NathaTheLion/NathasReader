#!/usr/bin/env python3
"""Local HTTPS fixture server for AUDIT19 real-behavior tests."""
import ssl
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

cert, key, stats_path, port_path, jpeg_path = sys.argv[1:6]
JPEG = Path(jpeg_path).read_bytes()
stats_lock = threading.Lock()
request_counts = {}


def log_request_path(path):
    with stats_lock:
        request_counts[path] = request_counts.get(path, 0) + 1
        count = request_counts[path]
        with open(stats_path, "a", encoding="utf-8") as f:
            f.write(path + "\n")
        return count


class Handler(BaseHTTPRequestHandler):
    def handle(self):
        try:
            super().handle()
        except (BrokenPipeError, ConnectionResetError):
            pass  # Expected when the client enforces its deadline.

    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        pass

    def send_bytes(self, body, status=200, content_type="application/octet-stream"):
        try:
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            self.wfile.flush()
        except (BrokenPipeError, ConnectionResetError, OSError):
            self.close_connection = True

    def do_GET(self):
        path = urlsplit(self.path).path
        count = log_request_path(path)
        if path.startswith("/chapter/"):
            name = path[len("/chapter/"):]
            if name=="stall20":
                time.sleep(12)
            elif "timeout" in name:
                time.sleep(0.35)
            elif "slowindex" in name:
                time.sleep(0.6)
            elif "late" in name and count == 1:
                # A deliberately late prediction response: the session times
                # out, falls back to a fresh request, and the stale reply must
                # not overwrite the newer result.
                time.sleep(4.0)
            count = 3 if name.startswith("three") else 4
            base = "https://" + self.headers.get("Host", "127.0.0.1")
            imgs = "".join(
                '<img class="js-page" src="%s/img/%s/p%d.jpg">' % (base, name, i)
                for i in range(1, count + 1)
            )
            body = ("<html><body>%s</body></html>" % imgs).encode("ascii")
            if "trickle" in name:
                self.send_response(200)
                self.send_header("Content-Type", "text/html")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                half = max(1, (len(body) + 3) // 4)
                for off in range(0, len(body), half):
                    try:
                        self.wfile.write(body[off:off + half])
                        self.wfile.flush()
                    except (BrokenPipeError, ConnectionResetError, OSError):
                        self.close_connection = True
                        return
                    time.sleep(0.72 if "partialindex" in name else 0.08)
                return
            self.send_bytes(body, 200, "text/html")
            return

        if path.startswith("/img/"):
            rest = path[len("/img/"):]
            chapter = rest.split("/", 1)[0]
            if "bad" in chapter:
                self.send_bytes(b"this is not a jpeg or png at all", 200, "image/jpeg")
                return
            if "error" in chapter:
                self.send_bytes(b"missing", 404, "text/plain")
                return
            if "interrupt" in chapter or ("retryonce" in chapter and count == 1):
                partial = JPEG[: max(1, len(JPEG) // 2)]
                try:
                    self.send_response(200)
                    self.send_header("Content-Type", "image/jpeg")
                    self.send_header("Content-Length", str(len(JPEG) + 100))
                    self.end_headers()
                    self.wfile.write(partial)
                    self.wfile.flush()
                except (BrokenPipeError, ConnectionResetError, OSError):
                    pass
                self.close_connection = True
                return
            if "trickle" in chapter:
                try:
                    self.send_response(200)
                    self.send_header("Content-Type", "image/jpeg")
                    self.send_header("Content-Length", str(len(JPEG)))
                    self.end_headers()
                    chunks = 6
                    step = max(1, (len(JPEG) + chunks - 1) // chunks)
                    for off in range(0, len(JPEG), step):
                        self.wfile.write(JPEG[off:off + step])
                        self.wfile.flush()
                        time.sleep(0.09)
                except (BrokenPipeError, ConnectionResetError, OSError):
                    self.close_connection = True
                return
            if "slow" in chapter:
                time.sleep(0.5)
            self.send_bytes(JPEG, 200, "image/jpeg")
            return

        self.send_bytes(b"not found", 404, "text/plain")


class Server(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True


httpd = Server(("127.0.0.1", 0), Handler)
ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
ctx.load_cert_chain(cert, key)
httpd.socket = ctx.wrap_socket(httpd.socket, server_side=True)
Path(port_path).write_text(str(httpd.server_address[1]), encoding="utf-8")
try:
    httpd.serve_forever()
except KeyboardInterrupt:
    pass
finally:
    httpd.server_close()
