"""Input checks and an independent physical-schedule validator for the MILP.

These checks do not import OR-Tools or use the model's auxiliary variables.
Availability in ProblemData already describes starts of complete lessons.
"""

from collections import Counter, defaultdict
import math
from numbers import Real

from .models import ProblemData
from .solver import InitialSolution
from .validation import ProblemValidationError, normalize_group_penalties


class MilpSolutionValidationError(ValueError):
    """A decoded schedule violates the mathematical specification."""


def validate_milp_problem(problem: ProblemData) -> int:
    """Validate the full-model input and return the configured common K_bar.

    Existing dense student/course indices are preserved; teachers are indexed
    from zero. K_bar is max_groups_per_course (K in dim.json). Short penalty
    rows repeat their last value separately for each course.
    """
    problem = normalize_group_penalties(problem)
    for name in ("days", "slots_per_day", "room_count", "g_min", "g_max",
                 "teacher_max_day_span"):
        value = getattr(problem, name)
        if type(value) is not int or value <= 0:
            raise ProblemValidationError(f"{name} must be a positive integer")
    for name in ("teacher_count", "max_groups_per_course"):
        value = getattr(problem, name)
        if type(value) is not int or value < 0:
            raise ProblemValidationError(f"{name} must be a nonnegative integer")
    if type(problem.teacher_break) is not int or problem.teacher_break != 1:
        raise ProblemValidationError("the MILP specification requires teacher_break = 1 slot")
    if problem.g_min > problem.g_max:
        raise ProblemValidationError("g_min must not exceed g_max")
    for index, course in enumerate(problem.courses):
        if type(course.id) is not int or course.id != index:
            raise ProblemValidationError("courses must have consecutive integer ids from zero")
        if (type(course.lesson_length) is not int
                or not 1 <= course.lesson_length <= problem.slots_per_day):
            raise ProblemValidationError("lesson_length must be an integer within the day")
    for index, student in enumerate(problem.students):
        if type(student.id) is not int or student.id != index:
            raise ProblemValidationError("students must have consecutive integer ids from zero")
        if (type(student.course_id) is not int
                or not 0 <= student.course_id < problem.course_count):
            raise ProblemValidationError("each student must reference an existing course")
        for start in student.available_starts:
            if (not isinstance(start, tuple) or len(start) != 2
                    or any(type(value) is not int for value in start)):
                raise ProblemValidationError("available_starts must contain integer (day, slot) pairs")
            day, slot = start
            if not 0 <= day < problem.days or not 0 <= slot < problem.slots_per_day:
                raise ProblemValidationError("availability contains an out-of-range day or slot")
            # Starts outside S_l are treated as zero, as required by the spec.
    if len(problem.group_penalties) != problem.course_count or any(
        len(row) != problem.max_groups_per_course for row in problem.group_penalties
    ):
        raise ProblemValidationError("group_penalties must contain one row of K values per course")
    for row in problem.group_penalties:
        if any(isinstance(value, bool) or not isinstance(value, Real)
               or not math.isfinite(value) or value < 0 for value in row):
            raise ProblemValidationError("group penalties must be finite nonnegative numbers")
        if any(left > right for left, right in zip(row, row[1:])):
            raise ProblemValidationError("group penalties must be nondecreasing within each course")
    return problem.max_groups_per_course


def validate_milp_solution(problem: ProblemData, solution: InitialSolution) -> None:
    """Raise MilpSolutionValidationError on an invalid decoded schedule.

    Check real half-open lesson intervals, teacher breaks and spans, assignments,
    numbering/size symmetry, waiting students and the original fractional goal.
    No solver state or extended occupancy is used.
    """
    problem = normalize_group_penalties(problem)
    k_bar = validate_milp_problem(problem)

    def require(condition: bool, message: str) -> None:
        if not condition:
            raise MilpSolutionValidationError(message)

    assigned: set[int] = set()
    group_ids: set[int] = set()
    by_course: dict[int, dict[int, int]] = defaultdict(dict)
    teacher_lessons: dict[tuple[int, int], list[tuple[int, int]]] = defaultdict(list)
    room_usage = [[0] * problem.slots_per_day for _ in range(problem.days)]
    penalties = []
    for group in solution.groups:
        require(group.id not in group_ids, "duplicate group id")
        group_ids.add(group.id)
        require(type(group.course_id) is int and 0 <= group.course_id < problem.course_count,
                "unknown group course")
        require(type(group.teacher_id) is int and 0 <= group.teacher_id < problem.teacher_count,
                "unknown group teacher")
        require(type(group.penalty_slot) is int and 0 <= group.penalty_slot < k_bar,
                "group number outside K_bar")
        require(group.penalty_slot not in by_course[group.course_id], "duplicate course/group number")
        by_course[group.course_id][group.penalty_slot] = len(group.student_ids)
        require(problem.g_min <= len(group.student_ids) <= problem.g_max, "invalid group size")
        length = problem.courses[group.course_id].lesson_length
        require(group.lesson_length == length, "incorrect lesson length")
        starts = (group.first_lesson, group.second_lesson)
        for start in starts:
            require(isinstance(start, tuple) and len(start) == 2
                    and all(type(value) is int for value in start), "invalid lesson start")
            day, slot = start
            require(0 <= day < problem.days and 0 <= slot <= problem.slots_per_day - length,
                    "lesson outside school hours")
            teacher_lessons[group.teacher_id, day].append((slot, slot + length))
            for time in range(slot, slot + length):
                room_usage[day][time] += 1
        require(abs(starts[0][0] - starts[1][0]) >= 2, "lessons must be on nonadjacent days")
        for student_id in group.student_ids:
            require(type(student_id) is int and 0 <= student_id < problem.student_count,
                    "unknown student")
            require(student_id not in assigned, "student assigned more than once")
            student = problem.students[student_id]
            require(student.course_id == group.course_id, "student assigned to a different course")
            require(all(start in student.available_starts for start in starts),
                    "student must be available for both complete lessons")
            assigned.add(student_id)
        penalty = problem.group_penalties[group.course_id][group.penalty_slot]
        require(math.isfinite(group.penalty) and math.isclose(group.penalty, penalty,
                                                            rel_tol=1e-9, abs_tol=1e-7),
                "incorrect group penalty")
        penalties.append(penalty)
    for groups in by_course.values():
        require(sorted(groups) == list(range(len(groups))), "group numbers must form a prefix")
        sizes = [groups[index] for index in range(len(groups))]
        require(all(left >= right for left, right in zip(sizes, sizes[1:])),
                "group sizes must be nonincreasing")
    teacher_days: Counter[int] = Counter()
    for (teacher, _), lessons in teacher_lessons.items():
        teacher_days[teacher] += 1
        ordered = sorted(lessons)
        require(all(next_start >= end + 1
                    for (_, end), (next_start, _) in zip(ordered, ordered[1:])),
                "teacher overlap or missing one-slot break")
        require(max(end for _, end in ordered) - ordered[0][0] <= problem.teacher_max_day_span,
                "teacher workday span exceeds TL")
    require(all(count <= problem.days - 1 for count in teacher_days.values()),
            "teacher must have an additional day off")
    require(all(value <= problem.room_count for row in room_usage for value in row),
            "room capacity exceeded")
    expected_waiting = set(range(problem.student_count)) - assigned
    require(len(solution.unassigned_student_ids) == len(expected_waiting)
            and set(solution.unassigned_student_ids) == expected_waiting,
            "waiting students inconsistent with assignments")
    expected_objective = len(assigned) - math.fsum(penalties)
    require(math.isfinite(solution.objective) and math.isclose(
        solution.objective, expected_objective, rel_tol=1e-9, abs_tol=1e-6),
        "incorrect objective")
