"""Run the native MFC chat-view test against isolated conversation fixtures."""
import http.server
import json
import subprocess
import sys
import threading
import time

FIRST_MESSAGE = "first line\r\nsecond line"
FIRST_REPLY = 'Literal <b>reply</b>\n"quoted" caf\u00e9'
FIRST_TURN = [{"role": "user", "content": FIRST_MESSAGE},
              {"role": "assistant", "content": FIRST_REPLY}]
SECOND_TURN = FIRST_TURN + [{"role": "user", "content": "second turn"},
                            {"role": "assistant", "content": "Second answer."}]
CASES = {
    "/first": ([{"role": "user", "content": FIRST_MESSAGE}], 200, FIRST_REPLY),
    "/second": (FIRST_TURN + [{"role": "user", "content": "second turn"}],
                200, "Second answer."),
    "/failure": (SECOND_TURN + [{"role": "user", "content": "please fail"}],
                 400, "fixture refused"),
    "/retry": (SECOND_TURN + [{"role": "user", "content": "retry after failure"}],
               200, "Retry worked."),
    "/fresh": ([{"role": "user", "content": "fresh"}], 200, "Fresh answer."),
    "/delay": ([{"role": "user", "content": "close during reply"}], 200, "Delayed answer."),
}


class Fixture(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"
    seen = []
    failures = []
    delayed_done = threading.Event()

    def log_message(self, *args):
        pass

    def do_POST(self):
        try:
            body = self.rfile.read(int(self.headers["Content-Length"]))
            request = json.loads(body.decode("utf-8"))
            expected, status, content = CASES[self.path]
            assert request == {"model": "connector-demo", "stream": False, "messages": expected}
            Fixture.seen.append(self.path)
        except (AssertionError, KeyError, ValueError) as error:
            Fixture.failures.append("Unexpected request to %s: %s" % (self.path, error))
            status, content = 500, "The view sent unexpected conversation context."
        if self.path == "/delay":
            time.sleep(0.25)
        if status == 200:
            response = {"choices": [{"message": {"role": "assistant", "content": content}}]}
        else:
            response = {"error": {"message": content}}
        encoded = json.dumps(response, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(encoded)))
        self.end_headers()
        try:
            self.wfile.write(encoded)
            self.wfile.flush()
        except (ConnectionAbortedError, ConnectionResetError, BrokenPipeError):
            pass
        finally:
            if self.path == "/delay":
                Fixture.delayed_done.set()


def main():
    if len(sys.argv) != 2:
        raise SystemExit("Usage: python run_chat_view_tests.py path/to/chat_view_tests.exe")
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Fixture)
    worker = threading.Thread(target=server.serve_forever, daemon=True)
    worker.start()
    try:
        result = subprocess.run(
            [sys.argv[1], "http://127.0.0.1:%d" % server.server_address[1]],
            timeout=30,
            check=False,
        )
        expected_paths = ["/first", "/second", "/failure", "/retry", "/fresh", "/delay"]
        if result.returncode == 0 and (
            Fixture.failures or Fixture.seen != expected_paths or not Fixture.delayed_done.is_set()
        ):
            print("FAIL: fixture requests:", Fixture.seen, Fixture.failures)
            return 1
        return result.returncode
    finally:
        server.shutdown()
        server.server_close()
        worker.join()


if __name__ == "__main__":
    raise SystemExit(main())
