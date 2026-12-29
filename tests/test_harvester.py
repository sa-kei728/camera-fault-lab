"""Test that Harvester finds the one camera and gets an image from it."""

import sys

import numpy as np
from harvesters.core import Harvester

WIDTH = 320
HEIGHT = 240
TIMEOUT_SECONDS = 10


def expected_image() -> np.ndarray:
    """Return the fixed image: each pixel is the low byte of x + y."""
    y, x = np.indices((HEIGHT, WIDTH))
    return ((x + y) % 256).astype(np.uint8)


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

            acquirer.start()
            with acquirer.fetch(timeout=TIMEOUT_SECONDS) as buffer:
                part = buffer.payload.components[0]
                assert (part.width, part.height) == (WIDTH, HEIGHT)
                image = part.data.reshape(part.height, part.width)
                assert np.array_equal(image, expected_image())
            acquirer.stop()
    print("Harvester found one camera and got the right image.")


if __name__ == "__main__":
    main()
