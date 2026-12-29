"""Test the two recorders in samples/, without failures and with a dropped image.

The same tests run on both. Without failures, both have to report a success.
With the dropped image, the test has to fail for the one that does not look at
the numbers of the images, and to pass for the one that does.
"""

import subprocess
import sys
import tempfile
from pathlib import Path

from settings_file import use_settings

SAMPLES = Path(__file__).resolve().parent.parent / "samples"
NORMAL = SAMPLES / "normal.yaml"
DROP = SAMPLES / "drop.yaml"
DROPPED = 10  # in this file
IMAGES = 30
PIXELS = 640 * 480
FRAME_MARK = b"FRAME\n"
FRAME_BYTES = len(FRAME_MARK) + PIXELS * 3 // 2
TIMEOUT_SECONDS = 60


def record(
    app: str, producer: str, settings: Path, count: int
) -> tuple[int, str, list[int]]:
    """Return the exit code, the output, and the numbers of the saved images."""
    with use_settings(settings), tempfile.TemporaryDirectory() as folder:
        video = Path(folder) / "video.y4m"
        result = subprocess.run(
            [
                sys.executable,
                "-X",
                "utf8",
                str(SAMPLES / app),
                producer,
                str(video),
                "--count",
                str(count),
            ],
            check=False,
            capture_output=True,
            encoding="utf-8",
            timeout=TIMEOUT_SECONDS,
        )
        assert not result.stderr, result.stderr
        _, frames = video.read_bytes().split(b"\n", 1)
    assert len(frames) % FRAME_BYTES == 0, len(frames)
    # The first pixel of the test pattern is the number of the image.
    numbers = [
        frames[start + len(FRAME_MARK)] for start in range(0, len(frames), FRAME_BYTES)
    ]
    return result.returncode, result.stdout, numbers


def reports_the_gap(app: str, producer: str) -> bool:
    """Return whether the application says that the dropped image is missing."""
    code, output, _ = record(app, producer, DROP, IMAGES)
    return code != 0 and f"番号 {DROPPED} の" in output


def check_recorder_without_failures(app: str, producer: str) -> None:
    """Expect all images, and a report of a success."""
    code, output, numbers = record(app, producer, NORMAL, IMAGES)
    assert code == 0 and f"成功: {IMAGES}枚" in output, (app, code, output)
    assert numbers == list(range(1, IMAGES + 1)), (app, numbers)


def main() -> None:
    producer = sys.argv[1]
    saved = [n for n in range(1, IMAGES + 2) if n != DROPPED]
    for app in ("recorder_before.py", "recorder_after.py"):
        check_recorder_without_failures(app, producer)
        # Before the dropped image, both have to be right.
        code, _, numbers = record(app, producer, DROP, DROPPED - 1)
        assert (code, numbers) == (0, list(range(1, DROPPED))), (app, code, numbers)
        # Both save 30 images, and one number is not there.
        _, _, numbers = record(app, producer, DROP, IMAGES)
        assert numbers == saved, (app, numbers)

    assert not reports_the_gap("recorder_before.py", producer)
    assert reports_the_gap("recorder_after.py", producer)
    print("The test catches the recorder that does not look at the numbers.")


if __name__ == "__main__":
    main()
