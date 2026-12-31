import asyncio
import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path

from websockets.asyncio.client import connect
from websockets.asyncio.server import serve
from websockets.exceptions import InvalidStatus

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'proxy'))
from proxy import Proxy

spec = importlib.util.spec_from_file_location('website_bridge', ROOT / 'deploy/website/bridge.py')
bridge = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bridge)


class BridgeTest(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.backends = []
        self.ports = []

        async def game(reader, writer):
            self.backends.append(writer)
            self.ports.append(writer.get_extra_info('peername')[1])
            writer.write(b'Welcome\n')
            await writer.drain()
            try:
                while line := await reader.readline():
                    if line.startswith(b'@mhs-restore:'):
                        token = line.strip().split(b':', 1)[1]
                        writer.write(b'Restored\n@MHS-RESTORED:' + token + b'\n\r')
                    else:
                        writer.write(b'echo: ' + line)
                    await writer.drain()
            finally:
                writer.close()

        self.game = await asyncio.start_server(game, '127.0.0.1', 0)
        self.proxy = Proxy('127.0.0.1', self.game.sockets[0].getsockname()[1], self.directory.name)
        bridge.SOCKET = str(Path(self.directory.name, 'web.sock'))
        self.private = await asyncio.start_unix_server(self.proxy.accept_web, bridge.SOCKET)
        self.control = await asyncio.start_server(self.proxy.control, '127.0.0.1', 0)
        self.server = await serve(bridge.handle, '127.0.0.1', 0, origins=['https://mooseheadsled.net'],
                                  process_request=bridge.validate, compression=None, max_size=4096)
        self.url = f'ws://127.0.0.1:{self.server.sockets[0].getsockname()[1]}/ws/play'
        self.headers = {'X-MHS-Client-IP': '203.0.113.42', 'X-MHS-Client-Port': '45678'}

    async def asyncTearDown(self):
        for server in (self.server, self.private, self.control, self.game):
            server.close()
        for writer in self.backends:
            writer.close()
        for server in (self.server, self.private, self.control, self.game):
            await server.wait_closed()
        self.directory.cleanup()

    async def admin(self, command):
        reader, writer = await asyncio.open_connection('127.0.0.1', self.control.sockets[0].getsockname()[1])
        writer.write(command + b'\n')
        await writer.drain()
        response = await asyncio.wait_for(reader.readline(), 5)
        writer.close()
        await writer.wait_closed()
        return response

    async def test_websocket_forwards_bytes_and_preserves_address(self):
        async with connect(self.url, origin='https://mooseheadsled.net', additional_headers=self.headers) as ws:
            self.assertEqual(await asyncio.wait_for(ws.recv(), 2), b'Welcome\n')
            peer = Path(self.directory.name, 'peers', f'127.0.0.1_{self.ports[-1]}')
            self.assertEqual(peer.read_text(), '203.0.113.42 45678\n')
            await ws.send(b'look\n')
            self.assertEqual(await asyncio.wait_for(ws.recv(), 2), b'echo: look\n')

    async def test_copyover_preserves_browser_session_and_address(self):
        async with connect(self.url, origin='https://mooseheadsled.net', additional_headers=self.headers) as ws:
            self.assertEqual(await asyncio.wait_for(ws.recv(), 2), b'Welcome\n')
            self.assertEqual(await self.admin(b'pause'), b'paused\n')
            self.assertIn(b'game is updating', await asyncio.wait_for(ws.recv(), 2))
            token = '0123456789abcdef0123456789abcdef'
            Path(self.directory.name, 'sessions').write_text(f'{self.ports[0]} {token} Player\n')
            self.assertEqual(await self.admin(b'resume'), b'resumed\n')
            restored = await asyncio.wait_for(ws.recv(), 2)
            self.assertIn(b'Restored', restored)
            self.assertNotIn(token.encode(), restored)
            peer = Path(self.directory.name, 'peers', f'127.0.0.1_{self.ports[-1]}')
            self.assertEqual(peer.read_text(), '203.0.113.42 45678\n')
            await ws.send(b'look\n')
            self.assertEqual(await asyncio.wait_for(ws.recv(), 2), b'echo: look\n')

    async def test_rejects_untrusted_origin(self):
        with self.assertRaises(InvalidStatus):
            async with connect(self.url, origin='https://example.com', additional_headers=self.headers):
                pass

    async def test_rejects_invalid_client_address(self):
        headers = dict(self.headers, **{'X-MHS-Client-IP': 'invalid'})
        with self.assertRaises(InvalidStatus):
            async with connect(self.url, origin='https://mooseheadsled.net', additional_headers=headers):
                pass

    async def test_rejects_other_paths(self):
        with self.assertRaises(InvalidStatus):
            async with connect(self.url.replace('/ws/play', '/other'), origin='https://mooseheadsled.net',
                               additional_headers=self.headers):
                pass
