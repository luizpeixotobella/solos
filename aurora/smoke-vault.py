"""Cold-boot tests of Aurora's scratch disk using only temporary image files."""
from contextlib import contextmanager
from pathlib import Path
import subprocess
import sys
import tempfile

from scratch import create
from smoke import Console


@contextmanager
def boot(qemu, iso, disk):
    command = [qemu, "-machine", "pc,accel=tcg", "-m", "64", "-nodefaults",
               "-vga", "std", "-nic", "none", "-boot", "d", "-cdrom", iso,
               "-drive", f"file={disk},format=raw,if=ide,index=3,cache=writeback",
               "-display", "none", "-monitor", "none", "-serial", "stdio"]
    with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as process:
        try:
            console = Console(process)
            yield console, console.expect(b"aurora> ", 25)
        finally:
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=5)


def main(qemu, iso):
    with tempfile.TemporaryDirectory(prefix="aurora-vault-") as tmp:
        disk = Path(tmp) / "scratch.img"
        create(disk)
        with boot(qemu, iso, disk) as (c, banner):
            assert b"ARMAZENAMENTO:DISCO" in banner
            assert b"documento salvo em DISCO" in c.send(b"salvar Aurora escreve e rele.")
            assert b"proposta #1" in c.send(b"propor")
            assert b"denied | app.state.read=nao-executado | DISCO" in c.send(b"negar")
            assert b"proposta #2" in c.send(b"propor")
            assert b"resolved | app.state.read=open | DISCO" in c.send(b"aprovar")
            assert b"proposta #3" in c.send(b"propor")  # Must not survive as pending.
        with boot(qemu, iso, disk) as (c, banner):
            assert b"ARMAZENAMENTO:DISCO" in banner and b"app nativo" not in banner
            assert b"documento: Aurora escreve e rele." in c.send(b"documento")
            assert b"DIARIO #1 denied\r\nDIARIO #2 resolved" in c.send(b"diario")
            assert b"idle | aberturas verificadas: 1" in c.send(b"estado")
            assert b"nenhuma proposta pendente" in c.send(b"aprovar")
            assert b"proposta #3" in c.send(b"propor")
        with disk.open("r+b") as image:  # Third save is slot 1; damage just that snapshot.
            image.seek(512 + 52)
            image.write(b"!")
        with boot(qemu, iso, disk) as (c, banner):
            assert b"ARMAZENAMENTO:DISCO" in banner
            assert b"documento: Aurora escreve e rele." in c.send(b"documento")
            journal = c.send(b"diario")
            assert b"DIARIO #1 denied" in journal and b"#2 resolved" not in journal
        foreign = Path(tmp) / "foreign.img"
        original = b"not an Aurora disk".ljust(1024 * 1024, b"\0")
        foreign.write_bytes(original)
        with boot(qemu, iso, foreign) as (c, banner):
            assert b"ARMAZENAMENTO:RAM" in banner
            assert b"documento apenas em RAM" in c.send(b"salvar Nao gravar aqui")
            c.send(b"propor")
            assert b"| RAM" in c.send(b"negar")
        assert foreign.read_bytes() == original
    print("OK: cold boot restored document and both receipts; no replay; CRC fallback; foreign disk unchanged.")


if __name__ == "__main__":
    main(*sys.argv[1:])
