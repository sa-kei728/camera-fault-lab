"""Count the parts of the video of make_parts.py, and find the bad ones.

At the end, this compares its results with the right answers. It does not look
for missing images, so it does not notice when it misses a part. The answers do.
"""

import argparse
import json
import sys
from pathlib import Path

import numpy as np
from video import FETCH_TIMEOUT_SECONDS, started_camera

# The part of the image where a part is judged.
ROWS = slice(90, 182)
COLUMNS = slice(195, 285)
BRIGHT = 150  # a part is brighter than this, and the belt is not
MIDDLE = 45  # of the columns above
OFF_MIDDLE = 25  # a part is judged when it is nearer to the middle than this
WHOLE_WIDTH = 60  # less than this is a part that is only half in the columns
GOOD_PIXELS = 3500  # a part with a missing piece has about 3000

NAMES = {True: "良品", False: "不良", None: "見ていない"}


def judge(image: np.ndarray) -> bool | None:
    """Return if the part in the middle is good, or None without a part."""
    bright = image[ROWS, COLUMNS] > BRIGHT
    columns = np.flatnonzero(bright.any(axis=0))
    if columns.size == 0:
        return None
    left, right = int(columns[0]), int(columns[-1])
    if right - left < WHOLE_WIDTH or abs((left + right) / 2 - MIDDLE) > OFF_MIDDLE:
        return None
    return int(bright.sum()) > GOOD_PIXELS


def judge_all(producer: str, images: int) -> dict[int, bool]:
    """Return the results by the number of the image, for one time of the video."""
    results: dict[int, bool] = {}
    number = 0
    with started_camera(producer) as camera:
        while number < images:
            with camera.fetch(timeout=FETCH_TIMEOUT_SECONDS) as buffer:
                number = buffer.frame_id
                view = buffer.payload.components[0]
                good = judge(view.data.reshape(view.height, view.width))
            if good is not None and number <= images:
                results[number] = good
    return results


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("producer", help="the .cti file of the camera")
    parser.add_argument("answers", type=Path, help="answers.json of make_parts.py")
    args = parser.parse_args()
    truth = json.loads(args.answers.read_text(encoding="utf-8"))
    answers = {part["image"]: part["good"] for part in truth["parts"]}

    results = judge_all(args.producer, truth["images"])
    bad = list(results.values()).count(False)
    print(f"部品 {len(results)}個、うち不良 {bad}個")
    different = [
        number
        for number in sorted(answers.keys() | results.keys())
        if answers.get(number) != results.get(number)
    ]
    for number in different:
        right, result = NAMES[answers.get(number)], NAMES[results.get(number)]
        print(f"違い: 番号 {number} の部品。正解は{right}、アプリの結果は{result}")
    if different:
        return 1
    print("すべて正解と一致しました。")
    return 0


if __name__ == "__main__":
    sys.exit(main())
