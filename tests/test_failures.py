"""Test the four failures of a settings file, as Harvester gets them.

The camera counts its starts from when its file was loaded, so each application
here is a process of its own: this file, with the name of what it does.
"""

import _ctypes
import ctypes
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import time
from collections.abc import Callable, Iterator
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
from functools import partial
from pathlib import Path

import numpy as np
from genicam import gentl
from harvesters.core import Callback, Harvester, ImageAcquirer
from patterns import counter
from settings_file import VARIABLE

RUNS = 10
AT_ONCE = 3  # so many runs share the computer
WIDTH = 640
HEIGHT = 480
SIZE = WIDTH * HEIGHT
FPS = 30
STALL_MS = 1500
TIMEOUT_SECONDS = 1  # shorter than the stall
SLOW_SECONDS = 0.6  # with the timeout it is longer than the stall
STOP_SECONDS = 1  # what a stop may take
PROCESS_SECONDS = 120
IMAGES_AFTER = 1000  # after the camera was opened again
LAST = 9  # the last image of the second start in all_four
DISCONNECT = 8

CAMERA = f"camera: {{width: {WIDTH}, height: {HEIGHT}, fps: {FPS}, pattern: counter}}\n"
FOUR_FAULTS = f"""
pace: wait
log: faults.jsonl
faults:
  - {{frame: 2, kind: drop}}
  - {{frame: 4, kind: incomplete, filled: 0.3}}
  - {{frame: 6, kind: stall, ms: {STALL_MS}}}
  - {{frame: {DISCONNECT}, kind: disconnect, start: 1}}
"""
DISCONNECT_ONCE = """
pace: wait
faults: [{frame: 5, kind: disconnect, start: 1}]
"""
LONG_STALL = """
pace: wait
faults: [{frame: 3, kind: stall, ms: 10000}]
"""
LOG = "faults.jsonl"
WITH_LOG = f"log: {LOG}"
FILLED = SIZE * 3 // 10


class Count(Callback):
    """Count how often Harvester calls this."""

    def __init__(self) -> None:
        super().__init__()
        self.calls = 0

    def emit(self, context: object = None) -> None:
        del context
        self.calls += 1


@contextmanager
def open_harvester(producer: str) -> Iterator[Harvester]:
    with Harvester() as harvester:
        harvester.add_file(producer, check_existence=True)
        harvester.update()
        yield harvester


def close_lost(acquirer: ImageAcquirer) -> None:
    """Close a camera that does not answer.

    Harvester first tells it to stop, and gives up at the error. It does not
    try to stop again, so the second call closes the rest.
    """
    try:
        acquirer.destroy()
    except gentl.IoException:
        acquirer.destroy()
    else:
        raise AssertionError("the lost camera took the command to stop")


def receive(acquirer: ImageAcquirer) -> dict[str, object] | str:
    """Return what the next wait brings.

    Harvester never hands out an incomplete image. So this takes the buffer from
    the part of Harvester that waits for it.
    """
    (monitor,) = acquirer._new_buffer_event_monitor_dict.values()
    try:
        monitor.update_event_data(TIMEOUT_SECONDS * 1000)
    except gentl.TimeoutException:
        return "timeout"
    except gentl.IoException:
        return "lost"
    buffer = monitor.buffer
    result = {
        "number": buffer.frame_id,
        "time": buffer.timestamp_ns,
        "complete": buffer.is_complete(),
        "filled": buffer.size_filled,
        "image": hashlib.sha256(bytes(buffer.raw_buffer)).hexdigest(),
    }
    buffer.parent.queue_buffer(buffer)
    return result


def receive_all(producer: str, pause: float) -> None:
    """Print what comes until the disconnect, and after opening again."""
    events: list[dict[str, object] | str] = []
    try:
        receive_into(events, producer, pause)
    finally:  # also what came before an error
        print(json.dumps(events))


def receive_into(
    events: list[dict[str, object] | str], producer: str, pause: float
) -> None:
    with open_harvester(producer) as harvester:
        acquirer = harvester.create()
        acquirer.start()
        while "lost" not in events:
            events.append(receive(acquirer))
            time.sleep(pause)
        close_lost(acquirer)
        harvester.update()
        with harvester.create() as acquirer:
            acquirer.start()
            for _ in range(LAST):  # one is dropped, and one wait is too short
                events.append(receive(acquirer))
                time.sleep(pause)
            acquirer.stop()


def fast(producer: str) -> None:
    receive_all(producer, 0)


def slow(producer: str) -> None:
    receive_all(producer, SLOW_SECONDS)


def check_fetch(producer: str) -> None:
    """Use only what Harvester offers: it goes on after an incomplete image."""
    skipped = Count()
    with open_harvester(producer) as harvester:
        acquirer = harvester.create()
        acquirer.add_callback(acquirer.Events.INCOMPLETE_BUFFER, skipped)
        acquirer.start()
        numbers = []
        for _ in range(3):
            with acquirer.fetch(timeout=TIMEOUT_SECONDS) as buffer:
                numbers.append(buffer.frame_id)
        assert numbers == [1, 3, 5], numbers
        assert skipped.calls == 1, skipped.calls

        assert acquirer.try_fetch(timeout=TIMEOUT_SECONDS) is None  # the stall
        for number in range(6, DISCONNECT):
            with acquirer.fetch(timeout=TIMEOUT_SECONDS) as buffer:
                assert buffer.frame_id == number, (buffer.frame_id, number)
        try:
            acquirer.fetch(timeout=TIMEOUT_SECONDS)
        except gentl.IoException:
            close_lost(acquirer)
        else:
            raise AssertionError("an image came at the disconnect")


def check_opening_again(producer: str) -> None:
    """Expect the disconnect at the first start only."""
    with open_harvester(producer) as harvester:
        acquirer = harvester.create()
        acquirer.start()
        while receive(acquirer) != "lost":
            pass
        close_lost(acquirer)
        harvester.update()
        with harvester.create() as acquirer:
            acquirer.start()
            for number in range(1, IMAGES_AFTER + 1):
                with acquirer.fetch(timeout=TIMEOUT_SECONDS) as buffer:
                    assert buffer.frame_id == number, (buffer.frame_id, number)
            acquirer.stop()


def check_stop_in_a_stall(producer: str) -> None:
    """Expect that an acquisition ends in the middle of a stall."""
    with open_harvester(producer) as harvester, harvester.create() as acquirer:
        acquirer.start()
        for _ in range(2):
            assert receive(acquirer) != "timeout"
        assert receive(acquirer) == "timeout"
        begin = time.monotonic()
        acquirer.stop()
        seconds = time.monotonic() - begin
        assert seconds < STOP_SECONDS, f"the stop took {seconds:.1f} s"


def load_and_unload(producer: str) -> None:
    library = ctypes.CDLL(producer)
    assert library.GCInitLib() == 0
    assert library.GCCloseLib() == 0
    if sys.platform == "win32":
        _ctypes.FreeLibrary(library._handle)
    else:
        _ctypes.dlclose(library._handle)


def check_loading_again(producer: str) -> None:
    """Expect that the camera goes on where it was when it is loaded again.

    Harvester.update() unloads the file and loads it again. A camera that began
    anew would count its starts from 1, and would empty the log.
    """
    log = Path(os.environ[VARIABLE]).with_name(LOG)
    load_and_unload(producer)
    log.write_text("a line\n", "utf-8")
    load_and_unload(producer)
    assert log.read_text("utf-8") == "a line\n", "the camera began anew"


APPLICATIONS: dict[str, Callable[[str], None]] = {
    "fast": fast,
    "slow": slow,
    "fetch": check_fetch,
    "reopen": check_opening_again,
    "reload": check_loading_again,
    "stop": check_stop_in_a_stall,
}


def run(producer: str, application: str, settings: str) -> tuple[str, str]:
    """Return what the application printed, and the log of the camera."""
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder) / "settings.yaml"
        file.write_text(settings, encoding="utf-8")
        result = subprocess.run(
            [sys.executable, "-X", "utf8", __file__, producer, application],
            env={**os.environ, VARIABLE: str(file)},
            capture_output=True,
            encoding="utf-8",
            timeout=PROCESS_SECONDS,
            check=False,
        )
        path = file.with_name(LOG)
        log = path.read_text("utf-8") if path.exists() else ""
        assert result.returncode == 0, (
            f"{application}: {result.stderr}\n{result.stdout}\n{log}"
        )
        return result.stdout, log


def count_up(number: int) -> np.ndarray:
    """Return the pixels of the test pattern of CAMERA."""
    return counter(number, WIDTH, HEIGHT)


def expected_image(
    source: Callable[[int], np.ndarray], number: int, filled: int = SIZE
) -> dict[str, object]:
    """Return what has to arrive, with zeros after the part that was filled."""
    pixels = source(number).flatten()
    pixels[filled:] = 0
    shown = number if number < 6 else number + FPS * STALL_MS // 1000
    return {
        "number": number,
        "time": (shown * 10**9 + FPS // 2) // FPS,
        "complete": filled == SIZE,
        "filled": filled,
        "image": hashlib.sha256(pixels.tobytes()).hexdigest(),
    }


def check_repeated_runs(
    producer: str, camera: str, source: Callable[[int], np.ndarray]
) -> None:
    """Expect the settings, in the same way each time, and from a slow one too.

    The camera has to send the pixels of the source, with the size of CAMERA.
    """
    image = partial(expected_image, source)
    settings = camera + FOUR_FAULTS
    before = [image(1), image(3), image(4, FILLED), image(5), "timeout"]
    first = [*before, image(6), image(7), "lost"]
    second = [*before, *(image(number) for number in range(6, LAST + 1))]
    failures: list[dict[str, object]] = [
        {"frame": 2, "kind": "drop"},
        {"frame": 4, "kind": "incomplete", "filled": 0.3},
        {"frame": 6, "kind": "stall", "ms": STALL_MS},
    ]
    log = [
        *({"format": 1, "start": 1, **failure} for failure in failures),
        {"format": 1, "start": 1, "frame": DISCONNECT, "kind": "disconnect"},
        *({"format": 1, "start": 2, **failure} for failure in failures),
    ]
    applications = ["slow"] + ["fast"] * (RUNS - 1)
    with ThreadPoolExecutor(AT_ONCE) as pool:
        runs = list(pool.map(lambda name: run(producer, name, settings), applications))
    printed, written = runs[0]
    assert json.loads(printed) == first + second, printed
    assert [json.loads(line) for line in written.splitlines()] == log, written
    assert runs == [runs[0]] * RUNS, "the runs are not the same"


def main() -> None:
    producer = sys.argv[1]
    if len(sys.argv) > 2:
        APPLICATIONS[sys.argv[2]](producer)
        return
    check_repeated_runs(producer, CAMERA, count_up)
    run(producer, "fetch", CAMERA + FOUR_FAULTS)
    run(producer, "reopen", DISCONNECT_ONCE)
    run(producer, "reload", WITH_LOG)
    run(producer, "stop", LONG_STALL)
    print(f"Harvester got the four failures, the same in {RUNS} runs.")


if __name__ == "__main__":
    main()
