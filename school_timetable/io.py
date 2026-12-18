"""Reader for the two-row legacy matrix format in ``examples``."""

import hashlib
import json
from pathlib import Path
from typing import Any

from .models import Course, ProblemData, StudentRequest
from .validation import ProblemValidationError, normalize_group_penalties, validate_problem

_REQUIRED = {
    "days", "slots_per_day", "times_in_hour", "teacher_count", "room_count", "g_min", "g_max",
    "teacher_max_day_span", "teacher_break", "courses", "group_penalties",
}


def instance_hash(path: Path, config_path: Path | None = None) -> str:
    """Use the same TXT + dimensions fingerprint as the archived VNS runs."""
    config = Path(config_path) if config_path is not None else path.with_suffix(".json")
    if config_path is None and not config.exists():
        config = path.with_name("dim.json")
    digest = hashlib.sha256(path.read_bytes())
    digest.update(config.read_bytes())
    return digest.hexdigest()


def _binary_row(line: str, source: Path) -> list[int]:
    tokens = line.split()
    if not tokens or any(token not in {"0", "1"} for token in tokens):
        raise ProblemValidationError(f"{source}: rows must contain only 0 and 1 separated by whitespace")
    return [int(token) for token in tokens]


def _read_config(path: Path) -> dict[str, Any]:
    try:
        payload = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError as exc:
        raise ProblemValidationError(f"missing required configuration sidecar: {path}") from exc
    except (OSError, json.JSONDecodeError) as exc:
        raise ProblemValidationError(f"invalid JSON configuration: {path}") from exc
    if not isinstance(payload, dict) or _REQUIRED - payload.keys():
        missing = ", ".join(sorted(_REQUIRED - payload.keys()))
        raise ProblemValidationError(f"configuration missing required fields: {missing}")
    return payload


def _legacy_config(path: Path) -> dict[str, Any] | None:
    """Translate the bundled ``dim.json`` format into the normalized schema."""
    dim_path = path.parent / "dim.json"
    if not dim_path.exists():
        return None
    try:
        dimensions = json.loads(dim_path.read_text(encoding="utf-8"))
        values = dimensions[path.parent.name]
        penalties = values["Penalty"]
        return {
            "days": values["D"], "slots_per_day": values["T"], "teacher_count": values["I"],
            "room_count": values["r"], "g_min": values["min_size_of_group"], "g_max": values["max_size_of_group"],
            "teacher_max_day_span": values["time_teacher_limit"], "teacher_break": values["time_teacher_break"],
            "courses": values["time_of_course"], "times_in_hour": values["times_in_Hour"],
            "group_penalties": penalties, "max_groups_per_course": values["K"],
        }
    except (OSError, KeyError, TypeError, ValueError, json.JSONDecodeError) as exc:
        raise ProblemValidationError(f"invalid legacy dimensions file: {dim_path}") from exc


def load_problem(path: Path, config_path: Path | None = None) -> ProblemData:
    """Load a matrix and sidecar/dim.json; repeat each final penalty up to K."""
    path = Path(path)
    rows = [line for line in path.read_text(encoding="utf-8").splitlines() if line.strip()]
    if len(rows) != 2:
        raise ProblemValidationError(f"{path}: expected exactly two non-empty rows")
    course_membership, availability = (_binary_row(row, path) for row in rows)
    sidecar = Path(config_path) if config_path is not None else path.with_suffix(".json")
    config = _read_config(sidecar) if sidecar.exists() or config_path is not None else _legacy_config(path)
    if config is None:
        config = _read_config(sidecar)
    try:
        days, hours = int(config["days"]), int(config["slots_per_day"])
        times_in_hour = int(config["times_in_hour"])
        if hours <= 0 or times_in_hour <= 0:
            raise ProblemValidationError("slots_per_day and times_in_hour must be positive")
        slots = hours * times_in_hour
        course_lengths = [int(value) for value in config["courses"]]
        raw_penalties = config["group_penalties"]
        max_groups = int(config.get("max_groups_per_course", 1))
        if raw_penalties and not isinstance(raw_penalties[0], list):
            penalties = [[float(value)] for value in raw_penalties]
        else:
            penalties = [[float(value) for value in row] for row in raw_penalties]
    except (TypeError, ValueError) as exc:
        raise ProblemValidationError("configuration values have invalid types") from exc
    course_count = len(course_lengths)
    if course_count == 0 or len(course_membership) % course_count:
        raise ProblemValidationError("b_jl length is not divisible by the configured course count")
    student_count = len(course_membership) // course_count
    if len(availability) != student_count * days * hours:
        raise ProblemValidationError("a_jdt length does not equal J * days * hours_per_day")
    students = []
    for student_id in range(student_count):
        membership = course_membership[student_id * course_count:(student_id + 1) * course_count]
        if sum(membership) != 1:
            raise ProblemValidationError(f"student {student_id} must belong to exactly one course")
        starts = frozenset(
            (day, hour * times_in_hour + interval)
            for day in range(days)
            for hour in range(hours)
            if availability[(student_id * days + day) * hours + hour]
            for interval in range(times_in_hour)
        )
        students.append(StudentRequest(student_id, membership.index(1), starts))
    try:
        problem = ProblemData(days, slots, int(config["teacher_count"]), int(config["room_count"]),
                              int(config["g_min"]), int(config["g_max"]), int(config["teacher_max_day_span"]),
                              int(config["teacher_break"]),
                              tuple(Course(i, length) for i, length in enumerate(course_lengths)),
                              tuple(students), max_groups, tuple(tuple(row) for row in penalties))
    except (TypeError, ValueError) as exc:
        raise ProblemValidationError("configuration scalar values have invalid types") from exc
    problem = normalize_group_penalties(problem)
    validate_problem(problem)
    return problem
