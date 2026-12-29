"""Change Width of the virtual camera viky, and receive three images.

The description XML of the camera goes to tmp/viky.xml, which Git ignores.
With --address, the script also reads four bytes from that address of the
camera before and after it changes Width.
"""

import argparse
from pathlib import Path

import genicam
from genicam.gentl import Port
from harvesters.core import Harvester, ImageAcquirer

IMAGE_COUNT = 3
FETCH_TIMEOUT_SECONDS = 5
REGISTER_BYTES = 4
XML_PATH = Path(__file__).resolve().parent.parent / "tmp" / "viky.xml"


def save_xml(port: Port) -> None:
    """Read the description XML from the camera, and write it to XML_PATH."""
    # The URL looks like "local:<file name>;<address>;<size>", both in hex.
    _, address, size = port.url_info_list[0].url.split(";")
    _, data = port.read(int(address, 16), int(size, 16))
    XML_PATH.parent.mkdir(exist_ok=True)
    XML_PATH.write_bytes(data)
    print(f"説明XML: {XML_PATH.name} ({len(data)} バイト)")


def print_state(when: str, camera: ImageAcquirer, address: int | None) -> None:
    """Print Width as a feature and, with an address, as bytes of a register."""
    line = f"{when}: Width = {camera.remote_device.node_map.Width.value}"
    if address is not None:
        _, data = camera.remote_device.port.read(address, REGISTER_BYTES)
        line += f", レジスタ {address:#x} = {data.hex(' ')}"
    print(line)


def grab(camera: ImageAcquirer) -> None:
    """Receive IMAGE_COUNT images, and print the size of each."""
    camera.start()
    for number in range(1, IMAGE_COUNT + 1):
        with camera.fetch(timeout=FETCH_TIMEOUT_SECONDS) as buffer:
            image = buffer.payload.components[0]
            print(
                f"画像{number}: {image.width} x {image.height}, "
                f"{image.data_format}, {image.data.nbytes} バイト"
            )
    camera.stop()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--width", type=int, default=320)
    parser.add_argument("--address", type=lambda text: int(text, 0))
    args = parser.parse_args()

    with Harvester() as harvester:
        harvester.add_file(str(Path(genicam.__file__).parent / "viky.cti"))
        harvester.update()
        print(f"見つかったカメラ: {len(harvester.device_info_list)} 台")
        with harvester.create(0) as camera:
            save_xml(camera.remote_device.port)
            print_state("変更前", camera, args.address)
            camera.remote_device.node_map.Width.value = args.width
            print_state("変更後", camera, args.address)
            grab(camera)


if __name__ == "__main__":
    main()
