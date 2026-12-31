"""Test that the camera begins as its settings file says, or not at all.

tests/settings_test.cpp has the details of the file. This is about what an
application gets: the camera, or no camera and a reason on the standard error.
"""

import json
import subprocess
import sys
import tempfile
from pathlib import Path

from harvesters.core import Harvester
from settings_file import use_settings

TIMEOUT_SECONDS = 60
FOLDER = "a folder 設定 カメラ"
# The mistakes of the requirement CFG-02, each with its line and reason.
MISTAKES = (
    ("pace: wait\nfault: []\n", '2: unknown name "fault" in the settings'),
    ("pace: wait\nlog: a\npace: wait\n", "3: pace is there twice"),
    (
        "camera:\n  width: 5000\n",
        '2: width has to be an integer from 64 to 4096 in steps of 8, not "5000"',
    ),
    (
        "faults:\n  - {frame: 7, kind: drop}\n  - {frame: 7, kind: disconnect}\n",
        "3: image 7 has two failures at the same start",
    ),
)
COUNT_CAMERAS = """
import sys
from harvesters.core import Harvester
with Harvester() as harvester:
    harvester.add_file(sys.argv[1], check_existence=True)
    harvester.update()
    print(len(harvester.device_info_list))
"""


def check_without_settings(producer: str) -> None:
    """Expect the values that docs/interfaces/settings.md promises."""
    with use_settings(None), Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        with harvester.create() as acquirer:
            nodes = acquirer.remote_device.node_map
            assert (nodes.Width.value, nodes.Height.value) == (640, 480)
            assert nodes.AcquisitionFrameRate.value == 30
            acquirer.start()
            with acquirer.fetch(timeout=TIMEOUT_SECONDS) as buffer:
                assert buffer.frame_id == 1, buffer.frame_id
            acquirer.stop()


def check_with_settings(producer: str, folder: Path) -> None:
    """Expect the camera, the failure, and the log of the file."""
    file = folder / "失敗 1.yaml"
    file.write_text(
        "camera: {width: 128, height: 64, fps: 5, pattern: counter}\n"
        "pace: wait\n"
        "log: 記録.jsonl\n"
        "faults:\n"
        "  - {frame: 2, kind: drop}\n",
        encoding="utf-8",
    )
    with use_settings(file), Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        with harvester.create() as acquirer:
            nodes = acquirer.remote_device.node_map
            assert (nodes.Width.value, nodes.Height.value) == (128, 64)
            assert nodes.AcquisitionFrameRate.value == 5
            assert nodes.TestPattern.value == "FrameCounter"
            acquirer.start()
            for number in (1, 3, 4):
                with acquirer.fetch(timeout=TIMEOUT_SECONDS) as buffer:
                    assert buffer.frame_id == number, (buffer.frame_id, number)
            acquirer.stop()
    log = (folder / "記録.jsonl").read_text(encoding="utf-8")
    assert json.loads(log) == {
        "format": 1,
        "start": 1,
        "frame": 2,
        "kind": "drop",
    }, log


def cameras_and_errors(producer: str, file: Path) -> tuple[str, str]:
    """Return how many cameras another process finds, and its standard error."""
    with use_settings(file):
        result = subprocess.run(
            [sys.executable, "-c", COUNT_CAMERAS, producer],
            check=True,
            capture_output=True,
            encoding="utf-8",
            timeout=TIMEOUT_SECONDS,
        )
    return result.stdout.strip(), result.stderr


def check_mistakes(producer: str, folder: Path) -> None:
    """Expect no camera, and a text that says what is wrong and where."""
    file = folder / "間違い.yaml"
    for text, reason in MISTAKES:
        file.write_text(text, encoding="utf-8")
        cameras, errors = cameras_and_errors(producer, file)
        assert cameras == "0", (text, cameras)
        assert f"camera-fault-lab: {file}:{reason}\n" in errors, (text, errors)
    file.write_text("log: missing/a.jsonl\n", encoding="utf-8")
    cameras, errors = cameras_and_errors(producer, file)
    assert cameras == "0", cameras
    log = folder / "missing" / "a.jsonl"
    assert f"{file}:1: cannot write the log {log}\n" in errors, errors


def main() -> None:
    producer = sys.argv[1]
    with tempfile.TemporaryDirectory() as parent:
        folder = Path(parent) / FOLDER
        folder.mkdir()
        check_with_settings(producer, folder)  # the first acquisition, for its log
        check_mistakes(producer, folder)
    # After the other file, so that nothing of it may stay.
    check_without_settings(producer)
    print("The camera follows its settings file, and says what is wrong in it.")


if __name__ == "__main__":
    main()
