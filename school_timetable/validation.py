"""External input normalization and validation, separate from C++ validation."""

from dataclasses import replace

from .models import ProblemData


class ProblemValidationError(ValueError):
    """Raised when an external problem description is inconsistent."""


def normalize_group_penalties(problem: ProblemData) -> ProblemData:
    """Extend each short course row to the configured K with its last penalty.

    The input is immutable. Empty rows cannot be extended without inventing a
    penalty; rows longer than K remain invalid rather than being truncated.
    """
    k_bar = problem.max_groups_per_course
    if type(k_bar) is not int or k_bar < 0:
        raise ProblemValidationError("max_groups_per_course must be a nonnegative integer")
    if len(problem.group_penalties) != problem.course_count:
        raise ProblemValidationError("group_penalties must contain one row per course")
    rows = []
    for course_id, row in enumerate(problem.group_penalties):
        if len(row) > k_bar:
            raise ProblemValidationError(f"course {course_id}: group_penalties row exceeds K={k_bar}")
        if not row and k_bar > 0:
            raise ProblemValidationError(f"course {course_id}: cannot extend an empty group_penalties row")
        rows.append(tuple(row) + (row[-1],) * (k_bar - len(row)) if row else ())
    penalties = tuple(rows)
    return problem if penalties == problem.group_penalties else replace(problem, group_penalties=penalties)


def validate_problem(problem: ProblemData) -> None:
    positive = {"days": problem.days, "slots_per_day": problem.slots_per_day,
                "teacher_count": problem.teacher_count, "room_count": problem.room_count,
                "teacher_max_day_span": problem.teacher_max_day_span,
                "teacher_break": problem.teacher_break}
    for name, value in positive.items():
        if value <= 0:
            raise ProblemValidationError(f"{name} must be positive")
    if problem.g_min <= 0 or problem.g_min > problem.g_max:
        raise ProblemValidationError("g_min must be positive and not exceed g_max")
    if problem.teacher_max_day_span > problem.slots_per_day:
        raise ProblemValidationError("teacher_max_day_span must fit within a day")
    if not problem.courses:
        raise ProblemValidationError("at least one course is required")
    if problem.max_groups_per_course <= 0:
        raise ProblemValidationError("max_groups_per_course must be positive")
    if len(problem.courses) != len(problem.group_penalties) or any(
        len(row) != problem.max_groups_per_course for row in problem.group_penalties
    ):
        raise ProblemValidationError("group_penalties must contain one row of K values per course")
    for expected, course in enumerate(problem.courses):
        if course.id != expected or course.lesson_length <= 0:
            raise ProblemValidationError("courses must have consecutive ids and positive lesson lengths")
        if course.lesson_length > problem.slots_per_day:
            raise ProblemValidationError("lesson length must fit within a day")
    for expected, student in enumerate(problem.students):
        if student.id != expected or not 0 <= student.course_id < len(problem.courses):
            raise ProblemValidationError("students must have consecutive ids and valid courses")
        for day, slot in student.available_starts:
            if not 0 <= day < problem.days or not 0 <= slot < problem.slots_per_day:
                raise ProblemValidationError("student availability contains an out-of-range slot")
