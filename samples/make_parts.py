"""Make a video of parts on a belt, and the right answers about them.

The folder gets four files: the video, the answers, and two settings files for
the camera, one without failures and one with two. They have the same bytes each
time and on each computer, so everybody can compare results.
"""

import argparse
import json
from pathlib import Path

import numpy as np

WIDTH = 480
HEIGHT = 272
IMAGES = 90
FRAMES_PER_SECOND = 15
SPEED = 40  # pixels from one image to the next
CENTER = 136  # the row in the middle of the belt
GATE = 240  # the column where the application looks at a part

BACKGROUND = 40
BELT = 78
BELT_LINE = 62
PART_EDGE = 170
PART = 215

# The number of the image that shows the part at the gate, and if it is good.
PARTS = {
    8: True,
    16: True,
    23: False,
    31: True,
    40: True,
    47: True,
    55: False,
    64: True,
    72: True,
    81: True,
}

NORMAL = """\
# Sends the parts without failures. See docs/interfaces/settings.md.
camera: {video: parts.y4m}
pace: wait
"""
FAULTS = """\
# Loses the good part of image 31, and the bad part of image 55.
# See docs/interfaces/settings.md.
camera: {video: parts.y4m}
pace: wait
faults:
  - {frame: 31, kind: incomplete, filled: 0.5}
  - {frame: 55, kind: drop}
"""


def draw(number: int) -> np.ndarray:
    """Return the image with this number. All numbers are whole ones."""
    y, x = np.mgrid[0:HEIGHT, 0:WIDTH]
    image = np.full((HEIGHT, WIDTH), BACKGROUND, np.uint8)
    belt = abs(y - CENTER) < 66
    image[belt] = BELT
    image[belt & ((x - number * SPEED) % 80 < 4)] = BELT_LINE
    for at_gate, good in PARTS.items():
        column = GATE + (number - at_gate) * SPEED
        distance = (x - column) ** 2 + (y - CENTER) ** 2
        image[distance < 34**2] = PART_EDGE
        image[distance < 28**2] = PART
        if not good:  # a piece is missing at the upper right
            image[(x - column - 20) ** 2 + (y - CENTER + 14) ** 2 < 15**2] = BELT
    return image


def write_video(file: Path) -> None:
    header = f"YUV4MPEG2 W{WIDTH} H{HEIGHT} F{FRAMES_PER_SECOND}:1 Ip A1:1 Cmono\n"
    with file.open("wb") as video:
        video.write(header.encode("ascii"))
        for number in range(1, IMAGES + 1):
            video.write(b"FRAME\n" + draw(number).tobytes())


def make(folder: Path) -> None:
    folder.mkdir(parents=True, exist_ok=True)
    write_video(folder / "parts.y4m")
    parts = [{"image": number, "good": good} for number, good in PARTS.items()]
    texts = {
        "answers.json": json.dumps({"images": IMAGES, "parts": parts}, indent=2) + "\n",
        "normal.yaml": NORMAL,
        "faults.yaml": FAULTS,
    }
    for name, text in texts.items():
        (folder / name).write_text(text, encoding="utf-8", newline="\n")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path, help="where to write the files")
    folder = parser.parse_args().folder
    make(folder)
    print(f"{folder} に、{IMAGES}枚の動画と、部品{len(PARTS)}個の正解を作りました。")


if __name__ == "__main__":
    main()
