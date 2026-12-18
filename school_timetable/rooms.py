"""Classroom assignment for a fixed timetable of lessons and teachers."""

from dataclasses import dataclass
from numbers import Integral
from types import MappingProxyType
from typing import Mapping

from .solver import InitialSolution, SolutionGroup, SolveResult


_Lesson = tuple[int, SolutionGroup]
_MAX_STATES_PER_STEP = 2048


@dataclass(frozen=True)
class RoomAssignment:
    """One-based room numbers by ``(group_id, day)`` and same-day teacher moves."""

    rooms: Mapping[tuple[int, int], int]
    room_changes: int
    optimal: bool


@dataclass(frozen=True)
class _LessonConstraints:
    previous_lesson: int | None
    overlaps: tuple[int, ...]
    future_references: tuple[int, ...]


def _lessons_by_day(solution: InitialSolution) -> dict[int, list[_Lesson]]:
    by_day: dict[int, list[_Lesson]] = {}
    for group in solution.groups:
        for day, start in (group.first_lesson, group.second_lesson):
            by_day.setdefault(day, []).append((start, group))
    for lessons in by_day.values():
        lessons.sort(key=lambda lesson: (lesson[0], lesson[1].id))
    return by_day


def _first_available_lanes(lessons: list[_Lesson]) -> list[int]:
    """Pack lessons sorted by start into zero-based lanes in the same order."""
    assigned: list[int] = []
    lane_ends: list[int] = []
    for start, group in lessons:
        finish = start + group.lesson_length
        for lane, end in enumerate(lane_ends):
            if end <= start:
                lane_ends[lane] = finish
                assigned.append(lane)
                break
        else:
            assigned.append(len(lane_ends))
            lane_ends.append(finish)
    return assigned


def _day_constraints(
    lessons: list[_Lesson], day: int, room_count: int,
) -> list[_LessonConstraints]:
    ends = [start + group.lesson_length for start, group in lessons]
    final_lessons = {group.teacher_id: index for index, (_, group) in enumerate(lessons)}
    latest_lessons: dict[int, int] = {}
    active: list[int] = []
    constraints: list[_LessonConstraints] = []
    for index, (start, group) in enumerate(lessons):
        active = [other for other in active if ends[other] > start]
        previous = latest_lessons.get(group.teacher_id)
        if previous is not None and ends[previous] > start:
            raise ValueError(f"overlapping lessons for teacher {group.teacher_id} on day {day}")
        if len(active) >= room_count:
            raise ValueError(f"room capacity exceeded on day {day} at slot {start}")

        overlaps = tuple(active)
        active.append(index)
        latest_lessons[group.teacher_id] = index
        relevant = {
            lesson for teacher, lesson in latest_lessons.items()
            if final_lessons[teacher] > index
        }
        if index + 1 < len(lessons):
            next_start = lessons[index + 1][0]
            relevant.update(other for other in active if ends[other] > next_start)
        constraints.append(_LessonConstraints(previous, overlaps, tuple(sorted(relevant))))
    return constraints


def _room_changes(rooms: tuple[int, ...], constraints: list[_LessonConstraints]) -> int:
    return sum(
        step.previous_lesson is not None and rooms[index] != rooms[step.previous_lesson]
        for index, step in enumerate(constraints)
    )


def _preferred_rooms(constraints: list[_LessonConstraints], available_rooms: range) -> tuple[int, ...]:
    rooms: list[int] = []
    for step in constraints:
        occupied = {rooms[index] for index in step.overlaps}
        previous_room = None if step.previous_lesson is None else rooms[step.previous_lesson]
        if previous_room is not None and previous_room not in occupied:
            rooms.append(previous_room)
        else:
            rooms.append(next(room for room in available_rooms if room not in occupied))
    return tuple(rooms)


def _assign_day(
    lessons: list[_Lesson], day: int, room_count: int,
) -> tuple[tuple[int, ...], int, bool]:
    constraints = _day_constraints(lessons, day, room_count)
    first_fit = tuple(lane + 1 for lane in _first_available_lanes(lessons))
    first_fit_changes = _room_changes(first_fit, constraints)
    if first_fit_changes == 0:
        return first_fit, 0, True

    teachers = sorted({group.teacher_id for _, group in lessons})
    if len(teachers) <= room_count:
        teacher_rooms = {teacher: room for room, teacher in enumerate(teachers, start=1)}
        return tuple(teacher_rooms[group.teacher_id] for _, group in lessons), 0, True

    available_rooms = range(1, room_count + 1)
    preferred = _preferred_rooms(constraints, available_rooms)
    best_changes, best_rooms = min(
        (first_fit_changes, first_fit), (_room_changes(preferred, constraints), preferred),
    )
    if best_changes == 0:
        return best_rooms, 0, True

    # Only active lessons and predecessors of future teacher moves matter at each step.
    states: dict[tuple[int, ...], tuple[int, tuple[int, ...]]] = {(): (0, ())}
    optimal = True
    for step in constraints:
        candidates: dict[tuple[int, ...], tuple[int, tuple[int, ...]]] = {}
        for changes, rooms in states.values():
            occupied = {rooms[index] for index in step.overlaps}
            previous_room = None if step.previous_lesson is None else rooms[step.previous_lesson]
            for room in available_rooms:
                if room in occupied:
                    continue
                next_changes = changes + int(previous_room is not None and previous_room != room)
                if next_changes >= best_changes:
                    continue
                next_rooms = rooms + (room,)
                # Identical classrooms make histories equivalent up to relabeling.
                labels: dict[int, int] = {}
                signature = tuple(
                    labels.setdefault(next_rooms[index], len(labels))
                    for index in step.future_references
                )
                current = candidates.get(signature)
                if current is None or next_changes < current[0]:
                    candidates[signature] = (next_changes, next_rooms)
        if not candidates:
            return best_rooms, best_changes, optimal
        if len(candidates) > _MAX_STATES_PER_STEP:
            optimal = False
            candidates = dict(sorted(candidates.items(), key=lambda item: item[1])[:_MAX_STATES_PER_STEP])
        states = candidates

    changes, rooms = min(states.values())
    return rooms, changes, optimal or changes == 0


def assign_rooms(result: InitialSolution | SolveResult, room_count: int) -> RoomAssignment:
    """Assign identical classrooms to every lesson of an existing solution.

    A change is counted between successive lessons of a teacher on the same
    day. Rooms may be reused at the exact end of a lesson. The assignment is
    deterministic. On days that exceed the search-state limit, ``optimal`` is
    false unless zero changes were found. The result always uses at most the
    configured rooms and has at most as many changes as first-available packing.

    Invalid lesson intervals, teacher overlaps and insufficient rooms raise
    ``ValueError``.
    """
    if isinstance(room_count, bool) or not isinstance(room_count, Integral) or room_count < 1:
        raise ValueError("room_count must be a positive integer")
    room_count = int(room_count)

    solution = result.solution if isinstance(result, SolveResult) else result
    group_ids: set[int] = set()
    for group in solution.groups:
        if group.id in group_ids:
            raise ValueError(f"duplicate group ID {group.id}")
        group_ids.add(group.id)
        if (group.lesson_length <= 0 or group.first_lesson[0] == group.second_lesson[0]
                or any(day < 0 or start < 0 for day, start in (group.first_lesson, group.second_lesson))):
            raise ValueError(f"invalid lesson intervals for group {group.id}")

    rooms: dict[tuple[int, int], int] = {}
    room_changes = 0
    optimal = True
    for day, lessons in sorted(_lessons_by_day(solution).items()):
        day_rooms, changes, day_optimal = _assign_day(lessons, day, room_count)
        rooms.update(((group.id, day), room) for (_, group), room in zip(lessons, day_rooms))
        room_changes += changes
        optimal = optimal and day_optimal
    return RoomAssignment(MappingProxyType(rooms), room_changes, optimal)
