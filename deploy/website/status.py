"""Small cached status adapter; the browser never accesses the game API directly."""
import json
import os
from http.server import BaseHTTPRequestHandler, HTTPServer
from time import monotonic
from urllib.error import URLError
from urllib.request import urlopen

GAME_BUILD_URL = os.environ.get('GAME_BUILD_URL', 'http://host.docker.internal:4080/build')
CACHE_SECONDS = 30
cached_at = 0.0
cached_status = {'online': False}


def game_status():
    global cached_at, cached_status
    now = monotonic()
    if cached_at and now - cached_at < CACHE_SECONDS:
        return cached_status
    result = {'online': False}
    try:
        with urlopen(GAME_BUILD_URL, timeout=2) as response:
            data = json.loads(response.read(4096))
        if isinstance(data, dict) and isinstance(data.get('build'), str):
            result = {'online': True, 'build': data['build'][:128]}
    except (OSError, URLError, ValueError):
        pass
    cached_at, cached_status = monotonic(), result
    return result


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path != '/api/status':
            self.send_error(404)
            return
        body = json.dumps(game_status()).encode('utf-8')
        self.send_response(200)
        self.send_header('Content-Type', 'application/json; charset=utf-8')
        self.send_header('Cache-Control', 'no-store')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)


if __name__ == '__main__':
    HTTPServer(('0.0.0.0', 8081), Handler).serve_forever()
