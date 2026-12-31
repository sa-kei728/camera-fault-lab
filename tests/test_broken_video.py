"""Test what a video that does not work does to an application.

Each application is another process, because the reason is on its standard error
output, and because a crash has to show.
"""

import os
import subprocess
import sys
import tempfile
from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path

from settings_file import VARIABLE
from test_settings import FOLDER, cameras_and_errors

TIMEOUT_SECONDS = 60
WIDTH, HEIGHT = 256, 128
IMAGE = b"FRAME\n" + bytes(WIDTH * HEIGHT)
HEADER = b"YUV4MPEG2 W256 H128 F25:1 Ip A1:1 Cmono Xcomment\n"
VIDEO = "動画.y4m"
NOT_A_VIDEO = "this is not a video in the format Y4M"

# What is in the file, and why the camera cannot use it.
CONTENTS = (
    (b"", NOT_A_VIDEO),
    (b"RIFF" + bytes(1000), NOT_A_VIDEO),
    (b"YUV4MPEG2 " + b"X" * 10_000_000, NOT_A_VIDEO),
    (
        HEADER.replace(b"W256", b"W100000") + IMAGE,
        'the width has to be from 64 to 4096 in steps of 8, not "100000"',
    ),
    (
        HEADER.replace(b"H128", b"H127") + IMAGE,
        'the height has to be from 64 to 4096 in steps of 2, not "127"',
    ),
    (
        HEADER.replace(b"F25:1", b"F0:0") + IMAGE,
        'the frame rate has to be from 1 to 1000 images per second, not "0:0"',
    ),
    (HEADER, "the video has no images"),
    (HEADER + IMAGE + IMAGE[:-1], "image 2 is cut off or damaged"),
)

# Tries the videos one after the other: the number of cameras for each.
TRY_VIDEOS = """
import sys
from pathlib import Path
from harvesters.core import Harvester
producer, video, *sizes = sys.argv[1:]
whole = Path(video).read_bytes()
for size in map(int, sizes):
    Path(video).write_bytes(whole[:size])
    with Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        print(len(harvester.device_info_list))
"""

# The file loses its end while the application receives images.
SHORTEN_VIDEO = """
import os
import sys
from genicam import gentl
from harvesters.core import Harvester
producer, video, size = sys.argv[1:]
with Harvester() as harvester:
    harvester.add_file(producer, check_existence=True)
    harvester.update()
    acquirer = harvester.create()
    acquirer.start()
    for number in range(1, 6):
        if number == 3:
            os.truncate(video, int(size))
        try:
            with acquirer.fetch(timeout=10) as buffer:
                print(buffer.frame_id)
        except gentl.IoException:
            print("IoException")
            break
    for _ in range(2):  # the first one fails, as after a disconnect
        try:
            acquirer.destroy()
        except gentl.IoException:
            pass
"""


def run_application(code: str, settings: Path, *arguments: str) -> tuple[str, str]:
    """Return the output of this program, which has to end without a crash."""
    environment = os.environ | {VARIABLE: str(settings)}
    result = subprocess.run(
        [sys.executable, "-c", code, *arguments],
        check=False,
        capture_output=True,
        encoding="utf-8",
        timeout=TIMEOUT_SECONDS,
        env=environment,
    )
    assert result.returncode == 0, (result.returncode, result.stderr)
    return result.stdout, result.stderr


@contextmanager
def unreadable(file: Path) -> Iterator[None]:
    """Take away the permission to read this file, also from its owner."""
    if sys.platform == "win32":
        everyone = "*S-1-1-0"
        icacls = ["icacls", str(file)]
        subprocess.run([*icacls, "/deny", f"{everyone}:(RD)"], check=True)
        yield
        subprocess.run([*icacls, "/remove:d", everyone], check=True)
    else:
        file.chmod(0)
        yield
        file.chmod(0o600)


def check_reasons(producer: str, settings: Path, video: Path) -> None:
    """Expect no camera, and the reason with the line of the video."""

    def check(reason: str) -> None:
        cameras, errors = cameras_and_errors(producer, settings)
        assert cameras == "0", (reason, cameras)
        line = f'camera-fault-lab: {settings}:2: video "{video}": {reason}\n'
        assert line in errors, (line, errors)

    check("there is no such file")
    for content, reason in CONTENTS:
        video.write_bytes(content)
        check(reason)
    video.write_bytes(HEADER + IMAGE)
    if sys.platform != "win32" and os.geteuid() == 0:
        print("Not tested: root can read a file without the permission.")
        return
    with unreadable(video):
        check("the file cannot be read")


def check_short_files(producer: str, settings: Path, video: Path) -> None:
    """Expect no crash wherever the file ends, and a camera only at its end."""
    whole = HEADER + IMAGE
    video.write_bytes(whole)
    sizes = [*range(len(HEADER) + len(b"FRAME\n") + 2), len(whole) - 1, len(whole)]
    output, _ = run_application(
        TRY_VIDEOS, settings, producer, str(video), *map(str, sizes)
    )
    assert output.split() == ["0"] * (len(sizes) - 1) + ["1"], output


def check_shortened_video(producer: str, settings: Path, video: Path) -> None:
    """Expect the images that are left, then an error and its reason once."""
    video.write_bytes(HEADER + 5 * IMAGE)
    size = len(HEADER + 2 * IMAGE) + 100
    output, errors = run_application(
        SHORTEN_VIDEO, settings, producer, str(video), str(size)
    )
    assert output.split() == ["1", "2", "IoException"], output
    line = f'camera-fault-lab: video "{video}": image 3 cannot be read any more\n'
    assert errors.count(line) == 1, (line, errors)


def main() -> None:
    producer = str(Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as parent:
        folder = Path(parent) / FOLDER
        folder.mkdir()
        settings = folder / "設定.yaml"
        settings.write_text(
            f"camera:\n  video: {VIDEO}\npace: wait\n", encoding="utf-8"
        )
        video = folder / VIDEO
        check_reasons(producer, settings, video)
        check_short_files(producer, settings, video)
        check_shortened_video(producer, settings, video)
    print("A video that does not work gives a reason, and no crash.")


if __name__ == "__main__":
    main()
