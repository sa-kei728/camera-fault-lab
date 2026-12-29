"""Test what is in the zip file that others get, without unpacking it."""

import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))

import package

VERSION_IN_THE_CAMERA = f'kCameraVersion = "{package.version()}"'


def squeezed(text: str) -> str:
    """Return the text without its line breaks and repeated spaces."""
    return " ".join(text.split())


def check_licenses(notices: str) -> None:
    """Expect the license of yaml-cpp, and the notice that GenTL.h asks for."""
    source = package.get_yaml_cpp.SOURCE / "LICENSE"
    assert squeezed(source.read_text(encoding="utf-8")) in squeezed(notices)
    for part in (
        "(c) 2004-2019 by GenICam GenTL Subcommittee",
        "Redistributions in binary form must reproduce",
        "THIS SOFTWARE IS PROVIDED BY THE EMVA GENICAM STANDARD GROUP",
        "POSSIBILITY OF SUCH DAMAGE.",
    ):
        assert part in squeezed(notices), part


def main() -> None:
    producer = Path(sys.argv[1])
    with tempfile.TemporaryDirectory() as folder:
        path = package.package(producer, Path(folder))
        with zipfile.ZipFile(path) as archive:
            files = {name: archive.read(name) for name in archive.namelist()}
    samples = {f"samples/{path.name}" for path in (ROOT / "samples").glob("*.yaml")}
    # The exact names, so that no GenTL.h, standard, or test gets in.
    assert set(files) == {producer.name, "LICENSE", package.NOTICES} | samples
    assert files[producer.name] == producer.read_bytes()
    assert files["LICENSE"] == (ROOT / "LICENSE").read_bytes()
    check_licenses(files[package.NOTICES].decode("utf-8"))
    camera = (ROOT / "src" / "camera" / "camera.h").read_text(encoding="utf-8")
    assert VERSION_IN_THE_CAMERA in camera
    print("The zip file has the camera, the samples, and the licenses.")


if __name__ == "__main__":
    main()
