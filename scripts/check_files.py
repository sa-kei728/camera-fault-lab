"""Check that nothing of GenICam and no other camera is in the repository.

GenTL.h, the standards, and the description XML of other cameras have their own
terms. This looks at every file that Git knows, at its name and at its content.
"""

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

FORBIDDEN_NAMES = re.compile(
    r"(^|/)(gentl[^/]*\.h|[^/]*\.(pdf|zip|7z|cti|dll|so|lib|exe|xsd))$",
    re.IGNORECASE,
)
# Each is split, so that this file does not find itself.
FORBIDDEN_CONTENT = {
    b"%PDF" + b"-": "a PDF file",
    b"PK" + b"\x03\x04": "a zip file",
    b"typedef GC_ERROR" + b"( GC_CALLTYPE": "a part of GenTL.h",
    b"define GC_IMPORT" + b"_EXPORT": "a part of GenTL.h",
}
DESCRIPTION = b"<Register" + b"Description"
OWN_DESCRIPTIONS = {
    "src/camera/description.cpp",
    "src/gentl/module_description.cpp",
}


def files() -> list[str]:
    """Return the files that Git has, or would add."""
    output = subprocess.run(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
        cwd=ROOT,
        check=True,
        capture_output=True,
    ).stdout
    names = output.decode("utf-8").split("\0")
    return [name for name in names if name and (ROOT / name).is_file()]


def problems(name: str, content: bytes) -> list[str]:
    """Return what must not be in the repository about one file."""
    found = [what for mark, what in FORBIDDEN_CONTENT.items() if mark in content]
    if FORBIDDEN_NAMES.search(name):
        found.append("a forbidden name")
    if DESCRIPTION in content and name not in OWN_DESCRIPTIONS:
        found.append("a description XML that is not of this camera")
    return [f"{name}: {what}" for what in found]


def main() -> None:
    names = files()
    found = [
        line for name in names for line in problems(name, (ROOT / name).read_bytes())
    ]
    if found:
        sys.exit("\n".join(found))
    print(f"Nothing of GenICam is in the {len(names)} files")


if __name__ == "__main__":
    main()
