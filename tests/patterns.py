"""The test patterns, computed without any code of the camera."""

from collections.abc import Callable

import numpy as np

# The digits 0 to 9, side by side, each 5 cells wide and with a gap after it.
FONT = """
.###....#....###..#####....#..#####...##..#####..###...###..
#...#..##...#...#....#....##..#......#........#.#...#.#...#.
#..##...#.......#...#....#.#..####..#........#..#...#.#...#.
#.#.#...#......#.....#..#..#......#.####....#....###...####.
##..#...#.....#.......#.#####.....#.#...#..#....#...#.....#.
#...#...#....#....#...#....#..#...#.#...#..#....#...#....#..
.###...###..#####..###.....#...###...###...#.....###...##...
"""
CELLS = np.array([list(line) for line in FONT.split()]) == "#"


def ramp(number: int, width: int, height: int) -> np.ndarray:
    """Each pixel is the low byte of x + number."""
    row = ((np.arange(width) + number) % 256).astype(np.uint8)
    return np.tile(row, (height, 1))


def line(number: int, width: int, height: int) -> np.ndarray:
    """A white line on black, one pixel further to the right in each image."""
    image = np.zeros((height, width), dtype=np.uint8)
    image[:, number % width] = 255
    return image


def counter(number: int, width: int, height: int) -> np.ndarray:
    """The ramp, with the number in a black box in the middle."""
    digits = f"{number:06}"[-((width - 1) // 6) :]
    glyphs = [CELLS[:, 6 * int(digit) : 6 * int(digit) + 6] for digit in digits]
    box = np.pad(np.hstack(glyphs), ((1, 1), (1, 0)))
    scale = min(width // box.shape[1], height // box.shape[0])
    box = box.repeat(scale, axis=0).repeat(scale, axis=1)
    top = (height - box.shape[0]) // 2
    left = (width - box.shape[1]) // 2
    image = ramp(number, width, height)
    image[top : top + box.shape[0], left : left + box.shape[1]] = box * np.uint8(255)
    return image


# By the values of the feature TestPattern.
PATTERNS: dict[str, Callable[[int, int, int], np.ndarray]] = {
    "GreyHorizontalRampMoving": ramp,
    "VerticalLineMoving": line,
    "FrameCounter": counter,
}
