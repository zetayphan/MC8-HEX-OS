"""MC-8 R19 local static companion. No firmware, uploads, or remote APIs."""
import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent
RESOURCES = {
    '/': ('text/html', (ROOT/'index.html').read_bytes()),
    '/style.css': ('text/css', (ROOT/'style.css').read_bytes()),
    '/app.js': ('text/javascript', (ROOT/'app.js').read_bytes()),
}


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        expected = f'127.0.0.1:{self.server.server_port}'
        if self.headers.get_all('Host') != [expected]:
            self.send_error(403, 'Use the printed local address')
            return
        if self.path not in RESOURCES:
            self.send_error(404)
            return
        mime, body = RESOURCES[self.path]
        self.send_response(200)
        self.send_header('Content-Type', f'{mime}; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.send_header('Referrer-Policy', 'no-referrer')
        self.send_header('Cross-Origin-Resource-Policy', 'same-origin')
        self.send_header('Content-Security-Policy',
            "default-src 'none'; script-src 'self'; style-src 'self'; "
            "img-src data:; frame-ancestors 'none'; base-uri 'none'; form-action 'none'")
        self.end_headers()
        if self.command == 'GET':
            self.wfile.write(body)

    do_HEAD = do_GET


def serve(port=8180):
    class LocalServer(ThreadingHTTPServer):
        def get_request(self):
            sock, addr = super().get_request()
            sock.settimeout(6)
            return sock, addr
    return LocalServer(('127.0.0.1', port), Handler)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='MC-8 Companion for R19')
    parser.add_argument('--port', type=int, default=8180)
    args = parser.parse_args()
    if not 1024 <= args.port <= 65535:
        parser.error('Choose a port between 1024 and 65535.')
    try:
        server = serve(args.port)
    except OSError as exc:
        parser.error(f'Could not open the local port ({exc}). Try --port 8181.')
    with server:
        print(f'Open http://127.0.0.1:{server.server_port}/ on this device.')
        print('Press Ctrl+C to stop the companion.', flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
