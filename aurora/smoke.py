"""Boot the actual ISO with no NIC or writable disk and exercise both inputs."""
import argparse
import json
import os
from pathlib import Path
import select
import socket
import subprocess
import tempfile
import time


class Console:
    def __init__(self, process):
        self.process = process
        self.buffer = b""

    def expect(self, marker, timeout=8):
        end = time.monotonic() + timeout
        while marker not in self.buffer:
            if not select.select([self.process.stdout], [], [], max(0, end - time.monotonic()))[0]:
                raise RuntimeError(f"timeout waiting for {marker!r}")
            chunk = os.read(self.process.stdout.fileno(), 4096)
            if not chunk:
                raise RuntimeError(f"QEMU exited while waiting for {marker!r}")
            print(chunk.decode("ascii", "replace"), end="", flush=True)
            self.buffer += chunk
        before, self.buffer = self.buffer.split(marker, 1)
        return before

    def prompt(self):
        return self.expect(b"aurora> ")

    def send(self, command):
        self.process.stdin.write(command + b"\r\n")
        self.process.stdin.flush()
        return self.prompt()


def qmp(stream, command, arguments=None):
    request = dict(execute=command)
    if arguments is not None:
        request["arguments"] = arguments
    stream.write(json.dumps(request).encode() + b"\n")
    stream.flush()
    while True:
        response = json.loads(stream.readline())
        if "return" in response:
            return response["return"]
        if "error" in response:
            raise RuntimeError(response["error"])


def verify(process, stream, screenshot):
    console = Console(process)
    assert b"SolOS AURORA 0.1 | kernel proprio" in console.expect(b"aurora> ", 25)
    assert b"nenhuma proposta pendente" in console.send(b"aprovar")
    assert b"proposta #1:" in console.send(b"propor")
    assert b"ja existe proposta pendente" in console.send(b"propor")
    assert b"sem recibo da proposta atual" in console.send(b"recibo")
    assert b"awaiting-approval | aberturas verificadas: 0" in console.send(b"estado")
    denied = console.send(b"negar")
    assert b"recibo #1 | app.open.safe | denied | app.state.read=nao-executado | RAM" in denied
    assert b"Bancada | app nativo" not in denied
    assert b"aberturas verificadas: 0" in console.send(b"estado")
    assert b"linha longa; descartada" in console.send(b"x" * 60)
    # Exercise PS/2, not just UART. QMP injects keypresses, not app commands.
    for key in (*"propor", "ret"):
        qmp(stream, "send-key", {"keys": [{"type": "qcode", "data": key}], "hold-time": 30})
        time.sleep(0.07)
    assert b"proposta #2:" in console.prompt()
    opened = console.send(b"aprovar")
    assert b"[ Bancada | app nativo 01 ]" in opened
    resolved = b"recibo #2 | app.open.safe | resolved | app.state.read=open | RAM"
    assert resolved in opened
    assert b"nenhuma proposta pendente" in console.send(b"aprovar")
    assert resolved in console.send(b"recibo")
    assert b"resolved | aberturas verificadas: 1" in console.send(b"estado")
    if screenshot:
        qmp(stream, "screendump", {"filename": str(screenshot.resolve())})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("qemu")
    parser.add_argument("iso")
    parser.add_argument("--screenshot", type=Path, help="optional VGA screendump (.ppm)")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="aurora-") as tmp:
        address = str(Path(tmp) / "qmp")
        command = [args.qemu, "-machine", "pc,accel=tcg", "-m", "64", "-nodefaults",
                   "-vga", "std", "-nic", "none", "-boot", "d", "-cdrom", args.iso,
                   "-display", "none", "-monitor", "none", "-serial", "stdio",
                   "-qmp", f"unix:{address},server=on,wait=off", "-no-reboot"]
        with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as process:
            try:
                with socket.socket(socket.AF_UNIX) as conn:
                    conn.settimeout(8)
                    end = time.monotonic() + 8
                    while True:
                        try:
                            conn.connect(address)
                            break
                        except (FileNotFoundError, ConnectionRefusedError):
                            if process.poll() is not None or time.monotonic() > end:
                                raise
                            time.sleep(0.05)
                    with conn.makefile("rwb") as stream:
                        assert "QMP" in json.loads(stream.readline())
                        qmp(stream, "qmp_capabilities")
                        verify(process, stream, args.screenshot)
                        qmp(stream, "quit")
                assert process.wait(timeout=5) == 0
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait()
    print("\nOK: BIOS ISO boot, serial, PS/2, deny, approve, readback, replay rejection.")


if __name__ == "__main__":
    main()
