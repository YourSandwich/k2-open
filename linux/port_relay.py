"""Passes every connection to one address on to another, so that a container without a network can show its page: inside
it from a socket file to nginx, outside from 127.0.0.1 to that file.
usage: port_relay.py LISTEN TARGET      each a socket file's path or a port on 127.0.0.1"""
import asyncio, sys


async def pump(reader, writer):
    try:
        while data := await reader.read(65536):
            writer.write(data)
            await writer.drain()
    except ConnectionError:
        pass  # the other side of the pair ends the same way
    finally:
        writer.close()


async def main(listen, target):
    async def serve(reader, writer):
        try:
            if target.isdecimal():
                far_reader, far_writer = await asyncio.open_connection('127.0.0.1', int(target))
            else:
                far_reader, far_writer = await asyncio.open_unix_connection(target)
        except OSError:
            writer.close()  # nobody there: the browser asks again
            return
        await asyncio.gather(pump(reader, far_writer), pump(far_reader, writer))

    if listen.isdecimal():
        server = await asyncio.start_server(serve, '127.0.0.1', int(listen))
    else:
        server = await asyncio.start_unix_server(serve, listen)
    async with server:
        await server.serve_forever()


if __name__ == '__main__':
    asyncio.run(main(sys.argv[1], sys.argv[2]))
