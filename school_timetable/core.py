"""Conversion from public Python models to the compact C++ representation."""

from .models import ProblemData
from .validation import validate_problem


def to_core_problem(problem: ProblemData):
    """Create a ``ProblemInstance`` without exposing file formats to C++."""
    from . import _core

    validate_problem(problem)
    result = _core.ProblemInstance()
    result.days, result.slots_per_day = problem.days, problem.slots_per_day
    result.teacher_count, result.room_count = problem.teacher_count, problem.room_count
    result.g_min, result.g_max = problem.g_min, problem.g_max
    result.teacher_max_day_span = problem.teacher_max_day_span
    result.teacher_break = problem.teacher_break
    result.max_groups_per_course = problem.max_groups_per_course
    courses = []
    for course in problem.courses:
        output = _core.Course()
        output.id, output.lesson_length = course.id, course.lesson_length
        courses.append(output)
    result.courses = courses
    students = []
    for student in problem.students:
        output = _core.Student()
        output.id, output.course = student.id, student.course_id
        output.availability = {day * problem.slots_per_day + slot for day, slot in student.available_starts}
        students.append(output)
    result.students = students
    result.group_penalties = [list(row) for row in problem.group_penalties]
    result.initialize_time_pairs()
    return result
