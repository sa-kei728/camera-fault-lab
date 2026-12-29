"""Test that Harvester finds the one camera and gets the right images from it."""

import sys
from pathlib import Path

import genicam
import numpy as np
from genicam import gentl
from harvesters.core import Harvester
from patterns import ramp
from settings_file import use_settings

WIDTH = 640
HEIGHT = 480
TIMEOUT_SECONDS = 10
DROPPED = 10  # in the settings file
SETTINGS = Path(__file__).resolve().parent.parent / "samples" / "drop.yaml"
NUMBERS = [n for n in range(1, 32) if n != DROPPED]


def check_second_open(producer: str) -> None:
    """Expect the same error as from viky, the camera that comes with genicam."""
    viky = str(Path(genicam.__file__).parent / "viky.cti")
    for path in (producer, viky):
        with Harvester() as harvester:
            harvester.add_file(path, check_existence=True)
            harvester.update()
            with harvester.create():
                try:
                    harvester.create()
                except gentl.ResourceInUseException:
                    continue
                raise AssertionError(f"{path} was opened twice")


def main() -> None:
    producer = sys.argv[1]
    with use_settings(SETTINGS), Harvester() as harvester:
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
                        assert np.array_equal(image, ramp(number, WIDTH, HEIGHT))
                acquirer.stop()
    check_second_open(producer)
    print("Harvester found one camera and got the right images.")


if __name__ == "__main__":
    main()
