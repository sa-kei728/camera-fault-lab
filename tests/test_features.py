"""Test the features of the camera the way an application sees them."""

import sys
from collections.abc import Iterator
from contextlib import contextmanager
from typing import Any

import numpy as np
from genicam import genapi
from harvesters.core import Harvester, ImageAcquirer

TIMEOUT_SECONDS = 10

# Each feature that the requirements name, with its type in the SFNC.
TYPES = {
    "Width": genapi.EInterfaceType.intfIInteger,
    "Height": genapi.EInterfaceType.intfIInteger,
    "PixelFormat": genapi.EInterfaceType.intfIEnumeration,
    "PayloadSize": genapi.EInterfaceType.intfIInteger,
    "ExposureTime": genapi.EInterfaceType.intfIFloat,
    "AcquisitionFrameRate": genapi.EInterfaceType.intfIFloat,
    "AcquisitionMode": genapi.EInterfaceType.intfIEnumeration,
    "AcquisitionStart": genapi.EInterfaceType.intfICommand,
    "AcquisitionStop": genapi.EInterfaceType.intfICommand,
    "TLParamsLocked": genapi.EInterfaceType.intfIInteger,
    "TestPattern": genapi.EInterfaceType.intfIEnumeration,
    "DeviceVendorName": genapi.EInterfaceType.intfIString,
    "DeviceModelName": genapi.EInterfaceType.intfIString,
    "DeviceSerialNumber": genapi.EInterfaceType.intfIString,
}

DEFAULTS = {
    "Width": 640,
    "Height": 480,
    "PixelFormat": "Mono8",
    "PayloadSize": 640 * 480,
    "ExposureTime": 10000,
    "AcquisitionFrameRate": 30,
    "AcquisitionMode": "Continuous",
    "TLParamsLocked": 0,
    "TestPattern": "GreyHorizontalRampMoving",
}

# (values at the edges, values just outside or between two steps)
EDGES = {
    "Width": ((64, 72, 4096), (0, 56, 63, 65, 68, 4095, 4097, 4104)),
    "Height": ((64, 66, 4096), (0, 62, 63, 65, 4095, 4097, 4098)),
    "ExposureTime": ((1, 1.5, 1_000_000), (0, 0.999, 1_000_000.5, -1)),
    "AcquisitionFrameRate": ((1, 29.97, 1000), (0, 0.999, 1000.5, -1)),
    "PixelFormat": (("Mono8",), ("RGB8", "Mono10")),
    "TestPattern": (("GreyHorizontalRampMoving",), ("Off", "NoSuchPattern")),
    "AcquisitionMode": (("Continuous",), ("SingleFrame",)),
}

FIXED_WHILE_ACQUIRING = (
    "Width",
    "Height",
    "PixelFormat",
    "TestPattern",
    "AcquisitionMode",
    "AcquisitionFrameRate",
)


@contextmanager
def refused(what: str) -> Iterator[None]:
    """Expect that the block raises an error of GenApi."""
    try:
        yield
    except genapi.GenericException:
        return
    raise AssertionError(f"{what} was accepted")


def check_types_and_defaults(nodes: Any) -> None:
    for name, interface_type in TYPES.items():
        actual = getattr(nodes, name).node.principal_interface_type
        assert actual == interface_type, (name, actual)
    for name, default in DEFAULTS.items():
        assert getattr(nodes, name).value == default, name


def check_edges(nodes: Any) -> None:
    for name, (accepted, rejected) in EDGES.items():
        feature = getattr(nodes, name)
        for value in accepted:
            feature.value = value
            assert feature.value == value, (name, value, feature.value)
        for value in rejected:
            before = feature.value
            with refused(f"{name} = {value}"):
                feature.value = value
            assert feature.value == before, (name, value)
        if name in DEFAULTS:
            feature.value = DEFAULTS[name]


def fetch_images(acquirer: ImageAcquirer, count: int) -> list[np.ndarray]:
    images = []
    for _ in range(count):
        with acquirer.fetch(timeout=TIMEOUT_SECONDS) as buffer:
            part = buffer.payload.components[0]
            images.append(part.data.reshape(part.height, part.width).copy())
    return images


def check_size_of_images(acquirer: ImageAcquirer) -> None:
    nodes = acquirer.remote_device.node_map
    nodes.Width.value, nodes.Height.value = 72, 66
    assert nodes.PayloadSize.value == 72 * 66
    acquirer.start()
    assert fetch_images(acquirer, 1)[0].shape == (66, 72)
    acquirer.stop()


def check_fixed_while_acquiring(acquirer: ImageAcquirer) -> None:
    nodes = acquirer.remote_device.node_map
    acquirer.start()
    for name in FIXED_WHILE_ACQUIRING:
        feature = getattr(nodes, name)
        with refused(f"{name} during an acquisition"):
            feature.value = feature.value
    acquirer.stop()
    for name in FIXED_WHILE_ACQUIRING:
        feature = getattr(nodes, name)
        feature.value = feature.value


def check_exposure_changes_nothing(acquirer: ImageAcquirer) -> None:
    """Take the same images with three exposure times, one set while it runs."""
    exposure_time = acquirer.remote_device.node_map.ExposureTime
    series = []
    for before, during in ((1, 1), (1_000_000, 1_000_000), (1, 1_000_000)):
        exposure_time.value = before
        acquirer.start()
        images = fetch_images(acquirer, 2)
        exposure_time.value = during
        images += fetch_images(acquirer, 2)
        acquirer.stop()
        series.append(np.stack(images))
    assert np.array_equal(series[0], series[1])
    assert np.array_equal(series[0], series[2])


def main() -> None:
    with Harvester() as harvester:
        harvester.add_file(sys.argv[1], check_existence=True)
        harvester.update()
        with harvester.create() as acquirer:
            nodes = acquirer.remote_device.node_map
            check_types_and_defaults(nodes)
            check_edges(nodes)
            check_size_of_images(acquirer)
            check_fixed_while_acquiring(acquirer)
            check_exposure_changes_nothing(acquirer)
    print("The features have the right types, limits, and locks.")


if __name__ == "__main__":
    main()
