"""Python interface to GFP, VND and VNS."""

from dataclasses import asdict, dataclass, replace
import json
from math import isclose
from pathlib import Path
import sys
import time

from .core import to_core_problem
from .models import ProblemData


@dataclass(frozen=True)
class SolutionGroup:
    id: int
    course_id: int
    student_ids: tuple[int, ...]
    first_lesson: tuple[int, int]
    second_lesson: tuple[int, int]
    teacher_id: int
    penalty: float
    penalty_slot: int
    lesson_length: int = 1


@dataclass(frozen=True)
class InitialSolution:
    groups: tuple[SolutionGroup, ...]
    unassigned_student_ids: tuple[int, ...]
    objective: float

    @property
    def accepted_students(self) -> int:
        return sum(len(group.student_ids) for group in self.groups)


@dataclass(frozen=True)
class SolverOptions:
    """VNS uses one time budget, including the first VND.

    Each SHAKE level starts at theta_max. A strict improvement resets the
    level and theta. Disable collect_diagnostics to suppress all detailed logs,
    or only print_vnd_summary to keep checkpoints without console output.
    """

    time_limit_seconds: float = 300.0
    random_seed: int = 0
    shake_removal_rates: tuple[float, ...] = (0.05, 0.075, 0.125, 0.20)
    collect_trace: bool = False
    theta_max: float = 1.0
    theta_min: float = 0.0
    theta_partitions: int = 3
    collect_diagnostics: bool = True
    print_vnd_summary: bool = True

    def __post_init__(self) -> None:
        for name in ("collect_trace", "collect_diagnostics", "print_vnd_summary"):
            if type(getattr(self, name)) is not bool:
                raise ValueError(f"{name} must be bool")
        if (type(self.time_limit_seconds) not in (int, float)
                or not 0 <= self.time_limit_seconds <= sys.float_info.max):
            raise ValueError("time_limit_seconds must be finite and nonnegative")
        if type(self.random_seed) is not int or not 0 <= self.random_seed < 2**64:
            raise ValueError("random_seed must be an unsigned 64-bit integer")
        if (not isinstance(self.shake_removal_rates, (list, tuple)) or not self.shake_removal_rates
                or any(type(rate) not in (int, float) or not 0 < rate <= 1
                       for rate in self.shake_removal_rates)):
            raise ValueError("shake_removal_rates must be a nonempty sequence of numbers in (0, 1]")
        object.__setattr__(self, "shake_removal_rates", tuple(self.shake_removal_rates))
        if (any(isinstance(value, bool) or not isinstance(value, (int, float))
                for value in (self.theta_min, self.theta_max))
                or not 0 <= self.theta_min <= self.theta_max <= 1):
            raise ValueError("theta bounds must satisfy 0 <= theta_min <= theta_max <= 1")
        if type(self.theta_partitions) is not int or not 0 <= self.theta_partitions <= 2 * sys.maxsize + 1:
            raise ValueError("theta_partitions must be a nonnegative integer that fits size_t")


@dataclass(frozen=True)
class GreedyProfile:
    """Metrics for GFP after the problem and its lesson pairs have been prepared."""

    groups_created: int
    candidates_examined: int
    candidates_removed_by_students: int
    candidates_removed_by_resources: int
    student_candidate_edges_processed: int
    candidate_updates: int
    student_potentials_evaluated: int
    max_top_bucket_size: int
    preprocessing_seconds: float
    course_selection_seconds: float
    candidate_selection_seconds: float
    compaction_seconds: float
    student_selection_seconds: float
    update_seconds: float


@dataclass(frozen=True)
class ConstructionProfile:
    total_seconds: float
    available_starts: int
    formation_pairs: int
    groups_added: int
    greedy: GreedyProfile | None = None


@dataclass(frozen=True)
class VndNeighborhoodProfile:
    name: str
    seconds: float
    passes: int
    candidates_considered: int
    feasible_candidates: int
    improved: bool
    improving_passes: int | None = None
    objective_gain: float | None = None
    realized_objective_gain: float | None = None


@dataclass(frozen=True)
class VndTransitionProfile:
    from_name: str
    from_improved: bool
    to: str
    runs: int
    improving_runs: int
    seconds: float
    objective_gain: float
    realized_objective_gain: float


@dataclass(frozen=True)
class VndProfile:
    total_seconds: float
    management_seconds: float
    management_calls: int
    restarts: int
    neighborhoods: tuple[VndNeighborhoodProfile, ...]
    summary_log: str = ""
    policy: str | None = None
    transitions: tuple[VndTransitionProfile, ...] = ()


@dataclass(frozen=True)
class VnsIterationProfile:
    level: int
    removal_rate: float
    objective_before: float
    objective_after: float
    shake_seconds: float
    vnd_seconds: float
    removed_groups: int
    shake_status: str
    accepted: bool
    vnd: VndProfile
    elapsed_seconds: float | None = None
    record_objective: float | None = None
    candidate_objective: float | None = None
    shake_distance: float | None = None
    final_distance: float | None = None
    theta: float | None = None
    theta_after: float | None = None
    theta_partitions: int | None = None
    theta_max: float | None = None
    theta_min: float | None = None
    theta_per_level: bool | None = None
    stagnation_before: int | None = None
    stagnation_after: int | None = None
    record_objective_before: float | None = None
    record_improved: bool | None = None
    record_gain: float | None = None


@dataclass(frozen=True)
class VnsProfile:
    total_seconds: float
    iterations: tuple[VnsIterationProfile, ...]
    initial_vnd: VndProfile | None = None


@dataclass(frozen=True)
class VnsSolutionMetrics:
    """Checkpoints after construction, SHAKE and every VND, including rejected outputs."""

    stage: str
    iteration: int
    level: int
    elapsed_seconds: float
    removal_rate: float
    theta: float
    status: str
    objective: float
    potential: float
    group_penalties: float
    accepted_students: int
    waiting_students: int
    active_groups: int
    group_sizes: tuple[int, ...]
    average_group_size: float
    student_distance_from_initial: float
    student_distance_from_current: float
    teacher_distance_from_initial: float
    teacher_distance_from_current: float
    checkpoint: int
    predecessor: int
    current_checkpoint: int
    accepted: bool | None
    student_timetable: tuple[tuple[int, int], ...]
    teacher_work_spans: tuple[tuple[int, int], ...]
    slots_per_day: int


@dataclass(frozen=True)
class SolverProfile:
    """Coarse solver timings with optional detailed construction and VNS profiles."""

    input_loading_seconds: float | None
    core_problem_conversion_seconds: float
    initial_construction_seconds: float
    initial_construction: ConstructionProfile | None
    vns_total_seconds: float
    vns: VnsProfile
    total_seconds: float


@dataclass(frozen=True)
class SolveResult:
    """Serializable outcome of a complete VNS run."""

    solution: InitialSolution
    initial_objective: float
    best_objective: float
    final_objective: float
    seed: int
    runtime_seconds: float
    status: str
    profile: SolverProfile | None = None
    solution_metrics: tuple[VnsSolutionMetrics, ...] = ()
    room_count: int | None = None
    instance_hash: str | None = None


def _group_from_core(group: object, problem: ProblemData) -> SolutionGroup:
    return SolutionGroup(
        id=group.id, course_id=group.course, student_ids=tuple(group.students),
        first_lesson=(group.first_lesson.day, group.first_lesson.time),
        second_lesson=(group.second_lesson.day, group.second_lesson.time), teacher_id=group.teacher,
        penalty=group.penalty, penalty_slot=group.penalty_slot,
        lesson_length=problem.courses[group.course].lesson_length,
    )


def _solution_from_core(core_solution: object, problem: ProblemData) -> InitialSolution:
    groups = tuple(_group_from_core(group, problem) for group in core_solution.groups)
    return InitialSolution(
        groups=groups,
        unassigned_student_ids=tuple(index for index, assignment in enumerate(core_solution.assignments) if assignment is None),
        objective=core_solution.objective,
    )


def _initial_solution_to_core(problem: ProblemData, core_problem: object,
                              solution: InitialSolution):
    """Validate and restore a saved schedule without constructing new groups."""
    from . import _core

    if not isinstance(solution, InitialSolution):
        raise ValueError("initial_solution must be an InitialSolution")
    restored = _core.Solution(core_problem)
    slots = set()
    for group in solution.groups:
        if not isinstance(group, SolutionGroup):
            raise ValueError("invalid initial_solution group")
        ids = (group.id, group.course_id, group.teacher_id, group.penalty_slot, *group.student_ids)
        if any(type(value) is not int or value < 0 for value in ids):
            raise ValueError("invalid initial_solution indices")
        slot = group.course_id, group.penalty_slot
        if (group.course_id >= problem.course_count or group.penalty_slot >= problem.max_groups_per_course
                or type(group.penalty) not in (int, float)
                or slot in slots or group.lesson_length != problem.courses[group.course_id].lesson_length
                or not isclose(group.penalty, problem.group_penalties[group.course_id][group.penalty_slot],
                               abs_tol=1e-7)):
            raise ValueError("invalid initial_solution course, duration or penalty")
        slots.add(slot)
        for start in (group.first_lesson, group.second_lesson):
            if len(start) != 2 or any(type(value) is not int for value in start):
                raise ValueError("invalid initial_solution lesson start")
        item = _core.Group()
        item.id, item.course, item.teacher = group.id, group.course_id, group.teacher_id
        item.students = list(group.student_ids)
        item.first_lesson = _core.DateTimeSlot(*group.first_lesson)
        item.second_lesson = _core.DateTimeSlot(*group.second_lesson)
        item.penalty, item.penalty_slot = group.penalty, group.penalty_slot
        added, reason = restored.add_group(item)
        if not added:
            raise ValueError(f"invalid initial_solution: {reason}")
    validation = _core.validate_solution_state(core_problem, restored)
    if not validation.feasible:
        raise ValueError(f"invalid initial_solution: {validation.violations}")
    waiting = tuple(i for i, group in enumerate(restored.assignments) if group is None)
    if (type(solution.objective) not in (int, float)
            or any(type(i) is not int for i in solution.unassigned_student_ids)
            or tuple(sorted(solution.unassigned_student_ids)) != waiting
            or not isclose(solution.objective, restored.objective, abs_tol=1e-6)):
        raise ValueError("invalid initial_solution waiting set or objective")
    return restored


def _construction_profile(trace: object) -> ConstructionProfile:
    return ConstructionProfile(
        trace.total_seconds, trace.available_starts, trace.formation_pairs, trace.groups_added,
        GreedyProfile(**{name: getattr(trace.greedy, name) for name in GreedyProfile.__dataclass_fields__}),
    )


def _vnd_profile(trace: object) -> VndProfile:
    return VndProfile(
        total_seconds=trace.total_seconds,
        management_seconds=trace.management_seconds,
        management_calls=trace.management_calls,
        restarts=trace.restarts,
        summary_log=trace.summary_log,
        policy=trace.policy,
        transitions=tuple(VndTransitionProfile(**{
            name: getattr(item, name) for name in VndTransitionProfile.__dataclass_fields__
        }) for item in trace.transitions),
        neighborhoods=tuple(VndNeighborhoodProfile(**{
            name: getattr(item, name) for name in VndNeighborhoodProfile.__dataclass_fields__
        }) for item in trace.neighborhoods),
    )


def _vns_profile(trace: object) -> VnsProfile:
    return VnsProfile(
        total_seconds=trace.total_seconds,
        initial_vnd=_vnd_profile(trace.initial_vnd) if trace.initial_vnd is not None else None,
        iterations=tuple(VnsIterationProfile(
            vnd=_vnd_profile(item.vnd),
            **{name: getattr(item, name) for name in VnsIterationProfile.__dataclass_fields__ if name != "vnd"},
        ) for item in trace.iterations),
    )


def solve_initial(problem: ProblemData) -> InitialSolution:
    """Construct and validate the initial timetable with GFP."""
    from . import _core

    core_problem = to_core_problem(problem)
    initial = _core.formation_of_groups(core_problem, _core.Solution(core_problem))
    return _solution_from_core(initial, problem)


def solve_vnd(problem: ProblemData, *, initial_solution: InitialSolution | None = None) -> InitialSolution:
    """Run one complete VND on a supplied timetable or the GFP timetable."""
    from . import _core

    core_problem = to_core_problem(problem)
    initial = (_core.formation_of_groups(core_problem, _core.Solution(core_problem))
               if initial_solution is None else
               _initial_solution_to_core(problem, core_problem, initial_solution))
    return _solution_from_core(_core.vnd(core_problem, initial), problem)


def solve(
    problem: ProblemData, options: SolverOptions | None = None, *,
    initial_solution: InitialSolution | None = None,
) -> SolveResult:
    """Improve a supplied schedule, or construct one, with reproducible C++ VNS.

    A supplied schedule is validated before search and skips construction,
    including when it is empty. Invalid schedules raise ValueError.
    With a positive budget, VND prepares the schedule before the first SHAKE.
    Solution checkpoint metrics require collect_diagnostics but are independent
    of collect_trace. The final solution is always validated.
    """
    from . import _core

    selected = options or SolverOptions()
    collect_trace = selected.collect_diagnostics and selected.collect_trace
    core_options = _core.SolverOptions()
    if not hasattr(_core.GreedyMetrics, "student_potentials_evaluated"):
        raise RuntimeError("Rebuild the Python extension with python -m pip install -e .")
    for name in SolverOptions.__dataclass_fields__:
        setattr(core_options, name, getattr(selected, name))
    total_started = time.perf_counter()
    conversion_started = time.perf_counter()
    core_problem = to_core_problem(problem)
    conversion_seconds = time.perf_counter() - conversion_started
    initial_started = time.perf_counter()
    if initial_solution is not None:
        initial = _initial_solution_to_core(problem, core_problem, initial_solution)
        construction_trace = None
    elif collect_trace:
        initial, construction_trace = _core.formation_of_groups_with_trace(core_problem, _core.Solution(core_problem))
    else:
        initial = _core.formation_of_groups(core_problem, _core.Solution(core_problem))
        construction_trace = None
    initial_seconds = time.perf_counter() - initial_started
    vns_started = time.perf_counter()
    final, search = _core.vns(core_problem, initial, core_options)
    vns_seconds = time.perf_counter() - vns_started
    validation = _core.validate_solution_state(core_problem, final)
    if not validation.feasible:
        raise RuntimeError("VNS result failed feasibility validation: " + "; ".join(validation.violations))
    final_solution = _solution_from_core(final, problem)
    profile = None
    if collect_trace or not selected.collect_diagnostics:
        profile = SolverProfile(
            input_loading_seconds=None,
            core_problem_conversion_seconds=conversion_seconds,
            initial_construction_seconds=initial_seconds,
            initial_construction=(_construction_profile(construction_trace)
                                  if construction_trace is not None else None),
            vns_total_seconds=vns_seconds,
            vns=(_vns_profile(search.trace) if collect_trace
                 else VnsProfile(total_seconds=search.runtime_seconds, iterations=())),
            total_seconds=time.perf_counter() - total_started,
        )
    return SolveResult(
        solution=final_solution,
        initial_objective=search.initial_objective,
        best_objective=search.best_objective,
        final_objective=final_solution.objective,
        seed=selected.random_seed,
        runtime_seconds=search.runtime_seconds,
        status=search.status,
        profile=profile,
        solution_metrics=tuple(VnsSolutionMetrics(**{
            name: (tuple(tuple(pair) for pair in getattr(item, name))
                   if name in {"student_timetable", "teacher_work_spans"}
                   else tuple(item.group_sizes) if name == "group_sizes" else getattr(item, name))
            for name in VnsSolutionMetrics.__dataclass_fields__
        }) for item in search.solution_metrics),
        room_count=core_problem.room_count,
    )


def solve_file(
    path: Path, options: SolverOptions | None = None, config_path: Path | None = None, *,
    initial_solution: InitialSolution | Path | str | None = None,
) -> SolveResult:
    """Load a problem and run VNS from GFP or a validated saved schedule.

    config_path overrides the instance dimensions only. Pass a solution or
    its JSON path to skip GFP and start a fresh time budget from that schedule.
    Invalid inputs or an incompatible schedule raise ValueError before search.
    """
    from .io import instance_hash, load_problem

    selected = options or SolverOptions()
    total_started = time.perf_counter()
    loading_started = time.perf_counter()
    path = Path(path)
    problem = load_problem(path, config_path)
    fingerprint = instance_hash(path, config_path)
    if isinstance(initial_solution, (str, Path)):
        initial_solution = load_initial_solution(initial_solution, expected_instance_hash=fingerprint)
    loading_seconds = time.perf_counter() - loading_started
    result = solve(problem, selected, initial_solution=initial_solution)
    profile = result.profile
    if profile is not None:
        profile = replace(profile, input_loading_seconds=loading_seconds,
                          total_seconds=time.perf_counter() - total_started)
    return replace(result, profile=profile, instance_hash=fingerprint)


def load_initial_solution(path: Path | str, *, expected_instance_hash: str | None = None) -> InitialSolution:
    """Read a saved timetable or the solution embedded in a solver result.

    If both hashes are present, a different instance raises ValueError.
    The solver checks physical feasibility even for files without a hash.
    """
    solution, _ = _load_solution_with_rooms(path, expected_instance_hash=expected_instance_hash)
    return solution


def _load_solution_with_rooms(
    path: Path | str, *, expected_instance_hash: str | None = None,
) -> tuple[InitialSolution, int | None]:
    """Keep the saved room count available without reading large result JSON files twice."""
    source = Path(path)
    try:
        payload = json.loads(source.read_text(encoding="utf-8-sig"))
        room_count = payload.get("room_count") if isinstance(payload, dict) else None
        if (isinstance(payload, dict) and expected_instance_hash is not None
                and payload.get("instance_hash") not in (None, expected_instance_hash)):
            raise ValueError("instance_hash mismatch: check the input TXT and dimensions JSON")
        if isinstance(payload, dict) and "groups" not in payload:
            payload = payload.get("solution", payload.get("reference_solution"))
        if not isinstance(payload, dict):
            raise ValueError("JSON must contain a saved solution")
        if not isinstance(payload["groups"], list):
            raise ValueError("groups must be a JSON array")
        groups = []
        for item in payload["groups"]:
            values = dict(item)
            for key in ("student_ids", "first_lesson", "second_lesson"):
                values[key] = tuple(values[key])
            groups.append(SolutionGroup(**values))
        solution = InitialSolution(tuple(groups), tuple(payload["unassigned_student_ids"]),
                                   payload["objective"])
        return solution, room_count
    except (KeyError, TypeError, ValueError) as exc:
        raise ValueError(f"invalid saved solution {source}: {exc}") from exc


def save_initial_solution(solution: InitialSolution, path: Path) -> None:
    """Serialize an initial solution to a stable JSON representation."""
    payload = asdict(solution)
    payload["accepted_students"] = solution.accepted_students
    Path(path).write_text(json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")


def save_solve_result(
    result: SolveResult, path: Path, *, save_diagnostics: bool = True,
) -> None:
    """Save solution JSON and optional CSV and JSONL checkpoint logs."""
    path = Path(path)
    payload = asdict(result)
    payload["solution"]["accepted_students"] = result.solution.accepted_students
    path.write_text(json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")
    if not save_diagnostics or not result.solution_metrics:
        return

    from .analytics.search_metrics import (
        search_metric_rows, solution_vector_records, write_search_metrics, write_solution_vectors,
    )

    write_search_metrics(path.with_suffix(".search_metrics.csv"), search_metric_rows(payload))
    write_solution_vectors(path.with_suffix(".solution_vectors.jsonl"), solution_vector_records(payload))
