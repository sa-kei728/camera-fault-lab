"""Test that no failure happens with samples/normal.yaml, which has none.

An application that is right has nothing to report with this file.
"""

import sys
import tempfile
from pathlib import Path

import numpy as np
from harvesters.core import Harvester
from patterns import ramp
from settings_file import use_settings

SETTINGS = Path(__file__).resolve().parent.parent / "samples" / "normal.yaml"
LOG = "faults.jsonl"
IMAGES = 1000
WIDTH = 640
HEIGHT = 480
FPS = 30
TIMEOUT_SECONDS = 10


def check_no_failures(producer: str, settings: Path) -> None:
    """Expect each image, with the right number, time, and pixels.

    Harvester skips an incomplete image, so that would be a gap in the numbers.
    """
    with use_settings(settings), Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        with harvester.create() as acquirer:
            acquirer.start()
            for number in range(1, IMAGES + 1):
                with acquirer.fetch(timeout=TIMEOUT_SECONDS) as buffer:
                    assert buffer.frame_id == number, (buffer.frame_id, number)
                    time = (number * 10**9 + FPS // 2) // FPS
                    assert buffer.timestamp_ns == time, (buffer.timestamp_ns, time)
                    image = buffer.payload.components[0].data.reshape(HEIGHT, WIDTH)
                    assert np.array_equal(image, ramp(number, WIDTH, HEIGHT)), number
            acquirer.stop()


def main() -> None:
    producer = sys.argv[1]
    with tempfile.TemporaryDirectory() as folder:
        # The sample, with a log to see that nothing is written into it.
        settings = Path(folder) / "settings.yaml"
        text = SETTINGS.read_text(encoding="utf-8")
        settings.write_text(f"{text}log: {LOG}\n", encoding="utf-8")
        check_no_failures(producer, settings)
        log = settings.with_name(LOG).read_text(encoding="utf-8")
        assert log == "", log
    print(f"Without failures in the settings, all {IMAGES} images came.")


if __name__ == "__main__":
    main()
