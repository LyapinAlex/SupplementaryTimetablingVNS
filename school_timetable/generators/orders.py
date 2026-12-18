"""Generate the two binary rows of the original generation orders TXT format."""

from ctypes import c_float
from math import floor
from pathlib import Path
from random import Random

from ._msvc import OrderStream, shuffled_days


# Student and course counts in the three examples/<size>/dim.json files.
ORDER_SIZES = {"small": (150, 3), "medium": (300, 8), "large": (500, 13)}
_DAYS = 6
_HOURS = 11


def _bounded_normal(
    stream: OrderStream, mean: float, sigma: float, lower: int, upper: int,
) -> int:
    # All accepted values are positive, so floor(x + 0.5) gives std::round
    # on the accepted interval. Out-of-range draws are discarded, not clipped.
    while True:
        value = floor(mean + sigma * stream.normal() + 0.5)
        if lower <= value <= upper:
            return value


def _course_row(students: int, courses: int, stream: OrderStream) -> bytearray:
    row = bytearray(students * courses)
    for student in range(students):
        course = _bounded_normal(stream, (courses + 1) / 2, courses / 2, 1, courses)
        row[student * courses + course - 1] = 1
    return row


def _availability_row(students: int, stream: OrderStream) -> bytearray:
    row = bytearray(students * _DAYS * _HOURS)
    permutations = shuffled_days()
    for student in range(students):
        morning = stream.uniform() < 0.333
        start = stream.integer(0, 2) if morning else stream.integer(5, 9)
        # Source.cpp stores the double draw in a float before both comparisons.
        dice = c_float(stream.uniform()).value
        duration = 3 if dice < 0.5 else (4 if dice < 0.8333 else 2)
        start = min(start, _HOURS - duration)
        count = _bounded_normal(stream, 4, 1, _DAYS // 2, _DAYS)
        for day in next(permutations)[:count]:
            offset = (student * _DAYS + day) * _HOURS + start
            row[offset:offset + duration] = b"\x01" * duration
    return row


def _encode_row(row: bytearray) -> bytes:
    # A trailing space follows even the final value in the Windows text file.
    return bytes(row).replace(b"\x00", b"0 ").replace(b"\x01", b"1 ")


def generate_orders(
    path: Path | str, *, size: str = "medium", seed: int | None = None,
) -> Path:
    """Write course choices and hourly availability to a new TXT file.

    Use small, medium (the original default) or large. A 64-bit seed makes
    both streams repeatable. Omit it for a fresh draw. To use load_problem,
    place the file beside the corresponding examples/<size>/dim.json.
    Invalid settings raise ValueError. Existing files raise FileExistsError.
    """
    if size not in ORDER_SIZES:
        raise ValueError("size must be small, medium or large")
    if seed is not None and (type(seed) is not int or not 0 <= seed < 2**64):
        raise ValueError("seed must be an unsigned 64-bit integer")
    destination = Path(path)
    if destination.suffix.lower() != ".txt":
        raise ValueError("the output path must end in .txt")
    students, courses = ORDER_SIZES[size]
    # Replace the two random_device calls with reproducible 32-bit seeds.
    seeds = Random(seed)
    choices = _course_row(students, courses, OrderStream(seeds.getrandbits(32)))
    availability = _availability_row(students, OrderStream(seeds.getrandbits(32)))

    destination.parent.mkdir(parents=True, exist_ok=True)
    with destination.open("xb") as output:
        output.write(b"\r\n" + _encode_row(choices) + b"\r\n\r\n")
        output.write(_encode_row(availability) + b"\r\n\r\n")
    return destination
