"""Experimental Sol front end: one freestanding u32-returning entry point."""
import argparse
from pathlib import Path
import re


PROGRAM = re.compile(
    r"\s*fn\s+main\s*\(\s*\)\s*->\s*u32\s*\{\s*"
    r"return\s+(0[xX][0-9a-fA-F]+|[0-9]+)\s*;\s*\}\s*", re.ASCII
)


def emit_ir(source):
    match = PROGRAM.fullmatch(source)
    if not match:
        raise ValueError("esperado: fn main() -> u32 { return <inteiro>; }")
    literal = match[1]
    base = 16 if literal[:2].lower() == "0x" else 10
    digits = (literal[2:] if base == 16 else literal).lstrip("0") or "0"
    if len(digits) > (8 if base == 16 else 10):
        raise ValueError("literal fora do intervalo de u32")
    value = int(digits, base)
    if value > 0xFFFFFFFF:
        raise ValueError("literal fora do intervalo de u32")
    return (
        'target triple = "i386-unknown-none-elf"\n\n'
        'define i32 @sol_main() nounwind {\n'
        'entry:\n'
        f'  ret i32 {value}\n'
        '}\n'
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("-o", required=True, type=Path)
    args = parser.parse_args()
    try:
        ir = emit_ir(args.source.read_text(encoding="utf-8"))
        args.o.write_bytes(ir.encode("ascii"))
    except (ValueError, OSError) as exc:
        parser.exit(1, f"{args.source}: {exc}\n")


if __name__ == "__main__":
    main()
