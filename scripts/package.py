"""Put the built camera into a zip file that can be given to others.

Run scripts/build.py first. The zip file has the .cti file, the samples of the
settings file, and the licenses. The notice of GenTL.h is taken from the file that
the build got. GenTL.h itself must not be in the zip file.
"""

import platform
import re
import sys
import zipfile
from pathlib import Path

import build
import get_genicam_files
import get_yaml_cpp

NAME = "camera-fault-lab"
NOTICES = "THIRD_PARTY_NOTICES.txt"
HEADER = get_genicam_files.FOLDER / "GenTL.h"
CONDITIONS = Path(__file__).with_name("gentl_conditions.txt")
VERSION_FILE = build.ROOT / "CMakeLists.txt"


def version() -> str:
    """Return the version of the camera."""
    text = VERSION_FILE.read_text(encoding="utf-8")
    found = re.search(r"^project\(\S+ VERSION (\S+)", text, re.MULTILINE)
    if found is None:
        sys.exit("CMakeLists.txt has no version.")
    return found.group(1)


def gentl_notice() -> str:
    """Return the comment at the top of GenTL.h, with its license and disclaimer."""
    text = HEADER.read_text(encoding="utf-8", errors="replace")
    found = re.match(r"/\*+\n(.*?)\n\**\*/", text, re.DOTALL)
    if found is None:
        sys.exit("GenTL.h does not begin with its notice.")
    return found.group(1).strip()


def notices() -> str:
    """Return the licenses of the code of others that the .cti file uses."""
    yaml_cpp = (get_yaml_cpp.SOURCE / "LICENSE").read_text(encoding="utf-8")
    conditions = CONDITIONS.read_text(encoding="utf-8")
    return "\n".join(
        [
            f"{NAME} is under the MIT License, in the file LICENSE.",
            "It does not claim to conform to GenICam, and has no connection with the",
            "EMVA. The .cti file was built with the code below.",
            "",
            "==== yaml-cpp (https://github.com/jbeder/yaml-cpp) ====",
            "",
            yaml_cpp.strip(),
            "",
            "==== GenTL.h (https://www.emva.org) ====",
            "",
            gentl_notice(),
            "",
            "GenICam_License.pdf, version 1.0, has these conditions for the runtime",
            "version of the reference implementation. They are here because the",
            "package of GenTL.h names none of its own:",
            "",
            conditions,
        ]
    )


def package(producer: Path, folder: Path) -> Path:
    """Write the zip file into the folder, and return its path."""
    path = folder / f"{NAME}-{version()}-{platform.system().lower()}-x64.zip"
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.write(producer, producer.name)
        archive.write(build.ROOT / "LICENSE", "LICENSE")
        archive.writestr(NOTICES, notices())
        for sample in sorted((build.ROOT / "samples").glob("*.yaml")):
            archive.write(sample, f"samples/{sample.name}")
    return path


def main() -> None:
    folder = build.ROOT / "build" / "package"
    folder.mkdir(exist_ok=True)
    print(package(build.producer_path(), folder))


if __name__ == "__main__":
    main()
