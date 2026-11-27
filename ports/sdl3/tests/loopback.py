#!/usr/bin/env python3
"""Real TCP host/client checks. Run outside sandboxes that deny socket setup."""
from pathlib import Path
import os
import socket
import struct
import subprocess
import sys
import time

port_root = Path(__file__).resolve().parents[1]
binary = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else port_root / 'build/xevil-sdl3'
log_path = port_root.parents[1] / 'notes/logs/network-loopback-manual.log'
env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_RENDER_DRIVER='software')
token = b'loopback-fixture'


def packet(kind, body):
    return struct.pack('!II', len(body) + 4, kind) + body


def hello(version=2):
    return packet(1, struct.pack('!II', version, len(token)) + token + struct.pack('!I', 0xffffffff))


def client(port, pairing=token.decode(), frames=12):
    return subprocess.Popen([str(binary), '--connect', f'127.0.0.1:{port}',
                             '--token', pairing, '--frame-limit', str(frames)],
                            env=env, stdout=log, stderr=log)


# Reserve a port only long enough to select an unused loopback endpoint.
with socket.socket() as probe:
    probe.bind(('127.0.0.1', 0))
    port = probe.getsockname()[1]

processes = []
sockets = []
log_path.parent.mkdir(parents=True, exist_ok=True)
with log_path.open('w') as log:
    host = subprocess.Popen([str(binary), '--listen', f'127.0.0.1:{port}', '--token', token.decode(),
                             '--remote-players', '2', '--autostart', '-duel', '-speed', '10'],
                            env=env, stdout=log, stderr=log)
    processes.append(host)
    try:
        deadline = time.monotonic() + 8
        while 'Remote host port' not in log_path.read_text():
            if host.poll() is not None:
                raise RuntimeError(log_path.read_text())
            if time.monotonic() >= deadline:
                raise TimeoutError('Host did not become ready')
            time.sleep(.02)
        bad = client(port, 'wrong-token')
        processes.append(bad)
        assert bad.wait(timeout=8) != 0, 'Wrong token accepted'
        peers = [client(port), client(port)]
        processes.extend(peers)
        for peer in peers:
            assert peer.wait(timeout=8) == 0, 'Concurrent client frame transfer failed'
        time.sleep(.1)
        reconnect = client(port)
        processes.append(reconnect)
        assert reconnect.wait(timeout=8) == 0, 'Client reconnect failed'
        for payload in (b'\xff\xff\xff\xff', hello(999)):
            with socket.create_connection(('127.0.0.1', port), timeout=3) as raw:
                raw.sendall(payload)
                assert raw.recv(1) == b'', 'Malformed length/version accepted'
        # One client that never reads must not prevent another from receiving frames.
        slow = socket.create_connection(('127.0.0.1', port), timeout=3)
        sockets.append(slow)
        slow.sendall(hello())
        healthy = client(port)
        processes.append(healthy)
        assert healthy.wait(timeout=8) == 0, 'Slow peer blocked healthy client'
        assert host.poll() is None, 'Host died during client churn'
        print('PASS real TCP pairing, two clients, frame transfer, wrong token/version, malformed packet, reconnect and slow peer')
        print(log_path)
    finally:
        for sock in sockets:
            sock.close()
        for process in processes:
            if process.poll() is None:
                process.terminate()
        for process in processes:
            process.wait(timeout=5)
