"""Test that the camera sends the images of a video, as an application sees it."""

import os
import shutil
import sys
import tempfile
from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path

import numpy as np
from harvesters.core import Harvester, ImageAcquirer
from settings_file import use_settings
from test_features import fetch_images, refused
from test_schema import SHELLS, read_description, validate
from test_settings import FOLDER, cameras_and_errors
from y4m import make_images, write_video

WIDTH, HEIGHT = 136, 66
IMAGES = make_images(90, WIDTH, HEIGHT)
VIDEO = "部品 1.y4m"
PATTERNS = ("GreyHorizontalRampMoving", "VerticalLineMoving", "FrameCounter")

# What does not go with a video, and the reason with its line.
MISTAKES = (
    ("width: 136", "3: width cannot be together with video, which decides it"),
    ("height: 66", "3: height cannot be together with video, which decides it"),
    ("pattern: ramp", "3: pattern cannot be together with video, which decides it"),
)
WRONG_FORMATS = (
    ("Ip C420jpeg", 'the pixels have to be Cmono, not "C420jpeg"'),
    ("It Cmono", 'the video has to be progressive (Ip), not "It"'),
)


@contextmanager
def open_camera(producer: str, file: Path) -> Iterator[ImageAcquirer]:
    """Open the camera with this settings file."""
    with use_settings(file), Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        with harvester.create() as acquirer:
            yield acquirer


def check_images(acquirer: ImageAcquirer, count: int, nanoseconds: int) -> None:
    """Expect the video from its start, again and again, at this distance."""
    acquirer.start()
    images = fetch_images(acquirer, count)
    acquirer.stop()
    for expected, (number, time, pixels) in enumerate(images, start=1):
        assert number == expected, (number, expected)
        assert time == images[0][1] + (number - 1) * nanoseconds, (number, time)
        image = IMAGES[(number - 1) % len(IMAGES)]
        assert np.array_equal(pixels, image), number


def check_fixed_features(acquirer: ImageAcquirer) -> None:
    """Expect the values of the video, and that nothing else can be written."""
    nodes = acquirer.remote_device.node_map
    for node, size, step in ((nodes.Width, WIDTH, 8), (nodes.Height, HEIGHT, 2)):
        assert (node.value, node.min, node.max) == (size, size, size)
        node.value = size
        for other in (size - step, size + step):
            with refused(f"{other} instead of {size}"):
                node.value = other
    assert nodes.TestPattern.value == "Off"
    nodes.TestPattern.value = "Off"
    for pattern in PATTERNS:
        with refused(pattern):
            nodes.TestPattern.value = pattern


def check_schema(acquirer: ImageAcquirer) -> None:
    """Validate the description XML, which is another one with a video."""
    description = read_description(acquirer.remote_device.port)
    assert f"<Max>{WIDTH}</Max>" in description, description
    shell = next(filter(None, map(shutil.which, SHELLS)), None)
    if shell is not None:  # test_schema.py tells when there is none
        assert validate(shell, [description]) == ["valid"]


def check_video(producer: str, folder: Path) -> None:
    """Expect every pixel of the video, also in the second acquisition."""
    file = folder / "動画.yaml"
    file.write_text(f"camera: {{video: {VIDEO}}}\npace: wait\n", encoding="utf-8")
    with open_camera(producer, file) as acquirer:
        assert acquirer.remote_device.node_map.AcquisitionFrameRate.value == 25
        check_fixed_features(acquirer)
        check_schema(acquirer)
        check_images(acquirer, 200, 40_000_000)
        check_images(acquirer, 2, 40_000_000)


def check_frame_rate(producer: str, folder: Path) -> None:
    """Expect the frame rate of the settings instead of the one of the video."""
    file = folder / "速さ.yaml"
    file.write_text(
        f"camera: {{fps: 10, video: {VIDEO}}}\npace: wait\n", encoding="utf-8"
    )
    with open_camera(producer, file) as acquirer:
        assert acquirer.remote_device.node_map.AcquisitionFrameRate.value == 10
        check_images(acquirer, 5, 100_000_000)


def check_mistakes(producer: str, folder: Path) -> None:
    """Expect no camera, and a text that says what is wrong and where."""
    file = folder / "間違い.yaml"

    def check(text: str, reason: str) -> None:
        file.write_text(text, encoding="utf-8")
        cameras, errors = cameras_and_errors(producer, file)
        assert cameras == "0", (text, cameras)
        assert f"camera-fault-lab: {file}:{reason}\n" in errors, (text, errors)

    for item, reason in MISTAKES:
        check(f"camera:\n  video: {VIDEO}\n  {item}\n", reason)
    video = folder / "other.y4m"
    for rest, reason in WRONG_FORMATS:
        write_video(video, IMAGES[:1], rest=rest)
        check("camera:\n  video: other.y4m\n", f'2: video "{video}": {reason}')


def main() -> None:
    producer = str(Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as parent:
        folder = Path(parent) / FOLDER
        folder.mkdir()
        write_video(folder / VIDEO, IMAGES)
        # Not the folder of the settings, where the video is.
        os.chdir(parent)
        try:
            check_video(producer, folder)
            check_frame_rate(producer, folder)
            check_mistakes(producer, folder)
        finally:
            os.chdir(Path(producer).parent)  # Windows cannot delete this folder
    print("The camera sends the video without a change, and nothing else.")


if __name__ == "__main__":
    main()
