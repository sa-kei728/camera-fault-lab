"""Test that the four failures work with a video as they do with a test pattern."""

import json
import sys
import tempfile
from pathlib import Path

import numpy as np
from test_failures import FPS, HEIGHT, WIDTH, check_repeated_runs
from y4m import make_images, write_video

# The video is shorter than each start, so the failures go on when it repeats.
IMAGES = make_images(5, WIDTH, HEIGHT)


def pixels_of_video(number: int) -> np.ndarray:
    return IMAGES[(number - 1) % len(IMAGES)]


def check_failures_of_video(producer: str) -> None:
    """Expect the same as with a test pattern, but with the pixels of the video."""
    with tempfile.TemporaryDirectory() as folder:
        video = Path(folder) / "video.y4m"
        write_video(video, IMAGES, rate=f"{FPS}:1")
        camera = f"camera: {{video: {json.dumps(str(video))}}}\n"
        check_repeated_runs(producer, camera, pixels_of_video)


def main() -> None:
    check_failures_of_video(sys.argv[1])
    print("The four failures work with a video, the same way each time.")


if __name__ == "__main__":
    main()
