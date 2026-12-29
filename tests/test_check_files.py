"""Test that scripts/check_files.py finds what must not be in the repository."""

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import check_files  # noqa: E402


def main() -> None:
    header = (ROOT / "build" / "gentl" / "GenTL.h").read_bytes()
    description = check_files.DESCRIPTION + b" />"
    assert check_files.problems("include/GenTL.h", b"")
    assert check_files.problems("src/renamed.txt", header)
    assert check_files.problems("docs/standard.pdf", b"")
    assert check_files.problems("notes/other_camera.txt", description)
    assert not check_files.problems("src/camera/description.cpp", description)
    assert not check_files.problems("README.md", b"GenTL.h is not here.")
    print("check_files.py finds what must not be in the repository.")


if __name__ == "__main__":
    main()
