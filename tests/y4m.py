"""Write videos in the format that the camera reads."""

from pathlib import Path

import numpy as np


def make_images(count: int, width: int, height: int) -> np.ndarray:
    """Return images without any order in their pixels, the same ones each time."""
    random = np.random.default_rng(1)
    return random.integers(0, 256, (count, height, width), dtype=np.uint8)


def write_video(
    file: Path, images: np.ndarray, rate: str = "25:1", rest: str = "Ip Cmono"
) -> None:
    """Write the images, with the frame rate as a fraction."""
    _, height, width = images.shape
    with file.open("wb") as stream:
        stream.write(f"YUV4MPEG2 W{width} H{height} F{rate} {rest}\n".encode())
        for image in images:
            stream.write(b"FRAME\n" + image.tobytes())
