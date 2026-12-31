#!/usr/bin/env python3
"""Bridge browser WebSockets to the trusted local copyover proxy socket."""
import asyncio
import contextlib
import http
import ipaddress
import os

from websockets.asyncio.server import serve
from websockets.datastructures import MultipleValuesError
from websockets.exceptions import ConnectionClosed

SOCKET = os.environ.get('MHS_WEB_PROXY_SOCKET', '/run/mhs-web/proxy.sock')
ORIGINS = os.environ.get('MHS_WEB_ORIGINS', 'https://mooseheadsled.net,https://ruinsofmidgaard.com').split(',')
MAX_SESSIONS = 100
sessions = 0


def peer(request):
    # Caddy replaces these headers with the actual TCP peer before proxying.
    address = str(ipaddress.ip_address(request.headers['X-MHS-Client-IP']))
    port = int(request.headers['X-MHS-Client-Port'])
    if not 1 <= port <= 65535:
        raise ValueError('invalid client port')
    return address, port


def validate(connection, request):
    if request.path != '/ws/play':
        return connection.respond(http.HTTPStatus.NOT_FOUND, 'Not found\n')
    try:
        if request.headers['Origin'] not in ORIGINS:
            return connection.respond(http.HTTPStatus.FORBIDDEN, 'Origin not allowed\n')
        peer(request)
    except (KeyError, ValueError, MultipleValuesError):
        return connection.respond(http.HTTPStatus.BAD_REQUEST, 'Invalid request headers\n')
    if sessions >= MAX_SESSIONS:
        return connection.respond(http.HTTPStatus.SERVICE_UNAVAILABLE, 'Too many connections\n')
    return None


async def handle(connection):
    global sessions
    # No await between this check and increment, so concurrent handshakes cannot
    # exceed the cap between validation and session setup.
    if sessions >= MAX_SESSIONS:
        await connection.close(1013, 'Too many connections')
        return
    sessions += 1
    writer = None
    try:
        address, port = peer(connection.request)
        try:
            reader, writer = await asyncio.wait_for(asyncio.open_unix_connection(SOCKET), 5)
        except (OSError, asyncio.TimeoutError):
            await connection.send(b'\r\nThe game connection is unavailable. Please try again later.\r\n')
            await connection.close(1013, 'Game connection unavailable')
            return
        writer.write(f'MHS-WEB {address} {port}\n'.encode('ascii'))
        await writer.drain()

        async def from_browser():
            async for message in connection:
                if not isinstance(message, bytes):
                    await connection.close(1003, 'Binary messages required')
                    return
                writer.write(message)
                await writer.drain()

        async def from_game():
            while data := await reader.read(16384):
                await connection.send(data)

        tasks = [asyncio.create_task(from_browser()), asyncio.create_task(from_game())]
        try:
            await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
        finally:
            for task in tasks:
                task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)
    except (ConnectionClosed, OSError, ValueError):
        pass
    finally:
        if writer:
            writer.close()
            with contextlib.suppress(OSError):
                await writer.wait_closed()
        sessions -= 1


async def main():
    async with serve(handle, '0.0.0.0', 8082, origins=ORIGINS, process_request=validate,
                     compression=None, max_size=4096, max_queue=16, open_timeout=5):
        await asyncio.Future()


if __name__ == '__main__':
    asyncio.run(main())
