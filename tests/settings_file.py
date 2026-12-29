"""Give the camera a settings file, as an application would do it."""

import os
from collections.abc import Iterator
from contextlib import contextmanager
from pathlib import Path

VARIABLE = "CAMERA_FAULT_CONFIG"


@contextmanager
def use_settings(file: Path | None) -> Iterator[None]:
    """Name this settings file in the environment, or none, until the end."""
    before = os.environ.pop(VARIABLE, None)
    if file is not None:
        os.environ[VARIABLE] = str(file)
    try:
        yield
    finally:
        os.environ.pop(VARIABLE, None)
        if before is not None:
            os.environ[VARIABLE] = before
