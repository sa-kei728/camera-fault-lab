"""Test that a long video needs no more memory, and works to its last image."""

import ctypes
import os
import subprocess
import sys
import tempfile
from ctypes import wintypes
from pathlib import Path

import numpy as np
from harvesters.core import Harvester
from settings_file import VARIABLE, use_settings
from y4m import make_images

TIMEOUT_SECONDS = 120
MEGABYTE = 1_000_000
# How much more memory the longer video may need. D-40 has the measurements.
LIMIT_BYTES = 4 * MEGABYTE
BEFORE_IMAGE = b"FRAME\n"


class ProcessMemoryCounters(ctypes.Structure):
    """PROCESS_MEMORY_COUNTERS of Windows."""

    _fields_ = (
        ("cb", wintypes.DWORD),
        ("PageFaultCount", wintypes.DWORD),
        ("PeakWorkingSetSize", ctypes.c_size_t),
        ("others", ctypes.c_size_t * 7),
    )


def peak_memory() -> int:
    """Return the most bytes that this process has had in memory."""
    if sys.platform == "win32":
        kernel = ctypes.WinDLL("kernel32")
        kernel.GetCurrentProcess.restype = wintypes.HANDLE
        kernel.K32GetProcessMemoryInfo.argtypes = (
            wintypes.HANDLE,
            ctypes.POINTER(ProcessMemoryCounters),
            wintypes.DWORD,
        )
        counters = ProcessMemoryCounters()
        size = ctypes.sizeof(counters)
        process = kernel.GetCurrentProcess()
        assert kernel.K32GetProcessMemoryInfo(process, counters, size)
        return counters.PeakWorkingSetSize
    # Not getrusage, whose value can come from the process that started this one.
    status = Path("/proc/self/status").read_text(encoding="utf-8")
    line = next(line for line in status.splitlines() if line.startswith("VmHWM:"))
    return int(line.split()[1]) * 1024


def write_long_video(file: Path, count: int, first: np.ndarray) -> np.ndarray:
    """Write black images between two others, and return the last one.

    The file system does not store the black part, so the file needs little space.
    """
    last = first[::-1, ::-1]
    height, width = first.shape
    header = f"YUV4MPEG2 W{width} H{height} F30:1 Cmono\n".encode()
    step = len(BEFORE_IMAGE) + first.size
    file.touch()
    if sys.platform == "win32":
        subprocess.run(["fsutil", "sparse", "setflag", str(file)], check=True)
    with file.open("r+b") as stream:
        stream.write(header)
        for index in range(count):
            stream.seek(len(header) + index * step)
            stream.write(BEFORE_IMAGE)
            if index in (0, count - 1):
                stream.write((last if index else first).tobytes())
    return last


def receive(producer: str, count: int, expected: dict[int, np.ndarray]) -> None:
    """Receive so many images, and compare these ones and the size of all."""
    with Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        with harvester.create() as acquirer:
            acquirer.start()
            for number in range(1, count + 1):
                with acquirer.fetch(timeout=10) as buffer:
                    assert buffer.frame_id == number, (buffer.frame_id, number)
                    image = buffer.payload.components[0]
                    pixels = image.data.reshape(image.height, image.width)
                    if number in expected:
                        assert np.array_equal(pixels, expected[number]), number
                    else:
                        assert not pixels.any(), number
            acquirer.stop()


def settings_for(video: Path) -> Path:
    """Write the settings that send this video, and return their file."""
    file = video.with_suffix(".yaml")
    file.write_text(f"camera: {{video: {video.name}}}\npace: wait\n", encoding="utf-8")
    return file


def play(producer: str, count: int) -> None:
    """Receive the whole video, and print the memory that this process needed."""
    first = make_images(1, 640, 480)[0]
    receive(producer, count, {1: first, count: first[::-1, ::-1]})
    print(peak_memory())


def memory_for(producer: str, folder: Path, megabytes: int) -> int:
    """Return the memory of another process that receives a video of this size."""
    first = make_images(1, 640, 480)[0]
    count = megabytes * MEGABYTE // first.size
    video = folder / f"{megabytes}.y4m"
    write_long_video(video, count, first)
    result = subprocess.run(
        [sys.executable, __file__, producer, str(count)],
        check=True,
        stdout=subprocess.PIPE,
        encoding="utf-8",
        timeout=TIMEOUT_SECONDS,
        env=os.environ | {VARIABLE: str(settings_for(video))},
    )
    return int(result.stdout)


def check_memory(producer: str, folder: Path) -> None:
    """Expect about the same memory for a video that is ten times as long."""
    short, long = (memory_for(producer, folder, size) for size in (20, 200))
    print(f"Peak memory: {short} bytes with 20 MB, {long} bytes with 200 MB.")
    assert long - short <= LIMIT_BYTES, (short, long)


def check_large_file(producer: str, folder: Path) -> None:
    """Expect the last image of a file whose size needs more than 32 bits."""
    first = make_images(1, 4096, 4096)[0]
    count = 2**32 // first.size + 2
    video = folder / "large.y4m"
    last = write_long_video(video, count, first)
    assert video.stat().st_size - first.size > 2**32
    with use_settings(settings_for(video)):
        receive(producer, count + 1, {1: first, count: last, count + 1: first})


def main() -> None:
    producer = str(Path(sys.argv[1]).resolve())
    if len(sys.argv) == 3:
        play(producer, int(sys.argv[2]))
        return
    with tempfile.TemporaryDirectory() as parent:
        folder = Path(parent)
        check_memory(producer, folder)
        check_large_file(producer, folder)
    print("A long video needs no more memory, and works to its last image.")


if __name__ == "__main__":
    main()
