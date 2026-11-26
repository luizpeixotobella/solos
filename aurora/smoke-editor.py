"""Save via PS/2, cold-boot the same disk, and compare the reopened Explorer view."""
import argparse
from pathlib import Path
import tempfile
import time

from scratch import create
from smoke import Console, boot_qmp, qmp


def key(stream, *codes, hold=45):
    qmp(stream, "send-key", {"keys": [{"type": "qcode", "data": code} for code in codes],
                             "hold-time": hold})
    time.sleep(hold / 1000 + .045)


def open_document(console, stream):
    assert b"ARMAZENAMENTO:DISCO" in console.expect(b"aurora> ", 25)
    for code, marker in (("2", b"FILES"), ("ret", b"DOCS"), ("d", b"DOCUMENT")):
        key(stream, code)
        console.expect(b"UI:" + marker + b"\r\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("qemu")
    parser.add_argument("iso")
    parser.add_argument("--screenshot", type=Path, help="capture the reopened document (.ppm)")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="aurora-editor-") as tmp:
        tmp = Path(tmp)
        disk = tmp / "scratch.img"
        create(disk)

        def capture(stream, path):
            qmp(stream, "screendump", {"filename": str(path.resolve())})
            return path.read_bytes()

        with boot_qmp(args.qemu, args.iso, disk) as (process, stream):
            c = Console(process)
            open_document(c, stream)
            empty = capture(stream, tmp / "empty.ppm")
            key(stream, "ret")
            c.expect(b"UI:EDIT\r\n")
            for codes in (("shift", "a"), ("b",), ("backspace",), ("spc",), ("5",), ("shift_r", "1")):
                key(stream, *codes)
                c.expect(b"UI:EDIT\r\n")
            assert b"documento: (vazio)" in c.send(b"documento")
            key(stream, "ret", hold=650)  # A held Enter should not reopen the editor.
            assert b"documento salvo em DISCO" in c.expect(b"UI:DOCUMENT\r\n")
            first = capture(stream, tmp / "saved.ppm")
            assert first != empty and b"documento: A 5!\r\n" in c.send(b"documento")
            key(stream, "ret")
            c.expect(b"UI:EDIT\r\n")
            for _ in range(37):
                key(stream, "x")
            key(stream, "ret")
            assert b"documento salvo em DISCO" in c.expect(b"UI:DOCUMENT\r\n")
            expected = b"A 5!" + b"x" * 36
            assert b"documento: " + expected + b"\r\n" in c.send(b"documento")
            before = capture(stream, tmp / "full.ppm")
            assert before != first
        with boot_qmp(args.qemu, args.iso, disk) as (process, stream):
            c = Console(process)
            open_document(c, stream)
            assert capture(stream, args.screenshot or tmp / "reopened.ppm") == before
            assert b"documento: " + expected + b"\r\n" in c.send(b"documento")
    print("\nOK: PS/2 draft, Shift, Backspace, held Enter, 40-character limit, disk save, identical Explorer view after cold boot.")


if __name__ == "__main__":
    main()
