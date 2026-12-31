"""Run all tests of what scripts/build.py built.

The Python that runs this needs the packages in requirements-test.txt.
"""

import subprocess
import sys
from pathlib import Path

import build

TEST_DIR = build.ROOT / "tests"


def main() -> None:
    producer = build.producer_path()
    ctest = str(Path(build.find_cmake()).with_name("ctest"))
    commands = [
        [
            ctest,
            "--test-dir",
            str(build.BUILD_DIR),
            "--build-config",
            build.CONFIGURATION,
            "--output-on-failure",
            "--no-tests=error",
        ],
        [sys.executable, str(TEST_DIR / "test_harvester.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_normal.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_settings.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_failures.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_features.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_video.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_broken_video.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_long_video.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_video_failures.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_schema.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_recorders.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_parts.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_package.py"), str(producer)],
        [sys.executable, str(TEST_DIR / "test_interfaces.py")],
        [sys.executable, str(TEST_DIR / "test_coverage.py")],
        [sys.executable, str(TEST_DIR / "test_check_files.py")],
    ]
    # Run all of them, so that one failure does not hide another.
    codes = [subprocess.run(command, check=False).returncode for command in commands]
    if any(codes):
        sys.exit("A test failed.")
    print("All tests passed.")


if __name__ == "__main__":
    main()
