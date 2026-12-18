"""CSV checkpoints reconstructed from saved VNS results, including unprofiled runs."""

import csv
import json
import math
from numbers import Integral, Real
from pathlib import Path
from typing import Iterable, Mapping


SEARCH_METRIC_FIELDS = [
    "run_id", "stage", "iteration", "k", "elapsed_seconds", "removal_rate",
    "theta", "status", "objective", "potential",
    "group_penalties", "accepted_students", "waiting_students", "active_groups",
    "group_sizes", "average_group_size",
    "student_distance_from_initial", "student_distance_from_current",
    "teacher_distance_from_initial", "teacher_distance_from_current",
    "checkpoint", "predecessor", "current_checkpoint", "accepted",
]

SOLUTION_VECTOR_FIELDS = [
    "checkpoint", "iteration", "stage", "objective", "student_timetable",
    "teacher_work_spans", "slots_per_day", "predecessor", "current_checkpoint",
    "accepted", "level", "theta",
    "elapsed_seconds", "removal_rate", "status",
]


def solution_vector_records(payload: Mapping) -> list[dict[str, object]]:
    """Keep each solution's two canonical vectors and objective, including repeats."""
    records = []
    for index, row in enumerate(payload.get("solution_metrics", ())):
        required = {"objective", "student_timetable", "teacher_work_spans", "slots_per_day"}
        if not required.issubset(row):
            raise ValueError("solution vectors are absent; both saved vectors are required")
        record = {name: row[name] for name in SOLUTION_VECTOR_FIELDS if name in row}
        record.setdefault("checkpoint", index)
        if not isinstance(record["objective"], Real) or isinstance(record["objective"], bool) or not math.isfinite(record["objective"]):
            raise ValueError("solution objective must be a finite number")
        slots = record["slots_per_day"]
        if not isinstance(slots, Integral) or isinstance(slots, bool) or slots < 0:
            raise ValueError("slots_per_day must be a nonnegative integer")
        for field in ("student_timetable", "teacher_work_spans"):
            if not isinstance(record[field], (list, tuple)):
                raise ValueError(f"{field} must be a vector of integer pairs")
            for pair in record[field]:
                if not isinstance(pair, (list, tuple)) or len(pair) != 2 or any(
                    not isinstance(value, Integral) or isinstance(value, bool) for value in pair
                ):
                    raise ValueError(f"{field} must contain integer pairs")
                if tuple(pair) == (-1, -1):
                    continue
                start, end = pair
                if field == "student_timetable" and not 0 <= start <= end:
                    raise ValueError("student starts must be canonical or waiting")
                if field == "teacher_work_spans" and not 0 <= start < end <= slots:
                    raise ValueError("teacher spans must lie inside the time horizon or be idle")
        records.append(record)
    return records


def write_solution_vectors(path: Path, records: Iterable[dict[str, object]]) -> None:
    """Write one self-contained vector/objective record per JSONL line."""
    with Path(path).open("w", encoding="utf-8") as stream:
        for record in records:
            stream.write(json.dumps(record, ensure_ascii=False, allow_nan=False) + "\n")


def load_solution_vectors(path: Path) -> dict:
    """Read a vector log for inspection; no solver or original instance is needed."""
    rows = [json.loads(line) for line in Path(path).read_text(encoding="utf-8").splitlines() if line.strip()]
    payload = {"solution_metrics": rows}
    solution_vector_records(payload)
    return payload


def search_metric_rows(payload: Mapping, *, run_id: str = "") -> list[dict[str, object]]:
    """Prepare stored checkpoints; legacy results without metrics produce no rows."""
    rows = []
    for item in payload.get("solution_metrics", ()):
        row = dict(item, run_id=run_id)
        row["k"] = row.pop("level")
        row["group_sizes"] = json.dumps(row["group_sizes"], separators=(",", ":"))
        rows.append({name: row[name] for name in SEARCH_METRIC_FIELDS if name in row})
    return rows


def write_search_metrics(path: Path, rows: Iterable[dict[str, object]]) -> None:
    """Write one CSV row per captured solution, without rerunning search."""
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=SEARCH_METRIC_FIELDS)
        writer.writeheader()
        writer.writerows(rows)
