"""Compile two RyuLDN peers, run against loopback only and clean up."""
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as directory:
    exe = Path(directory) / 'ryutest'
    subprocess.run(['clang', '-O1', '-Iruntime', '-fsanitize=address,undefined', 'tests/test_ryuldn.c',
                    'runtime/net/ryuldn.c', '-pthread', '-o', exe], cwd=root, check=True)
    server = subprocess.Popen([sys.executable, '-B', root / 'tests/ryuldn_stub_server.py', '0'],
                              text=True, stdout=subprocess.PIPE)
    host = None
    try:
        addr = '127.0.0.1:' + str(int(server.stdout.readline().split()[-1]))
        host = subprocess.Popen([exe, 'host', addr], text=True, stdout=subprocess.PIPE)
        for line in host.stdout:
            print(line.strip())
            if 'host ready' in line:
                break
        else:
            raise RuntimeError('host not ready')
        subprocess.run([exe, 'join', addr], check=True, timeout=25)
        print(host.communicate(timeout=20)[0])
        if host.returncode:
            raise RuntimeError('host failed')
    finally:
        for child in (host, server):
            if child and child.poll() is None:
                child.terminate()
                child.wait()
