"""Foreground UDP bridge for ModArena. Loopback by default, one invited LAN guest by opt-in."""
import argparse
from contextlib import ExitStack
import ipaddress
import os
import socket
from pathlib import Path
import select
import struct
import subprocess
import threading
import time

LOOP = '127.0.0.1'
DISTRO = 'ModArenaDocker'
# The listener identifies exactly one permitted source IP. Keep that lane
# alongside the UDP source port in both directions, including inside WSL.
HEADER = struct.Struct('!BHH')
MAX_CLIENTS = 16
MAX_IDLE = 120
PRIVATE = tuple(ipaddress.IPv4Network(net) for net in ('10.0.0.0/8', '172.16.0.0/12', '192.168.0.0/16'))


def routes(lan_address=None, guest_address=None):
    if lan_address is None and guest_address is None:
        return ((LOOP, LOOP),)
    if not lan_address or not guest_address:
        raise ValueError('--lan-address and --guest-address must be supplied together.')
    endpoints = []
    for value in (lan_address, guest_address):
        ip = ipaddress.IPv4Address(value)
        if not any(ip in network for network in PRIVATE):
            raise ValueError('Use RFC1918 IPv4 addresses for the host and guest.')
        endpoints.append(str(ip))
    if endpoints[0] == endpoints[1]:
        raise ValueError('The host and guest need distinct private IPv4 addresses.')
    return ((LOOP, LOOP), tuple(endpoints))


def listener(stack, address, port):
    sock = stack.enter_context(socket.socket(socket.AF_INET, socket.SOCK_DGRAM))
    if os.name == 'nt':
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
    # An exact bind also verifies that the host owns this address. Never
    # fall back to a wildcard or a second network interface on failure.
    sock.bind((address, port))
    return sock


def receive_peer(paths, lane, sender):
    ip, port = sender
    if ip == paths[lane][1] and 0 < port <= 65535:
        return lane, port
    return None


def send_reply(paths, sockets, peer, payload):
    lane, port = peer
    if 0 <= lane < len(paths) and 0 < port <= 65535:
        sockets[lane].sendto(payload, (paths[lane][1], port))


def packet(stream):
    def read(size):
        result = bytearray()
        while len(result) < size:
            block = os.read(stream, size - len(result))
            if not block:
                raise EOFError
            result.extend(block)
        return bytes(result)
    lane, port, size = HEADER.unpack(read(HEADER.size))
    return (lane, port), read(size)


def write(stream, peer, data):
    view = memoryview(HEADER.pack(*peer, len(data)) + data)
    while view:
        view = view[os.write(stream, view):]


def guest(target):
    clients = {}
    while True:
        now = time.monotonic()
        for peer, (sock, used) in list(clients.items()):
            if now - used > MAX_IDLE:
                sock.close()
                del clients[peer]
        lookup = {s: peer for peer, (s, _) in clients.items()}
        ready, _, _ = select.select([0, *lookup], [], [], 1)
        for source in ready:
            if source == 0:
                try:
                    peer, payload = packet(0)
                except EOFError:
                    return
                if peer not in clients:
                    if len(clients) >= MAX_CLIENTS:
                        continue
                    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                    sock.bind((LOOP, 0))
                    sock.connect((LOOP, target))
                else:
                    sock = clients[peer][0]
                clients[peer] = (sock, time.monotonic())
                try:
                    sock.send(payload)
                except ConnectionRefusedError:
                    pass
            else:
                try:
                    write(1, lookup[source], source.recv(65535))
                except ConnectionRefusedError:
                    pass


def host(port, target, distro=DISTRO, stop_file=None, lan_address=None, guest_address=None):
    import msvcrt
    paths = routes(lan_address, guest_address)
    here = Path(__file__).resolve()
    if len(here.drive) != 2 or not here.drive[0].isalpha():
        raise ValueError('The bridge must run from a local Windows drive mounted under /mnt.')
    script = '/mnt/' + here.drive[0].lower() + here.as_posix()[2:]
    cmd = ['wsl.exe','-d',distro,'-u','nobody','--cd','/','--exec','python3','-B',
           script,'--guest','--target',str(target)]
    with ExitStack() as stack:
        sockets = [listener(stack, address, port) for address, _ in paths]
        child = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0)
        tx = child.stdin.fileno()
        rx = child.stdout.fileno()
        for stream in (tx, rx):
            msvcrt.setmode(stream, os.O_BINARY)
        def replies():
            try:
                while True:
                    peer, data = packet(rx)
                    try:
                        send_reply(paths, sockets, peer, data)
                    except ConnectionResetError:
                        continue
            except (OSError, EOFError):
                pass
        worker = threading.Thread(target=replies, daemon=True)
        worker.start()
        try:
            print(f'Windows UDP {LOOP}:{port} to {distro} {LOOP}:{target}. Ctrl+C stops the bridge.', flush=True)
            if len(paths) > 1:
                print(f'LAN UDP {paths[1][0]}:{port} accepts traffic only from {paths[1][1]}.', flush=True)
            while worker.is_alive() and child.poll() is None:
                if stop_file and stop_file.exists():
                    return
                readable, _, _ = select.select(sockets, [], [], .5)
                for sock in readable:
                    try:
                        data, sender = sock.recvfrom(65535)
                    except (TimeoutError, ConnectionResetError):
                        continue
                    peer = receive_peer(paths, sockets.index(sock), sender)
                    if peer is not None:
                        write(tx, peer, data)
            raise RuntimeError('WSL bridge disconnected')
        except KeyboardInterrupt:
            pass
        finally:
            child.stdin.close()
            try:
                child.wait(timeout=3)
            except subprocess.TimeoutExpired:
                child.kill()
            worker.join(timeout=2)
            child.stdout.close()


def self_test():
    """Synthetic whitelist checks and actual UDP round trips, all on loopback."""
    def check(value, label):
        if not value:
            raise RuntimeError('Bridge self-test failed: ' + label)

    check(routes() == ((LOOP, LOOP),), 'default route')
    paths = routes('192.168.40.7', '192.168.40.9')
    for invalid in (None, '', 'localhost', '0.0.0.0', LOOP, '169.254.1.1', '172.15.255.255',
                    '172.32.0.1', '100.64.1.2', '203.0.113.9', '::1', '192.168.40.7'):
        for pair in ((invalid, '192.168.40.7'), ('192.168.40.7', invalid)):
            try:
                routes(*pair)
            except ValueError:
                continue
            raise RuntimeError(f'Bridge accepted invalid route {pair}')
    check(receive_peer(paths, 0, (LOOP, 6000)) == (0, 6000), 'local tuple')
    check(receive_peer(paths, 1, ('192.168.40.9', 6000)) == (1, 6000), 'guest tuple')
    for wrong in ('192.168.40.8', LOOP, '203.0.113.9'):
        check(receive_peer(paths, 1, (wrong, 6000)) is None, 'deny unintended peer')
    check(receive_peer(paths, 0, ('192.168.40.9', 6000)) is None, 'wrong listener')
    # Local addresses stand in for two PCs with identical client source ports.
    # Neither private test address above is touched by the networking code.
    with ExitStack() as stack:
        paths = ((LOOP, LOOP), ('127.0.0.2', '127.0.0.2'))
        sockets, clients = [], []
        for local, peer in paths:
            sockets.append(listener(stack, local, sockets[0].getsockname()[1] if sockets else 0))
            clients.append(listener(stack, peer, clients[0].getsockname()[1] if clients else 0))
        rx, tx = os.pipe()
        stack.callback(os.close, tx)
        stack.callback(os.close, rx)
        for sock in sockets + clients:
            sock.settimeout(2)
        expected = (b'local\x00\x0a\xff', b'guest\x00\x0a\xfe')
        for lane, client in enumerate(clients):
            client.sendto(expected[lane], sockets[lane].getsockname())
        routes_seen = {}
        for lane, sock in enumerate(sockets):
            data, sender = sock.recvfrom(2048)
            key = receive_peer(paths, lane, sender)
            check(key is not None, 'source allowed')
            write(tx, key, data)
            key, packet_data = packet(rx)
            routes_seen[key] = packet_data
        check(len(routes_seen) == 2, 'independent WSL route keys')
        for key, packet_data in reversed(list(routes_seen.items())):
            send_reply(paths, sockets, key, packet_data)
        for lane, client in enumerate(clients):
            response, source = client.recvfrom(2048)
            check((response, source) == (expected[lane], sockets[lane].getsockname()), 'return routing')
    print('PASS bridge admission, paired private addresses, same-port binary UDP and reverse reply order.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(allow_abbrev=False)
    parser.add_argument('--port', type=int, default=7777)
    parser.add_argument('--target', type=int)
    parser.add_argument('--guest', action='store_true')
    parser.add_argument('--lan-address')
    parser.add_argument('--guest-address')
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--distro', default=DISTRO)
    parser.add_argument('--stop-file', type=Path)
    args = parser.parse_args()
    target = args.target if args.target is not None else args.port
    if not all(1024 <= n <= 65535 for n in (args.port, target)):
        parser.error('Choose unprivileged local ports between 1024 and 65535.')
    try:
        paths = routes(args.lan_address, args.guest_address)
    except ValueError as exc:
        parser.error(str(exc))
    if len(paths) > 1 and (args.guest or args.self_test):
        parser.error('Private addresses apply only to the Windows host bridge.')
    if args.self_test:
        self_test()
    elif args.guest:
        guest(target)
    else:
        host(args.port, target, args.distro, args.stop_file, args.lan_address, args.guest_address)
