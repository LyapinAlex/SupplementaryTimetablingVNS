"""Full reference model (1)-(18) solved by OR-Tools CP-SAT.

The model and its validator run independently of VNS. Only the optional GFP
warm start needs the C++ extension.
"""

from __future__ import annotations

from collections import defaultdict
from dataclasses import asdict, dataclass
import json
import math
import os
from pathlib import Path
import re
import time
from typing import TYPE_CHECKING

from .milp_validation import validate_milp_problem, validate_milp_solution
from .models import ProblemData
from .solver import InitialSolution, SolutionGroup
from .validation import normalize_group_penalties

if TYPE_CHECKING:
    from ortools.linear_solver import pywraplp


_CP_SAT_INCUMBENT = re.compile(
    r"^#\d+\s+(\d+(?:\.\d+)?)s\s+best:\s*([+-]?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)(?=\s|$)"
)


def cp_sat_incumbent_from_log(line: str) -> dict[str, float] | None:
    """Read the elapsed solver time and objective from an incumbent log line."""
    match = _CP_SAT_INCUMBENT.match(line)
    if match is None:
        return None
    seconds, objective = map(float, match.groups())
    return {"time_seconds": seconds, "objective": objective}


@dataclass(frozen=True)
class MilpOptions:
    """Solver settings. The time limit covers search, excluding model build.

    relative_gap is the backend's relative MIP gap stopping tolerance.
    OR-Tools can report OPTIMAL within that tolerance. See best_bound and objective_gap.
    One worker and an explicit seed are used by default for reproducibility.
    """

    time_limit_seconds: float = 60.0
    relative_gap: float = 0.0
    random_seed: int = 0
    num_threads: int = 1
    log_search: bool = False

    def __post_init__(self) -> None:
        if (isinstance(self.time_limit_seconds, bool)
                or not math.isfinite(self.time_limit_seconds)
                or not 0 < self.time_limit_seconds <= (2**63 - 1) / 1000):
            raise ValueError("time_limit_seconds must be finite and positive")
        if (isinstance(self.relative_gap, bool) or not math.isfinite(self.relative_gap)
                or not 0 <= self.relative_gap < 1):
            raise ValueError("relative_gap must be in [0, 1)")
        if type(self.random_seed) is not int or not 0 <= self.random_seed <= 2**31 - 1:
            raise ValueError("random_seed must be an integer in [0, 2**31-1]")
        if type(self.num_threads) is not int or self.num_threads <= 0:
            raise ValueError("num_threads must be a positive integer")


@dataclass(frozen=True)
class ScheduledLesson:
    group_id: int
    group_number: int  # Mathematical k, starting from 1 within each course.
    course_id: int
    teacher_id: int
    student_ids: tuple[int, ...]
    day: int
    start_slot: int
    end_slot: int
    start_time: str | None
    end_time: str | None


@dataclass(frozen=True)
class TeacherWorkday:
    teacher_id: int
    day: int
    start_slot: int
    end_slot: int
    span_slots: int
    start_time: str | None
    end_time: str | None


@dataclass(frozen=True)
class MilpResult:
    """The solution and objective are None when no incumbent exists.

    best_bound is an upper bound for this maximization problem.
    The reported objective_gap is max(0, bound-objective)/max(1, abs(objective)).
    The two-lesson availability rule and model name match the archived JSON.
    """

    solution: InitialSolution | None
    status: str
    objective: float | None
    best_bound: float | None
    objective_gap: float | None
    runtime_seconds: float
    build_seconds: float
    solve_seconds: float
    solver_version: str
    variable_count: int
    constraint_count: int
    opening_time: str | None = None
    minimum_student_lessons: int = 2

    @property
    def model_name(self) -> str:
        return "milp"

    @property
    def has_solution(self) -> bool:
        return self.solution is not None

    @property
    def lessons(self) -> tuple[ScheduledLesson, ...]:
        """Compute physical lesson endings and optional clock times from groups."""
        if self.solution is None:
            return ()
        lessons = [
            ScheduledLesson(
                group.id, group.penalty_slot + 1, group.course_id, group.teacher_id,
                group.student_ids, day, slot, slot + group.lesson_length,
                _clock_time(self.opening_time, slot),
                _clock_time(self.opening_time, slot + group.lesson_length),
            )
            for group in self.solution.groups
            for day, slot in (group.first_lesson, group.second_lesson)
        ]
        return tuple(sorted(lessons, key=lambda row: (row.day, row.start_slot, row.group_id)))

    @property
    def teacher_workdays(self) -> tuple[TeacherWorkday, ...]:
        """Compute actual workdays from lessons, independently of U and UV."""
        by_day: dict[tuple[int, int], list[ScheduledLesson]] = defaultdict(list)
        for lesson in self.lessons:
            by_day[lesson.teacher_id, lesson.day].append(lesson)
        result = []
        for (teacher, day), lessons in sorted(by_day.items()):
            start = min(lesson.start_slot for lesson in lessons)
            end = max(lesson.end_slot for lesson in lessons)
            result.append(TeacherWorkday(teacher, day, start, end, end - start,
                                         _clock_time(self.opening_time, start),
                                         _clock_time(self.opening_time, end)))
        return tuple(result)


def _clock_time(opening_time: str | None, slot: int) -> str | None:
    if opening_time is None:
        return None
    hour, minute = map(int, opening_time.split(":"))
    total = hour * 60 + minute + 15 * slot
    return f"{total // 60:02d}:{total % 60:02d}"


def _validate_opening_time(opening_time: str | None, n_slots: int) -> None:
    if opening_time is None:
        return
    try:
        hour, minute = map(int, opening_time.split(":"))
        if (opening_time != f"{hour:02d}:{minute:02d}" or not 0 <= hour < 24
                or not 0 <= minute < 60 or hour * 60 + minute + n_slots * 15 > 24 * 60):
            raise ValueError
    except (AttributeError, TypeError, ValueError) as exc:
        raise ValueError("opening_time must be HH:MM with the entire school day within 24:00") from exc


@dataclass
class _MilpModel:
    solver: pywraplp.Solver
    y: dict[tuple[int, int], pywraplp.Variable]
    z: dict[tuple[int, int], pywraplp.Variable]
    v: dict[tuple[int, int, int, int], pywraplp.Variable]
    x: dict[tuple[int, int, int, int], pywraplp.Variable]
    u: dict[tuple[int, int, int], pywraplp.Variable]
    U: dict[tuple[int, int, int, int, int], pywraplp.Variable]
    UV: dict[tuple[int, int, int], pywraplp.Variable]


def _physical_memory_mib() -> int | None:
    if os.name == "nt":
        import ctypes

        class MemoryStatus(ctypes.Structure):
            # MEMORYSTATUSEX layout, including the counters after total physical memory.
            _fields_ = [
                ("length", ctypes.c_uint32),
                ("load", ctypes.c_uint32),
                ("total_physical", ctypes.c_uint64),
                ("other_counters", ctypes.c_uint64 * 6),
            ]

        status = MemoryStatus()
        status.length = ctypes.sizeof(status)
        if not ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
            return None
        size_bytes = status.total_physical
    else:
        try:
            size_bytes = os.sysconf("SC_PHYS_PAGES") * os.sysconf("SC_PAGE_SIZE")
        except (ValueError, OSError):
            return None
    return size_bytes // (1024 ** 2) if size_bytes > 0 else None


def _create_solver(options: MilpOptions) -> pywraplp.Solver:
    try:
        from ortools.linear_solver import pywraplp
    except ImportError as exc:
        raise RuntimeError(
            'CP-SAT requires OR-Tools. Run python -m pip install "ortools>=9.12,<10"'
        ) from exc
    solver = pywraplp.Solver.CreateSolver("SAT")
    if solver is None:
        raise RuntimeError("this OR-Tools installation does not provide CP-SAT")
    solver.SetTimeLimit(math.ceil(options.time_limit_seconds * 1000))
    if not solver.SetNumThreads(options.num_threads):
        raise RuntimeError("CP-SAT could not apply num_threads")
    parameters = (f"num_workers: {options.num_threads} random_seed: {options.random_seed}"
                  f" relative_gap_limit: {options.relative_gap}")
    if options.log_search:
        parameters += " log_search_progress: true"
    memory_mib = _physical_memory_mib()
    if memory_mib is not None:
        parameters += f" max_memory_in_mb: {memory_mib}"
    if not solver.SetSolverSpecificParametersAsString(parameters):
        raise RuntimeError("CP-SAT could not apply solver parameters")
    if options.log_search:
        solver.EnableOutput()
    return solver


def _build_model(
    problem: ProblemData,
    solver: pywraplp.Solver,
    k_bar: int,
) -> _MilpModel:
    """Build the seven binary families and exactly the numbered linear rows."""
    J, L, I = range(problem.student_count), range(problem.course_count), range(problem.teacher_count)
    D, T, T_hat = range(problem.days), range(problem.slots_per_day), range(problem.slots_per_day + 1)
    K = range(k_bar)
    H, TL = problem.slots_per_day, problem.teacher_max_day_span
    w = [course.lesson_length for course in problem.courses]
    S = [range(H - length + 1) for length in w]
    students_by_course = [[] for _ in L]
    for student in problem.students:
        students_by_course[student.course_id].append(student.id)
    y = {(j, k): solver.BoolVar(f"y_j{j}_k{k}") for j in J for k in K}
    z = {(k, l): solver.BoolVar(f"z_k{k}_l{l}") for k in K for l in L}
    v = {(d, t, k, l): solver.BoolVar(f"v_d{d}_t{t}_k{k}_l{l}")
         for d in D for k in K for l in L for t in S[l]}
    x = {(d, t, k, l): solver.BoolVar(f"x_d{d}_t{t}_k{k}_l{l}")
         for d in D for t in T_hat for k in K for l in L}
    u = {(i, k, l): solver.BoolVar(f"u_i{i}_k{k}_l{l}") for i in I for k in K for l in L}
    U = {(i, d, t, k, l): solver.BoolVar(f"U_i{i}_d{d}_t{t}_k{k}_l{l}")
         for i in I for d in D for t in T_hat for k in K for l in L}
    UV = {(i, d, tau): solver.BoolVar(f"UV_i{i}_d{d}_t{tau}")
          for i in I for d in D for tau in T}
    linear_sum = solver.Sum  # Also forms a linear zero for an empty iterable.
    add = solver.Add
    solver.Maximize(linear_sum(y.values()) - linear_sum(
        problem.group_penalties[l][k] * z[k, l] for k in K for l in L))

    for j in J:
        student = problem.students[j]
        l = student.course_id
        for k in K:
            add(linear_sum(v[d, t, k, l] for d, t in sorted(student.available_starts)
                           if t in S[l]) >= 2 * y[j, k],
                f"c02_j{j}_k{k}")
        add(linear_sum(y[j, k] for k in K) <= 1, f"c03_j{j}")
    sizes = {(k, l): linear_sum(y[j, k] for j in students_by_course[l]) for k in K for l in L}
    day_starts = {(d, k, l): linear_sum(v[d, t, k, l] for t in S[l])
                  for d in D for k in K for l in L}
    for k in K:
        for l in L:
            suffix = f"k{k}_l{l}"
            add(sizes[k, l] >= problem.g_min * z[k, l], f"c04_min_{suffix}")
            add(sizes[k, l] <= problem.g_max * z[k, l], f"c04_max_{suffix}")
            add(linear_sum(day_starts[d, k, l] for d in D) == 2 * z[k, l], f"c05_{suffix}")
            for d in D:
                add(day_starts[d, k, l] <= 1, f"c06_d{d}_{suffix}")
            for d in range(problem.days - 1):
                add(day_starts[d, k, l] + day_starts[d + 1, k, l] <= 1,
                    f"c07_d{d}_{suffix}")
    for d in D:
        for t in T_hat:
            for k in K:
                for l in L:
                    add(x[d, t, k, l] == linear_sum(
                        v[d, tau, k, l] for tau in range(max(0, t - w[l]), min(t, H - w[l]) + 1)
                    ), f"c08_d{d}_t{t}_k{k}_l{l}")
            # x-v counts real room occupation shifted one position, including H.
            add(linear_sum(x[d, t, k, l] - v.get((d, t, k, l), 0)
                           for k in K for l in L) <= problem.room_count, f"c09_d{d}_t{t}")
    for l in L:
        for k in range(k_bar - 1):
            add(z[k, l] >= z[k + 1, l], f"c10_k{k}_l{l}")
            add(sizes[k, l] >= sizes[k + 1, l], f"c11_k{k}_l{l}")
    for k in K:
        for l in L:
            add(linear_sum(u[i, k, l] for i in I) == z[k, l], f"c12_k{k}_l{l}")
    for i in I:
        for d in D:
            for t in T_hat:
                for k in K:
                    for l in L:
                        # (13) deliberately has no converse upper links.
                        add(U[i, d, t, k, l] >= u[i, k, l] + x[d, t, k, l] - 1,
                            f"c13_i{i}_d{d}_t{t}_k{k}_l{l}")
                add(linear_sum(U[i, d, t, k, l] for k in K for l in L) <= 1,
                    f"c14_i{i}_d{d}_t{t}")
    for i in I:
        for d in D:
            add(linear_sum(UV[i, d, tau] for tau in T) <= 1, f"c15_i{i}_d{d}")
        add(linear_sum(UV[i, d, tau] for d in D for tau in T) <= problem.days - 1, f"c16_i{i}")
    UT = {tau: [s for s in T_hat if s < tau or s > tau + TL] for tau in T}
    for i in I:
        for d in D:
            for tau in T:
                add((TL + 1) * (1 - UV[i, d, tau]) >= linear_sum(
                    U[i, d, s, k, l] for k in K for l in L for s in UT[tau]
                ), f"c17_i{i}_d{d}_t{tau}")
            add((TL + 1) * linear_sum(UV[i, d, tau] for tau in T) >= linear_sum(
                U[i, d, s, k, l] for k in K for l in L for s in T_hat
            ), f"c18_i{i}_d{d}")
    return _MilpModel(solver, y, z, v, x, u, U, UV)


def _set_solution_hint(model: _MilpModel, solution: InitialSolution) -> None:
    """Encode a validated schedule as a complete assignment to the model's variables."""
    ones = set()
    first_starts: dict[tuple[int, int], int] = {}
    for group in solution.groups:
        k, l, i = group.penalty_slot, group.course_id, group.teacher_id
        ones.add(model.z[k, l].index())
        ones.add(model.u[i, k, l].index())
        ones.update(model.y[j, k].index() for j in group.student_ids)
        for day, start in (group.first_lesson, group.second_lesson):
            ones.add(model.v[day, start, k, l].index())
            # The extended occupancy includes the end slot to account for the teacher's break.
            for slot in range(start, start + group.lesson_length + 1):
                ones.add(model.x[day, slot, k, l].index())
                ones.add(model.U[i, day, slot, k, l].index())
            first_starts[i, day] = min(first_starts.get((i, day), start), start)
    ones.update(model.UV[i, d, start].index() for (i, d), start in first_starts.items())
    variables = model.solver.variables()
    model.solver.SetHint(variables, [float(var.index() in ones) for var in variables])


def _decode_solution(problem: ProblemData, model: _MilpModel) -> InitialSolution:
    groups = []
    assigned: set[int] = set()
    for (k, l), formed in model.z.items():
        if formed.solution_value() < 0.5:
            continue
        students = tuple(student.id for student in problem.students if student.course_id == l
                         and model.y[student.id, k].solution_value() > 0.5)
        starts = sorted((d, t) for (d, t, group, course), variable in model.v.items()
                        if (group, course) == (k, l) and variable.solution_value() > 0.5)
        teachers = [i for (i, group, course), variable in model.u.items()
                    if (group, course) == (k, l) and variable.solution_value() > 0.5]
        if len(starts) != 2 or len(teachers) != 1:
            raise RuntimeError("the solver returned an inconsistent group assignment")
        groups.append(SolutionGroup(
            id=len(groups),
            course_id=l, student_ids=students, first_lesson=starts[0], second_lesson=starts[1],
            teacher_id=teachers[0], penalty=problem.group_penalties[l][k], penalty_slot=k,
            lesson_length=problem.courses[l].lesson_length,
        ))
        assigned.update(students)
    return InitialSolution(tuple(groups), tuple(j for j in range(problem.student_count) if j not in assigned),
                           model.solver.Objective().Value())


def solve_cp_sat(
    problem: ProblemData,
    options: MilpOptions | None = None,
    *,
    opening_time: str | None = None,
    initial_solution: InitialSolution | None = None,
) -> MilpResult:
    """Solve the full reference MILP on CP-SAT and return a validated result.

    An initial solution, if provided, must pass the full MILP schedule validator.
    The assignment supplies starting values for CP-SAT's search.
    The CP-SAT budget starts after the model and hint have been built.
    """
    started = time.perf_counter()
    options = options or MilpOptions()
    problem = normalize_group_penalties(problem)
    k_bar = validate_milp_problem(problem)
    _validate_opening_time(opening_time, problem.slots_per_day)
    if initial_solution is not None:
        validate_milp_solution(problem, initial_solution)
    if k_bar == 0:
        solution = InitialSolution((), tuple(student.id for student in problem.students), 0.0)
        validate_milp_solution(problem, solution)
        return MilpResult(solution, "optimal", 0.0, 0.0, 0.0, time.perf_counter() - started,
                          0.0, 0.0, "not needed (K_bar=0)", 0, 0, opening_time)
    solver = _create_solver(options)
    model = _build_model(problem, solver, k_bar)
    if initial_solution is not None:
        _set_solution_hint(model, initial_solution)
    built = time.perf_counter()
    status_code = solver.Solve()
    solved = time.perf_counter()
    statuses = {solver.OPTIMAL: "optimal", solver.FEASIBLE: "feasible",
                solver.INFEASIBLE: "infeasible", solver.UNBOUNDED: "unbounded",
                solver.ABNORMAL: "abnormal", solver.MODEL_INVALID: "model_invalid",
                solver.NOT_SOLVED: "not_solved"}
    status = statuses.get(status_code, "unknown")
    solution = None
    objective = gap = bound = None
    if status_code in (solver.OPTIMAL, solver.FEASIBLE):
        if not solver.VerifySolution(1e-6, True) or any(
            abs(variable.solution_value() - round(variable.solution_value())) > 1e-6
            for variable in solver.variables()
        ):
            raise RuntimeError("solver solution failed feasibility/integrality verification")
        solution = _decode_solution(problem, model)
        validate_milp_solution(problem, solution)
        objective = solution.objective
        candidate_bound = solver.Objective().BestBound()
        if math.isfinite(candidate_bound):
            bound = candidate_bound
    if objective is not None and bound is not None:
        gap = max(0.0, bound - objective) / max(1.0, abs(objective))
    return MilpResult(solution, status, objective, bound, gap, time.perf_counter() - started,
                      built - started, solved - built, solver.SolverVersion(),
                      solver.NumVariables(), solver.NumConstraints(), opening_time)


def save_milp_result(result: MilpResult, path: Path | str) -> None:
    """Export status/bounds, groups, physical lessons and actual teacher spans."""
    payload = asdict(result)
    payload["model_name"] = result.model_name
    payload["lessons"] = [asdict(lesson) for lesson in result.lessons]
    payload["teacher_workdays"] = [asdict(day) for day in result.teacher_workdays]
    payload["objective_gap_definition"] = "max(0, best_bound-objective)/max(1, abs(objective))"
    if result.solution is not None:
        payload["solution"]["accepted_students"] = result.solution.accepted_students
    destination = Path(path)
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(json.dumps(payload, ensure_ascii=False, indent=2, allow_nan=False), encoding="utf-8")
