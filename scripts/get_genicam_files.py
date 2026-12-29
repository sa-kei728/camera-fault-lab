"""Get files from the official GenICam package, and put them into build/gentl/.

The build needs GenTL.h, and a test needs the schema of the description XML. The
license of GenICam does not say that others may hand these files on, so they are
never in the repository. The script sends one request for each file that is not
there yet, only for the part of the package that holds it (19 KB of 136 MB
together). It does not try again, and stops when the site refuses.
"""

import hashlib
import io
import struct
import sys
import time
import urllib.error
import urllib.request
import zipfile
import zlib
from dataclasses import dataclass
from pathlib import Path

PACKAGE_URL = "https://www.emva.org/wp-content/uploads/GenICam_Package_2026.07.zip"
FOLDER = Path(__file__).resolve().parent.parent / "build" / "gentl"
PAUSE_SECONDS = 5  # between two requests
TIMEOUT_SECONDS = 60
HTTP_PARTIAL_CONTENT = 206

# A local file header of zip: 30 bytes, the name, an extra field, the data.
LOCAL_HEADER_BYTES = 30
LOCAL_HEADER_MAGIC = b"PK\x03\x04"
NAME_LENGTHS_OFFSET = 26


@dataclass(frozen=True)
class PackagedFile:
    """A file, and the bytes of the package from its local file header on."""

    name: str
    first_byte: int
    last_byte: int
    sha256: str
    in_inner_zip: bool = False

    @property
    def path(self) -> Path:
        return FOLDER / self.name

    def is_expected(self, data: bytes) -> bool:
        return hashlib.sha256(data).hexdigest() == self.sha256


HEADER = PackagedFile(
    name="GenTL.h",
    first_byte=11716476,
    last_byte=11728610,
    sha256="5b656a413f4cdc347e80494b87f94b09ac925e391a9022edb7f028d996e35e4e",
)
SCHEMA = PackagedFile(
    name="GenApiSchema_Version_1_1.xsd",
    first_byte=4860783,
    last_byte=4867693,
    sha256="4e9ca2e419925cba39ee8e3d28f6ead693b5e0bbe75a9a171c9d41999be11ee2",
    in_inner_zip=True,
)
FILES = (HEADER, SCHEMA)

# What goes wrong when the site refuses, or the package is not the expected one.
FAILURES = (
    urllib.error.URLError,
    ValueError,
    KeyError,
    zlib.error,
    zipfile.BadZipFile,
)


def request_part(file: PackagedFile) -> bytes:
    """Send the only request for this file."""
    request = urllib.request.Request(
        PACKAGE_URL,
        headers={
            "Range": f"bytes={file.first_byte}-{file.last_byte}",
            "User-Agent": "camera-fault-lab-build",
        },
    )
    with urllib.request.urlopen(request, timeout=TIMEOUT_SECONDS) as response:
        # Without this check, a server that ignores Range would send it all.
        if response.status != HTTP_PARTIAL_CONTENT:
            raise ValueError(f"no part of the file, but {response.status}")
        data: bytes = response.read(file.last_byte - file.first_byte + 1)
    return data


def extract(file: PackagedFile, part: bytes) -> bytes:
    """Return the file that the local file header at the start describes."""
    if not part.startswith(LOCAL_HEADER_MAGIC):
        raise ValueError("the package has another layout than expected")
    name_length, extra_length = struct.unpack_from("<HH", part, NAME_LENGTHS_OFFSET)
    start = LOCAL_HEADER_BYTES + name_length + extra_length
    data = zlib.decompressobj(-zlib.MAX_WBITS).decompress(part[start:])
    if file.in_inner_zip:
        with zipfile.ZipFile(io.BytesIO(data)) as inner:
            data = inner.read(file.name)
    if not file.is_expected(data):
        raise ValueError(f"{file.name} has another hash than expected")
    return data


def is_there(file: PackagedFile) -> bool:
    return file.path.exists() and file.is_expected(file.path.read_bytes())


def ensure_files() -> None:
    """Get the files that are missing, one after the other."""
    missing = [file for file in FILES if not is_there(file)]
    for index, file in enumerate(missing):
        if index > 0:
            time.sleep(PAUSE_SECONDS)
        data = extract(file, request_part(file))
        file.path.parent.mkdir(parents=True, exist_ok=True)
        file.path.write_bytes(data)


def main() -> None:
    try:
        ensure_files()
    except FAILURES as error:
        names = " and ".join(file.name for file in FILES)
        sys.exit(
            f"Could not get the files of the GenICam package: {error}\n"
            f"Do not repeat this right away. You can also take {names} from the "
            f"package yourself, and put them into {FOLDER}"
        )
    print(f"The files of the GenICam package are in {FOLDER}")


if __name__ == "__main__":
    main()
