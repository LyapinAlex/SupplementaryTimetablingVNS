"""Random draws used by the Visual C++ 2022 (v143) orders generator."""

from collections.abc import Iterator
from math import log, sqrt
from random import Random


class OrderStream:
    """One local std::mt19937 stream with one cached normal variate."""

    def __init__(self, seed: int) -> None:
        # Python and C++ both use MT19937 but expand an integer seed differently.
        # Supply the 624 words of the C++ single-seed state before the first twist.
        words = [seed]
        for i in range(1, 624):
            previous = words[-1]
            words.append((1812433253 * (previous ^ (previous >> 30)) + i) & 0xFFFFFFFF)
        self._engine = Random(0)
        self._engine.setstate((3, (*words, 624), None))
        self._spare: float | None = None

    def uniform(self) -> float:
        """MSVC generate_canonical<double, 53> uses the low word first."""
        low = self._engine.getrandbits(32)
        high = self._engine.getrandbits(32)
        return ((high << 21) | (low >> 11)) / (1 << 53)

    def integer(self, first: int, last: int) -> int:
        """Sample an inclusive interval using the v143 multiply-and-reject rule."""
        width = last - first + 1
        threshold = (1 << 32) % width
        while True:
            product = self._engine.getrandbits(32) * width
            if (product & 0xFFFFFFFF) >= threshold:
                return first + (product >> 32)

    def normal(self) -> float:
        """Draw a standard normal with the polar method, reusing the second draw."""
        if self._spare is not None:
            value, self._spare = self._spare, None
            return value
        while True:
            x = 2 * self.uniform() - 1
            y = 2 * self.uniform() - 1
            radius = x * x + y * y
            if x != 0 and y != 0 and radius < 1:
                scale = sqrt(-2 * log(radius) / radius)
                self._spare = y * scale
                return x * scale


def shuffled_days() -> Iterator[list[int]]:
    """Repeat the six-day random_shuffle sequence from one fresh MSVC process."""
    # The source never calls srand. Its CRT rand() starts at 1 independently
    # of the two MT engines and continues across students within a single file.
    state = 1
    while True:
        days = list(range(6))
        for i in range(1, 6):
            width = i + 1
            limit = 32768 - 32768 % width
            while True:
                state = (214013 * state + 2531011) & 0xFFFFFFFF
                draw = (state >> 16) & 0x7FFF
                if draw < limit:
                    break
            j = draw % width
            days[i], days[j] = days[j], days[i]
        yield days
