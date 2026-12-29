#!/usr/bin/env python3
"""A tiny web server for the FPToolkit Web IDE.

    python3 serve.py            # then open  http://localhost:8000
    python3 serve.py 9000       # another port

The IDE is only static files, so ANY web server works (python, nginx, GitHub Pages, Netlify ...).
This one just makes sure .wasm files get the right type and that changes you make to the files show up at once.
Do not double-click index.html : browsers refuse to start workers and modules from file:// pages.
"""
import http.server, os, socketserver, sys, threading, webbrowser

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8000
HERE = os.path.dirname(os.path.abspath(__file__))


class Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map,
                      ".wasm": "application/wasm", ".js": "text/javascript", ".mjs": "text/javascript",
                      ".css": "text/css", ".json": "application/json", ".a": "application/octet-stream",
                      ".br": "application/octet-stream", ".pack": "application/octet-stream"}

    def end_headers(self):
        self.send_header("Cache-Control", "no-cache")   # always ask, but a 304 answer is tiny
        super().end_headers()

    def log_message(self, fmt, *args):                  # keep the terminal quiet
        pass


class Server(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


os.chdir(HERE)
try:
    httpd = Server(("127.0.0.1", PORT), Handler)
except OSError as e:
    sys.exit("Could not use port %d (%s).  Try another one:  python3 serve.py 8001" % (PORT, e))
url = "http://localhost:%d" % PORT
print("FPToolkit Web IDE is running at  " + url + "   (press Ctrl+C to stop)")
threading.Timer(0.6, lambda: webbrowser.open(url)).start()
try:
    httpd.serve_forever()
except KeyboardInterrupt:
    print("\nStopped.")
