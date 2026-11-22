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
    boot = console.expect(b"aurora> ", 25)
    assert b"SolOS AURORA 0.2 | kernel proprio" in boot and b"UI:HOME" in boot

    def key(name, marker):
        qmp(stream, "send-key", {"keys": [{"type": "qcode", "data": name}], "hold-time": 45})
        before = console.expect(marker + b"\r\n")
        time.sleep(.075)
        return before

    assert b"nenhuma proposta pendente" in console.send(b"aprovar")
    assert b"linha longa; descartada" in console.send(b"x" * 60)
    key("2", b"UI:FILES")
    key("ret", b"UI:DOCS")
    key("ret", b"UI:PREVIEW Boas-vindas.txt")
    if screenshot:
        qmp(stream, "screendump", {"filename": str(screenshot.resolve())})
        with screenshot.open("rb") as image:
            assert image.readline().strip() == b"P6"
            assert image.readline().split() == [b"800", b"600"]
            assert image.readline().strip() == b"255"
            assert len(set(image.read())) > 10
    key("esc", b"UI:DOCS")
    key("3", b"UI:APPS")
    key("ret", b"UI:PROPOSAL")
    assert b"awaiting-approval | aberturas verificadas: 0" in console.send(b"estado")
    denied = key("n", b"UI:RECEIPT")
    assert b"recibo #1 | app.open.safe | denied | app.state.read=nao-executado | RAM" in denied
    assert b"Bancada | app nativo" not in denied
    key("ret", b"UI:APPS")
    key("ret", b"UI:PROPOSAL")
    approved = key("a", b"UI:RECEIPT")
    assert b"[ Bancada | app nativo 01 ]" in approved
    assert b"recibo #2 | app.open.safe | resolved | app.state.read=open | RAM" in approved
    assert b"nenhuma proposta pendente" in console.send(b"aprovar")
    assert b"resolved | aberturas verificadas: 1" in console.send(b"estado")
    key("1", b"UI:HOME")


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
    print("\nOK: BIOS ISO boot, graphical Explorer, folder, text preview, deny, approve and readback.")


if __name__ == "__main__":
    main()
