"""Normalized, solver-facing input models."""

from dataclasses import dataclass


@dataclass(frozen=True)
class Course:
    id: int
    lesson_length: int


@dataclass(frozen=True)
class StudentRequest:
    id: int
    course_id: int
    available_starts: frozenset[tuple[int, int]]


@dataclass(frozen=True)
class ProblemData:
    days: int
    slots_per_day: int
    teacher_count: int
    room_count: int
    g_min: int
    g_max: int
    teacher_max_day_span: int
    teacher_break: int
    courses: tuple[Course, ...]
    students: tuple[StudentRequest, ...]
    max_groups_per_course: int
    group_penalties: tuple[tuple[float, ...], ...]

    @property
    def student_count(self) -> int:
        return len(self.students)

    @property
    def course_count(self) -> int:
        return len(self.courses)
