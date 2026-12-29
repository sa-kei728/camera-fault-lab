"""Get GenTL.h from the official package, and put it into build/gentl/.

The license of GenICam does not say that others may hand this file on, so it is
never in the repository. The script sends one request for the part of the package
that holds the file (12 KB of 136 MB), and none when the file is already there.
It does not try again when the site refuses.
"""

import hashlib
import struct
import sys
import urllib.error
import urllib.request
import zlib
from pathlib import Path

PACKAGE_URL = (
    "https://www.emva.org/wp-content/uploads/GenICam_Package_2026.07.zip"
)
# The bytes of the package from the local file header of GenTL/GenTL.h on.
FIRST_BYTE = 11716476
LAST_BYTE = 11728610
SHA256 = "5b656a413f4cdc347e80494b87f94b09ac925e391a9022edb7f028d996e35e4e"

HEADER_PATH = (
    Path(__file__).resolve().parent.parent / "build" / "gentl" / "GenTL.h"
)
TIMEOUT_SECONDS = 60
HTTP_PARTIAL_CONTENT = 206

# A local file header of zip: 30 bytes, the name, an extra field, the data.
LOCAL_HEADER_BYTES = 30
LOCAL_HEADER_MAGIC = b"PK\x03\x04"
NAME_LENGTHS_OFFSET = 26


def is_expected(data: bytes) -> bool:
    return hashlib.sha256(data).hexdigest() == SHA256


def request_part() -> bytes:
    """Send the only request of this script."""
    request = urllib.request.Request(
        PACKAGE_URL,
        headers={
            "Range": f"bytes={FIRST_BYTE}-{LAST_BYTE}",
            "User-Agent": "camera-fault-lab-build",
        },
    )
    with urllib.request.urlopen(request, timeout=TIMEOUT_SECONDS) as response:
        # Without this check, a server that ignores Range would send it all.
        if response.status != HTTP_PARTIAL_CONTENT:
            raise ValueError(f"no part of the file, but {response.status}")
        data: bytes = response.read(LAST_BYTE - FIRST_BYTE + 1)
    return data


def extract(part: bytes) -> bytes:
    """Return the file that the local file header at the start describes."""
    if not part.startswith(LOCAL_HEADER_MAGIC):
        raise ValueError("the package has another layout than expected")
    name_length, extra_length = struct.unpack_from(
        "<HH", part, NAME_LENGTHS_OFFSET
    )
    start = LOCAL_HEADER_BYTES + name_length + extra_length
    return zlib.decompressobj(-zlib.MAX_WBITS).decompress(part[start:])


def ensure_header() -> Path:
    """Return the path of a GenTL.h with the expected hash."""
    if HEADER_PATH.exists() and is_expected(HEADER_PATH.read_bytes()):
        return HEADER_PATH
    data = extract(request_part())
    if not is_expected(data):
        raise ValueError("GenTL.h has another hash than expected")
    HEADER_PATH.parent.mkdir(parents=True, exist_ok=True)
    HEADER_PATH.write_bytes(data)
    return HEADER_PATH


def main() -> None:
    try:
        path = ensure_header()
    except (urllib.error.URLError, ValueError, zlib.error) as error:
        sys.exit(
            f"Could not get GenTL.h: {error}\n"
            "Do not repeat this right away. You can also take GenTL.h from the "
            f"GenICam package yourself, and put it at {HEADER_PATH}"
        )
    print(f"GenTL.h: {path}")


if __name__ == "__main__":
    main()
