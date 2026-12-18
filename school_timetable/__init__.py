"""Public API for the recovered school timetabling project."""

from .generators import generate_orders
from .io import load_problem
from .milp import MilpOptions, MilpResult, save_milp_result, solve_cp_sat
from .milp_validation import (
    MilpSolutionValidationError, validate_milp_problem, validate_milp_solution,
)
from .models import Course, ProblemData, StudentRequest
from .validation import ProblemValidationError, validate_problem
from .run import VnsConfig, load_vns_config, run_vns
from .solver import (
    InitialSolution,
    ConstructionProfile,
    GreedyProfile,
    SolverProfile,
    VnsSolutionMetrics,
    SolutionGroup,
    SolveResult,
    SolverOptions,
    load_initial_solution,
    save_initial_solution,
    save_solve_result,
    solve,
    solve_file,
    solve_initial,
    solve_vnd,
)

__all__ = [
    "Course", "ProblemData", "StudentRequest", "InitialSolution", "SolutionGroup",
    "SolveResult", "SolverOptions", "ConstructionProfile", "GreedyProfile",
    "SolverProfile", "VnsSolutionMetrics", "ProblemValidationError",
    "generate_orders", "load_problem", "validate_problem", "solve", "solve_file", "solve_initial",
    "solve_vnd", "load_initial_solution", "save_initial_solution", "save_solve_result",
    "VnsConfig", "load_vns_config", "run_vns",
    "MilpOptions", "MilpResult", "solve_cp_sat", "save_milp_result",
    "MilpSolutionValidationError", "validate_milp_problem", "validate_milp_solution",
]
