"""Run the WinINet console smoke test against a disposable local HTTP server."""
import http.server
import json
import socket
import subprocess
import sys
import threading
import time


class Fixture(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"

    def log_message(self, *args):
        pass

    def do_POST(self):
        data = self.rfile.read(int(self.headers.get("Content-Length", "0")))
        try:
            request = json.loads(data.decode("utf-8"))
            assert request["stream"] is False
            assert request["model"] == "connector-demo"
            assert request["messages"] == [
                {"role": "user", "content": 'test "message"\n'}
            ]
            assert self.headers.get("Content-Type") == "application/json; charset=utf-8"
        except (AssertionError, KeyError, ValueError):
            self.send_response(400)
            self.end_headers()
            self.wfile.write(b'{"error":{"message":"Invalid fixture request"}}')
            return

        if self.path == "/ok?echo=1":
            content = 'Plain text.\n<markup stays literal> "quoted" caf\u00e9 \u2603'
            response = json.dumps(
                {"choices": [{"message": {"content": content}}]},
                ensure_ascii=False,
            ).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(response)))
            self.end_headers()
            for start in range(0, len(response), 7):
                self.wfile.write(response[start:start + 7])
                self.wfile.flush()
                time.sleep(0.002)
            return

        if self.path == "/chunked":
            response = json.dumps({
                "choices": [{"message": {"content": "chunked reply\nsecond line"}}]
            }).encode("utf-8")
            self.protocol_version = "HTTP/1.1"
            self.send_response(200)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Transfer-Encoding", "chunked")
            self.send_header("Connection", "close")
            self.end_headers()
            for start in range(0, len(response), 5):
                chunk = response[start:start + 5]
                self.wfile.write(("%x\r\n" % len(chunk)).encode("ascii"))
                self.wfile.write(chunk + b"\r\n")
                self.wfile.flush()
            self.wfile.write(b"0\r\n\r\n")
            self.wfile.flush()
            return

        if self.path == "/error":
            status, response = 400, b'{"error":{"message":"Bridge says no"}}'
        elif self.path == "/malformed":
            status, response = 200, b'{"choices":'
        elif self.path == "/redirect":
            self.send_response(302)
            self.send_header("Location", "/ok?echo=1")
            self.send_header("Content-Length", "0")
            self.end_headers()
            return
        elif self.path in ("/large", "/large-stream"):
            status, response = 200, b"x" * (1024 * 1024 + 1)
        elif self.path == "/incomplete":
            response = b'{"choices":[{"message":{"content":"partial"}}]}'
            self.send_response(200)
            self.send_header("Content-Length", str(len(response) + 20))
            self.end_headers()
            self.wfile.write(response)
            self.wfile.flush()
            self.connection.shutdown(socket.SHUT_WR)
            return
        else:
            status, response = 404, b'{"error":{"message":"Unexpected fixture path"}}'

        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        if self.path != "/large-stream":
            self.send_header("Content-Length", str(len(response)))
        self.end_headers()
        try:
            self.wfile.write(response)
        except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
            pass


def main():
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python run_http_chat_tests.py path/to/http_chat_tests.exe")
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Fixture)
    worker = threading.Thread(target=server.serve_forever, daemon=True)
    worker.start()
    try:
        result = subprocess.run(
            [sys.argv[1], "http://127.0.0.1:%d" % server.server_address[1]],
            timeout=45,
            check=False,
        )
        return result.returncode
    finally:
        server.shutdown()
        server.server_close()
        worker.join()


if __name__ == "__main__":
    raise SystemExit(main())
