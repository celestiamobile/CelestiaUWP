"""Run the native script_http test client against a loopback-only fixture."""

import gzip
import socket
import subprocess
import sys
import threading
import time
import zlib
from http.server import BaseHTTPRequestHandler, HTTPServer, ThreadingHTTPServer


class Fixture(BaseHTTPRequestHandler):
    def reply(self, status, fields=(), body=b""):
        self.send_response(status)
        for name, value in fields:
            self.send_header(name, value)
        self.end_headers()
        if body:
            self.wfile.write(body)

    def do_PATCH(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        if self.path == "/redirect":
            self.reply(307, [("Location", "echo"), ("Set-Cookie", "ambient=1")])
        elif (
            self.path == "/echo"
            and self.headers["X-Script"] == "yes"
            and not any(self.headers[name] for name in ("Cookie", "Authorization", "Proxy-Authorization"))
        ):
            self.reply(418, [("X-Duplicate", "yes")] * 2, body)
        else:
            self.reply(400)

    def do_GET(self):
        if self.path == "/?q=a@b%2Fc" or self.path.startswith("/pad/"):
            self.reply(200, body=self.path.encode("ascii"))
        elif self.path == "/query-redirect":
            self.reply(302, [("Location", f"//127.0.0.1:{self.server.server_port}?q=a@b%2Fc#ignore")])
        elif self.path == "/zero-port":
            self.reply(302, [("Location", "//127.0.0.1:0/forbidden")])
        elif self.path == "/long-location":
            self.reply(302, [("Location", "/" + "a" * 2048)])
        elif self.path == "/long-combined":
            base = f"http://127.0.0.1:{self.server.server_port}"
            self.reply(302, [("Location", "/" + "a" * (2048 - len(base)))])
        elif self.path == "/loop":
            self.reply(302, [("Location", "/loop")])
        elif self.path == "/cross":
            self.reply(302, [("Location", f"http://localhost:{self.server.server_port}/forbidden")])
        elif self.path == "/userinfo":
            self.reply(302, [("Location", f"//user@127.0.0.1:{self.server.server_port}/forbidden")])
        elif self.path == "/many":
            self.reply(200, [("X-N", "v")] * 257)
        elif self.path == "/wide":
            self.reply(200, [("X-Wide", "v" * 65536)])
        elif self.path == "/compressed":
            body = gzip.compress(b"12345678")
            self.reply(200, [("Content-Encoding", "gzip"), ("Content-Length", str(len(body)))], body)
        elif self.path == "/download-redirect":
            self.reply(302, [("Location", "/download-large")], b"not part of the file")
        elif self.path == "/download-large":
            body = gzip.compress(b"\0x" * (512 * 1024 + 1))
            self.reply(200, [("Content-Encoding", "gzip"), ("Content-Length", str(len(body)))], body)
        elif self.path == "/download-error":
            self.reply(404, [("Content-Length", "8")], b"not here")
        elif self.path == "/download-oversize":
            self.reply(200, [("Content-Length", str(64 * 1024 * 1024 + 1))])
        elif self.path == "/deflate":
            body = zlib.compress(b"12345678")
            self.reply(200, [("Content-Encoding", "deflate"), ("Content-Length", str(len(body)))], body)
        elif self.path == "/unknown-coding":
            self.reply(404, [("Content-Encoding", "test-coding")], b"not decoded")
        elif self.path == "/stacked-coding":
            self.reply(200, [("Content-Encoding", "gzip, test-coding")], b"not decoded")
        elif self.path == "/duplicate-coding":
            self.reply(200, [("Content-Encoding", "identity"), ("Content-Encoding", "test-coding")], b"not decoded")
        elif self.path == "/not-modified":
            self.reply(304, [("Content-Encoding", "test-coding"), ("Content-Length", "20")])
        elif self.path in ("/fixed", "/truncated"):
            self.reply(200, [("Content-Encoding", "Identity"), ("Content-Length", "8")],
                       b"12345678" if self.path == "/fixed" else b"123")
        elif self.path == "/chunked":
            self.protocol_version = "HTTP/1.1"
            self.reply(200, [("Transfer-Encoding", "chunked")], b"3\r\n123\r\n5\r\n45678\r\n0\r\n\r\n")
        elif self.path in ("/transfer-list", "/transfer-fields"):
            self.protocol_version = "HTTP/1.1"
            codings = ["gzip, chunked"] if self.path == "/transfer-list" else ["gzip", "chunked"]
            data = gzip.compress(b"coded")
            self.reply(200, [("Transfer-Encoding", v) for v in codings],
                       f"{len(data):x}\r\n".encode("ascii") + data + b"\r\n0\r\n\r\n")
        elif self.path == "/reset-payload":
            self.protocol_version = "HTTP/1.1"
            self.reply(205, [("Transfer-Encoding", "chunked")], b"1\r\nx\r\n0\r\n\r\n")
        elif self.path == "/reset-empty":
            self.reply(205, [("Content-Length", "0")])
        elif self.path == "/reset-nonzero":
            self.reply(205, [("Content-Length", "1")], b"x")
        elif self.path == "/reset-chunked-empty":
            self.protocol_version = "HTTP/1.1"
            self.reply(205, [("Transfer-Encoding", "chunked")], b"0\r\n\r\n")
        elif self.path == "/slow":
            self.reply(200, [("Content-Length", "1")])
            time.sleep(3)
            try:
                self.wfile.write(b"x")
            except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
                pass  # The short-deadline and cancelled clients may already be gone.
        else:
            self.server.forbidden.set()
            self.reply(403)

    def do_HEAD(self):
        if self.path == "/metadata":
            self.reply(200, [("Content-Encoding", "test-coding"), ("Content-Length", "20")])
        else:
            self.reply(404)


class SerialRedirect(Fixture):
    def do_GET(self):
        if self.path == "/final":
            self.reply(200 if self.server.abandoned else 409, body=b"done")
        elif self.path == "/redirect":
            block = b"x" * 32768
            blocks = 1024
            self.connection.setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, len(block))
            self.connection.settimeout(5)
            self.reply(302, [("Location", "/final"), ("Content-Length", str(blocks * len(block)))])
            try:
                for _ in range(blocks):
                    self.wfile.write(block)
            except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
                self.server.abandoned = True
            except socket.timeout:
                pass  # The client held the unread body open.
        else:
            self.reply(404)


if __name__ == "__main__":
    with ThreadingHTTPServer(("127.0.0.1", 0), Fixture) as server:
        server.forbidden = threading.Event()
        thread = threading.Thread(target=server.serve_forever)
        thread.start()
        try:
            client = [sys.argv[1], f"http://127.0.0.1:{server.server_port}"]
            subprocess.run(client, check=True, timeout=60)
            for mode in ("legacy", "denied", "legacy-failure", "drain", "handles"):
                subprocess.run([*client, mode], check=True, timeout=20)
            if server.forbidden.is_set():
                raise RuntimeError("an unsafe URL reached the server")
        finally:
            server.shutdown()
            thread.join()
    # This server cannot accept /final while its redirect body is being written.
    with HTTPServer(("127.0.0.1", 0), SerialRedirect) as server:
        server.abandoned = False
        thread = threading.Thread(target=server.serve_forever)
        thread.start()
        try:
            subprocess.run([sys.argv[1], f"http://127.0.0.1:{server.server_port}", "serial-redirect"],
                           check=True, timeout=10)
        finally:
            server.shutdown()
            thread.join()
