"""Create a fresh 1 MiB Aurora scratch image; refuse to overwrite anything."""
import argparse
from pathlib import Path


def create(path):
    with path.open("xb") as image:
        image.write(b"SolOS Aurora scratch v1\0".ljust(512, b"\0"))
        image.truncate(1024 * 1024)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    create(parser.parse_args().image)
