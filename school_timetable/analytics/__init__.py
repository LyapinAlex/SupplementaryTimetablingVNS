"""Small, serialization-friendly solution analytics."""

from dataclasses import dataclass

from ..solver import InitialSolution, SolveResult


@dataclass(frozen=True)
class SolutionSummary:
    objective: float
    accepted_students: int
    waiting_students: int
    active_groups: int
    group_sizes: tuple[int, ...]
    average_group_size: float
    runtime_seconds: float | None


def summarize(solution: InitialSolution | SolveResult, runtime: float | None = None) -> SolutionSummary:
    """Return the standard metrics used by the console summary."""
    if isinstance(solution, SolveResult):
        runtime = solution.runtime_seconds if runtime is None else runtime
        solution = solution.solution
    sizes = tuple(len(group.student_ids) for group in solution.groups)
    return SolutionSummary(
        objective=solution.objective,
        accepted_students=solution.accepted_students,
        waiting_students=len(solution.unassigned_student_ids),
        active_groups=len(solution.groups),
        group_sizes=sizes,
        average_group_size=sum(sizes) / len(sizes) if sizes else 0.0,
        runtime_seconds=runtime,
    )
