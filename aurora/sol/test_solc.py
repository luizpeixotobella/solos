import unittest

from solc import emit_ir


class CompilerTest(unittest.TestCase):
    def test_u32_boundaries_and_bases(self):
        for literal, value in [("0", 0), ("0x4e45504f", 1313165391),
                               ("0xFFFFFFFF", 4294967295), ("00042", 42),
                               ("4294967295", 4294967295)]:
            with self.subTest(literal=literal):
                self.assertIn(f"ret i32 {value}\n", emit_ir(f"fn main() -> u32 {{ return {literal}; }}"))

    def test_rejects_overflow(self):
        for literal in ("0x100000000", "4294967296", "9" * 5000):
            with self.subTest(literal=literal[:16]):
                with self.assertRaisesRegex(ValueError, "intervalo de u32"):
                    emit_ir(f"fn main() -> u32 {{ return {literal}; }}")

    def test_rejects_unsupported_programs(self):
        for body in ("", "return -1;", "return 1 + 2;", "return 0x;", "return 1; return 2;"):
            with self.subTest(body=body):
                with self.assertRaises(ValueError):
                    emit_ir(f"fn main() -> u32 {{ {body} }}")


if __name__ == "__main__":
    unittest.main()
