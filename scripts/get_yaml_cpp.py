"""Get the source of yaml-cpp from its release on GitHub, into build/yaml-cpp/.

The settings file is read with it. The script sends one request when the archive
is not there yet, checks the hash, and unpacks it. It does not try again.
"""

import hashlib
import http.client
import shutil
import sys
import tarfile
import urllib.request
from pathlib import Path

ARCHIVE_NAME = "yaml-cpp-yaml-cpp-0.9.0.tar.gz"
URL = (
    "https://github.com/jbeder/yaml-cpp/releases/download/yaml-cpp-0.9.0/"
    f"{ARCHIVE_NAME}"
)
ARCHIVE_BYTES = 1_054_724
SHA256 = "298593d9c440fd9034b8b193d96318b76d49bc97c6ceadb7b0836edf0b6d7539"
FOLDER = Path(__file__).resolve().parent.parent / "build" / "yaml-cpp"
ARCHIVE = FOLDER / ARCHIVE_NAME
SOURCE = FOLDER / "source"  # CMakeLists.txt looks for it here
MARKER = SOURCE / "unpacked.sha256"  # which archive the source came from
TIMEOUT_SECONDS = 60

# An OSError is also what urllib raises, and a connection that breaks.
FAILURES = (OSError, http.client.HTTPException, ValueError)


def is_expected(data: bytes) -> bool:
    return hashlib.sha256(data).hexdigest() == SHA256


def download() -> bytes:
    """Send the only request."""
    request = urllib.request.Request(
        URL, headers={"User-Agent": "camera-fault-lab-build"}
    )
    with urllib.request.urlopen(request, timeout=TIMEOUT_SECONDS) as response:
        data: bytes = response.read(ARCHIVE_BYTES + 1)
    if not is_expected(data):
        raise ValueError(f"{ARCHIVE_NAME} has another hash than expected")
    return data


def ensure_archive() -> None:
    if ARCHIVE.exists() and is_expected(ARCHIVE.read_bytes()):
        return
    data = download()
    FOLDER.mkdir(parents=True, exist_ok=True)
    ARCHIVE.write_bytes(data)


def unpack() -> None:
    """Replace the source, unless it came from this archive."""
    if MARKER.exists() and MARKER.read_text(encoding="utf-8") == SHA256:
        return
    if SOURCE.exists():
        shutil.rmtree(SOURCE)
    SOURCE.mkdir()
    with tarfile.open(ARCHIVE) as archive:  # it has no folder at its top
        archive.extractall(SOURCE, filter="data")
    MARKER.write_text(SHA256, encoding="utf-8")


def main() -> None:
    try:
        ensure_archive()
    except FAILURES as error:
        sys.exit(
            f"Could not get yaml-cpp: {error}\n"
            f"You can also take {URL} yourself, and put it into {FOLDER}"
        )
    unpack()
    print(f"The source of yaml-cpp is in {SOURCE}")


if __name__ == "__main__":
    main()
