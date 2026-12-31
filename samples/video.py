"""What the samples share: the start of the camera, and a writer of videos.

The writer makes a Y4M file: uncompressed, and simple enough to write by hand.
"""

import argparse
from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path
from typing import BinaryIO

from harvesters.core import Harvester, ImageAcquirer

FETCH_TIMEOUT_SECONDS = 5
FRAMES_PER_SECOND = 30
NO_COLOR = 128


def read_arguments(description: str | None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument("producer", help="the .cti file of the camera")
    parser.add_argument("output", type=Path, help="the .y4m file to write")
    parser.add_argument("--count", type=int, default=30, help="number of images")
    return parser.parse_args()


@contextmanager
def started_camera(producer: str) -> Iterator[ImageAcquirer]:
    """Open the first camera of the producer, and stop it at the end."""
    with Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        with harvester.create() as camera:
            camera.start()
            yield camera
            camera.stop()


class VideoWriter:
    """Write gray images of one size into a video."""

    def __init__(self, file: BinaryIO, width: int, height: int) -> None:
        self._file = file
        # Y4M has two planes for the color, each with a quarter of the pixels.
        self._color = bytes([NO_COLOR]) * (width * height // 2)
        header = f"YUV4MPEG2 W{width} H{height} F{FRAMES_PER_SECOND}:1 Ip A1:1 C420jpeg"
        file.write(header.encode("ascii") + b"\n")

    def write(self, gray: bytes) -> None:
        self._file.write(b"FRAME\n" + gray + self._color)
