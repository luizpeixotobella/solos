"""Boot disposable fixtures for the Bancada adapter's failure paths."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from smoke import boot_qmp, Console


def make_iso(tmp, xorriso, build, config, fixture):
    boot = tmp / "tree" / "boot"
    (boot / "grub").mkdir(parents=True)
    shutil.copyfile(build / "aurora.elf", boot / "aurora.elf")
    if fixture:
        shutil.copyfile(build / fixture, boot / "workbench.bin")
    else:
        config = "\n".join(line for line in config.splitlines() if not line.strip().startswith("module ")) + "\n"
    (boot / "grub" / "grub.cfg").write_text(config)
    iso = tmp / "fixture.iso"
    subprocess.run(["grub-mkrescue", "--directory=/usr/lib/grub/i386-pc", f"--xorriso={xorriso}",
                    "-o", str(iso), str(boot.parent)], check=True, stdout=subprocess.DEVNULL)
    return str(iso)


def verify(qemu, iso, expected, missing):
    with boot_qmp(qemu, iso) as (process, _):
        c = Console(process)
        boot = c.expect(b"aurora> ", 25)
        assert (b"BANCADA:INDISPONIVEL" if missing else b"BANCADA:MODO USUARIO") in boot
        assert b"nenhuma proposta pendente" in c.send(b"aprovar")
        assert b"proposta #1" in c.send(b"propor")
        denied = c.send(b"negar")
        assert b"| denied |" in denied and b"APP:BANCADA" not in denied
        for number in (2, 3):
            assert f"proposta #{number}:".encode() in c.send(b"propor")
            receipt = c.send(b"aprovar")
            assert expected in receipt and b"| verification-failed | app.state.read=not-open | RAM" in receipt
            assert b"[ Bancada | app nativo" not in receipt
            assert b"nenhuma proposta pendente" in c.send(b"aprovar")
            assert b"verification-failed | aberturas verificadas: 0" in c.send(b"estado")
        assert b"DIARIO #1 denied\r\nDIARIO #2 verification-failed\r\nDIARIO #3 verification-failed" in c.send(b"diario")


def main(qemu, xorriso, build, cfg):
    config = Path(cfg).read_text()
    for fixture, expected in [("test-fault.bin", b"APP:BANCADA falha x86 #6"),
                              ("test-no-state.bin", b"APP:BANCADA retornou do modo usuario"),
                              (None, b"APP:BANCADA indisponivel")]:
        with tempfile.TemporaryDirectory(prefix="aurora-user-") as tmp:
            iso = make_iso(Path(tmp), xorriso, Path(build), config, fixture)
            verify(qemu, iso, expected, fixture is None)
    print("OK: fault after publication, clean exit without state and missing module all fail verification; console and journal remain available.")


if __name__ == "__main__":
    main(*sys.argv[1:])
