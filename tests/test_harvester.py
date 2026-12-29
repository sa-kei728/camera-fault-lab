"""Test that Harvester finds the one camera and gets the right images from it."""

import sys

import numpy as np
from harvesters.core import Harvester

WIDTH = 320
HEIGHT = 240
TIMEOUT_SECONDS = 10
NUMBERS = [n for n in range(1, 32) if n != 10]  # the camera drops image 10


def expected_image(number: int) -> np.ndarray:
    """Return the test pattern: each pixel is the low byte of x + number."""
    row = ((np.arange(WIDTH) + number) % 256).astype(np.uint8)
    return np.tile(row, (HEIGHT, 1))


def main() -> None:
    producer = sys.argv[1]
    with Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        found = [(info.vendor, info.model) for info in harvester.device_info_list]
        assert found == [("CameraFaultLab", "FaultLabCamera")], found

        with harvester.create() as acquirer:
            nodes = acquirer.remote_device.node_map
            assert nodes.Width.value == WIDTH
            assert nodes.PixelFormat.value == "Mono8"

            for _ in range(2):  # each start begins again at number 1
                acquirer.start()
                for number in NUMBERS:
                    with acquirer.fetch(timeout=TIMEOUT_SECONDS) as buffer:
                        assert buffer.frame_id == number, (buffer.frame_id, number)
                        part = buffer.payload.components[0]
                        assert (part.width, part.height) == (WIDTH, HEIGHT)
                        image = part.data.reshape(part.height, part.width)
                        assert np.array_equal(image, expected_image(number))
                acquirer.stop()
    print("Harvester found one camera and got the right images.")


if __name__ == "__main__":
    main()
