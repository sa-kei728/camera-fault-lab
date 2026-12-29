"""Build the virtual camera and its tests. The result is in build/<system>/.

The files of the GenICam package and the source of yaml-cpp are taken first, when
they are not there yet.
"""

import json
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

import get_genicam_files
import get_yaml_cpp

ROOT = Path(__file__).resolve().parent.parent
CONFIGURATION = "Release"

# Linux in WSL2 and Windows can share this folder, so each has its own.
BUILD_DIR = ROOT / "build" / platform.system().lower()

VSWHERE = Path("Microsoft Visual Studio", "Installer", "vswhere.exe")
VISUAL_STUDIO_CMAKE = Path(
    "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
)


def visual_studio_cmake() -> str | None:
    """Return the path of the CMake that comes with Visual Studio, if any."""
    vswhere = Path(os.environ.get("ProgramFiles(x86)", "")) / VSWHERE
    if not vswhere.exists():
        return None
    output = subprocess.run(
        [str(vswhere), "-latest", "-products", "*", "-format", "json", "-utf8"],
        check=True,
        capture_output=True,
    ).stdout
    for installation in json.loads(output):
        cmake = Path(installation["installationPath"]) / VISUAL_STUDIO_CMAKE
        if cmake.exists():
            return str(cmake)
    return None


def find_cmake() -> str:
    cmake = shutil.which("cmake") or visual_studio_cmake()
    if cmake is None:
        sys.exit("CMake is missing. docs/development.md says what to install.")
    return cmake


def producer_path() -> Path:
    """Return the path of the built .cti file."""
    # Visual Studio puts each configuration into a folder of its own.
    for folder in (BUILD_DIR, BUILD_DIR / CONFIGURATION):
        path = folder / "camera_fault_lab.cti"
        if path.exists():
            return path
    sys.exit("The .cti file is missing. Run scripts/build.py first.")


def main() -> None:
    get_genicam_files.main()
    get_yaml_cpp.main()
    cmake = find_cmake()
    configure = [cmake, "-S", str(ROOT), "-B", str(BUILD_DIR)]
    configure.append(f"-DCMAKE_BUILD_TYPE={CONFIGURATION}")
    build = [cmake, "--build", str(BUILD_DIR), "--config", CONFIGURATION]
    build.append("--parallel")
    for command in (configure, build):
        code = subprocess.run(command, check=False).returncode
        if code != 0:
            sys.exit(code)


if __name__ == "__main__":
    main()
