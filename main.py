"""Run the paper's timetable solver and save the timetable and diagnostics."""

import argparse
from dataclasses import asdict, fields, replace
import json
import os
from pathlib import Path
from secrets import randbits
import subprocess
import sys
from typing import Sequence

from school_timetable import (
    MilpOptions, MilpResult, SolveResult, SolverOptions, VnsConfig, generate_orders,
    load_initial_solution, load_problem, load_vns_config, run_vns, save_milp_result,
    solve_cp_sat, solve_initial,
)
from school_timetable.analytics import summarize
from school_timetable.generators.orders import ORDER_SIZES
from school_timetable.milp import cp_sat_incumbent_from_log
from school_timetable.visualization import plot_schedule


PROJECT_ROOT = Path(__file__).resolve().parent
EXAMPLE_SIZES = ("toy", "small", "medium", "large")
DEFAULT_EXAMPLE = PROJECT_ROOT / "examples" / "small" / "test_1.txt"
DEFAULT_OUTPUT_DIR = PROJECT_ROOT / "results" / "small_demo"


def theta_values(
    theta_partitions: int = 3, theta_min: float = 0.0, theta_max: float = 1.0,
) -> list[float]:
    """Return the theta endpoints and intermediate bisection points.

    For bounds 0 and 1, zero partitions give [1, 0], one gives [1, 0.5, 0],
    and two give [1, 0.75, 0.5, 0]. Each SHAKE level begins at theta_max.
    Invalid bounds or a negative or noninteger partition count raise ValueError.
    """
    from school_timetable import _core

    options = SolverOptions(theta_min=theta_min, theta_max=theta_max, theta_partitions=theta_partitions)
    return _core.rdg_theta_values(options.theta_max, options.theta_min, options.theta_partitions)


def generate_main(arguments: Sequence[str] | None = None) -> Path:
    """Write one new student request matrix in the format read by load_problem."""
    parser = argparse.ArgumentParser(
        prog="main.py generate", description="Generate student requests and hourly availability",
    )
    parser.add_argument("--size", choices=tuple(ORDER_SIZES), default="medium",
                        help="instance size (default: medium)")
    parser.add_argument("--seed", type=int, help="unsigned 64-bit seed (default: random)")
    parser.add_argument("--output", type=Path, help="new TXT path (default: examples/<size>/orders_4_10.txt)")
    args = parser.parse_args(arguments)
    seed = randbits(64) if args.seed is None else args.seed
    path = args.output or PROJECT_ROOT / "examples" / args.size / "orders_4_10.txt"
    try:
        generate_orders(path, size=args.size, seed=seed)
    except FileExistsError:
        parser.error(f"{path} already exists. Choose a new path with --output.")
    except (ValueError, OSError) as exc:
        parser.error(str(exc))
    students, courses = ORDER_SIZES[args.size]
    print(f"size={args.size} students={students} courses={courses} seed={seed}")
    print(path)
    return path


def _schedule_path(solution: Path, teacher_id: int | None = None) -> Path:
    stem = "schedule" if solution.name == "solution.json" else f"{solution.stem}.schedule"
    if teacher_id is not None:
        stem += f".teacher_{teacher_id}"
    return solution.with_name(f"{stem}.png")


def plot_main(arguments: Sequence[str] | None = None) -> Path:
    """Render a saved timetable without loading an instance or starting VNS."""
    parser = argparse.ArgumentParser(
        prog="main.py plot", description="Draw a timetable from a saved solution JSON",
    )
    parser.add_argument("solution", type=Path, help="saved solution.json or solver result")
    parser.add_argument("--output", type=Path, help="PNG or SVG path (default: PNG beside the JSON)")
    parser.add_argument("--teacher-id", type=int, help="only show this teacher's lessons")
    parser.add_argument("--room-count", type=int, help="override the room count in the saved result")
    parser.add_argument("--no-legend", action="store_true", help="hide solution statistics")
    args = parser.parse_args(arguments)
    target = args.output or _schedule_path(args.solution, args.teacher_id)
    if target.suffix.lower() not in {".png", ".svg"}:
        parser.error("--output must end in .png or .svg")
    try:
        plot_schedule(args.solution, teacher_id=args.teacher_id, room_count=args.room_count,
                      output_path=target, show_legend=not args.no_legend)
    except (ValueError, OSError, RuntimeError) as exc:
        parser.error(str(exc))
    print(target)
    return target


def main(arguments: Sequence[str] | None = None) -> SolveResult:
    """Run one instance. Explicit CLI values override the corresponding JSON fields."""
    parser = argparse.ArgumentParser(
        description="Run VNS from GFP or a saved timetable",
        epilog="See python main.py plot --help to draw a saved solution, "
               "python main.py generate --help for input generation or "
               "python main.py cp-sat --help for the optional CP-SAT model.",
    )
    parser.add_argument("input", nargs="?", type=Path, help="problem TXT")
    parser.add_argument("--vns-config", type=Path, help="run JSON, e.g. config/vns.json")
    parser.add_argument("--config", type=Path, help="override the problem dimensions JSON")
    start = parser.add_mutually_exclusive_group()
    start.add_argument("--resume", "--initial-solution", type=Path, metavar="SOLUTION_JSON",
                       help="start a new VNS budget from this timetable")
    start.add_argument("--from-scratch", action="store_true", help="ignore the configured start and use GFP")
    parser.add_argument("--output-dir", type=Path, help="directory for solution.json and logs")
    parser.add_argument("--output", type=Path, help="explicit solution JSON path")
    parser.add_argument("--no-schedule", action="store_true", help="skip the timetable PNG")
    parser.add_argument("--schedule-legend", action=argparse.BooleanOptionalAction, default=True,
                        help="show solution statistics on schedule.png (default: on)")
    parser.add_argument("--time-limit", dest="time_limit_seconds", type=float, metavar="SECONDS",
                        help="additional VNS budget, 0 to validate and export the start")
    parser.add_argument("--seed", dest="random_seed", type=int, metavar="SEED")
    parser.add_argument("--shake-removal-rates", type=float, nargs="+", metavar="RATE")
    parser.add_argument("--theta-partitions", type=int)
    parser.add_argument("--theta-min", type=float)
    parser.add_argument("--theta-max", type=float)
    parser.add_argument("--profile", dest="collect_trace", action=argparse.BooleanOptionalAction,
                        help="include timings and VND reports when diagnostics are enabled")
    parser.add_argument("--diagnostics", dest="collect_diagnostics", action=argparse.BooleanOptionalAction,
                        help="enable or disable detailed search checkpoints and logs")
    parser.add_argument("--quiet", dest="print_vnd_summary", action="store_false", default=None,
                        help="suppress VND console output")
    args = parser.parse_args(arguments)
    try:
        if args.vns_config:
            config = load_vns_config(args.vns_config)
        else:
            config = VnsConfig(
                DEFAULT_EXAMPLE, DEFAULT_OUTPUT_DIR,
                options=SolverOptions(time_limit_seconds=1.0, random_seed=42, collect_trace=True),
            )
        overrides = {f.name: getattr(args, f.name) for f in fields(SolverOptions)
                     if getattr(args, f.name, None) is not None}
        config = replace(
            config, input=args.input or config.input, output_dir=args.output_dir or config.output_dir,
            instance_config=args.config or config.instance_config,
            initial_solution=None if args.from_scratch else args.resume or config.initial_solution,
            options=replace(config.options, **overrides),
        )
        path = args.output or config.output_dir / "solution.json"
        if args.vns_config and path.resolve() == args.vns_config.resolve():
            raise ValueError("output would overwrite the VNS configuration")
        result = run_vns(config, output=path)
    except (ValueError, OSError, OverflowError) as exc:
        parser.error(str(exc))
    summary = summarize(result)
    start_label = "resume" if config.initial_solution else "GFP"
    print(f"status={result.status} seed={result.seed} seconds={result.runtime_seconds:.3f}")
    print(f"{start_label}={result.initial_objective:g} best={result.best_objective:g} "
          f"accepted={summary.accepted_students} waiting={summary.waiting_students} "
          f"groups={summary.active_groups}")
    print(path)
    if not args.no_schedule:
        image = _schedule_path(path)
        try:
            plot_schedule(result, output_path=image, show_legend=args.schedule_legend)
        except (OSError, RuntimeError, ValueError) as exc:
            print(f"Could not save {image}: {exc}", file=sys.stderr)
        else:
            print(image)
    return result


def _solve_cp_sat_job(job_json: str) -> None:
    """Solve one example in the process whose native output goes to the run log."""
    job = json.loads(job_json)
    problem = load_problem(Path(job["source"]))
    initial = None
    if job["warm_start"]:
        initial = solve_initial(problem)
        print(f"GFP initial objective: {initial.objective:g}", flush=True)
    result = solve_cp_sat(
        problem, MilpOptions(**job["options"]), opening_time="09:00", initial_solution=initial,
    )
    save_milp_result(result, job["target"])


def run_cp_sat_example(
    size_class: str = "small",
    test_number: int = 1,
    time_limit_seconds: float = 3600,
    *,
    warm_start: bool = False,
    output_path: Path | str | None = None,
) -> MilpResult:
    """Solve a numbered example with CP-SAT and return the result.

    The result JSON, native log and incumbent history share the output basename.
    The time limit is for solver search. Enable warm_start to supply the GFP
    schedule as a hint. Set output_path to keep separate results for repeated runs.
    """
    if size_class not in EXAMPLE_SIZES:
        raise ValueError(f"size_class must be one of {', '.join(EXAMPLE_SIZES)}")
    if type(test_number) is not int or test_number < 1:
        raise ValueError("test_number must be a positive integer")
    if type(warm_start) is not bool:
        raise ValueError("warm_start must be bool")
    workers = getattr(os, "process_cpu_count", os.cpu_count)() or 1
    options = MilpOptions(
        time_limit_seconds=time_limit_seconds, num_threads=workers, random_seed=42, log_search=True,
    )

    source = PROJECT_ROOT / "examples" / size_class / f"test_{test_number}.txt"
    if not source.is_file():
        raise FileNotFoundError(f"example file not found: {source}")
    mode = "warm" if warm_start else "cold"
    target = Path(output_path) if output_path is not None else (
        PROJECT_ROOT / "results" / "CP_SAT" / f"{size_class}_{test_number}_{mode}.json"
    )
    if target.resolve() in {source.resolve(), source.with_suffix(".json").resolve(),
                            source.with_name("dim.json").resolve()}:
        raise ValueError("the CP-SAT output would overwrite the input data")
    target.parent.mkdir(parents=True, exist_ok=True)
    basename = target.stem if target.suffix.lower() == ".json" else target.name
    log_path = target.with_name(f"{basename}.log")
    progress_path = target.with_name(f"{basename}.progress.jsonl")

    print(f"CP-SAT: {size_class} {test_number}; {mode} start; "
          f"{time_limit_seconds:g}s; {workers} workers", flush=True)
    print(f"CP-SAT log: {log_path}\nIncumbent history: {progress_path}", flush=True)
    job = json.dumps({
        "source": str(source), "target": str(target), "options": asdict(options), "warm_start": warm_start,
    })
    command = [sys.executable, "-u", "-X", "utf8", str(Path(__file__).resolve()), "_cp-sat-job", job]
    with (log_path.open("w", encoding="utf-8", buffering=1) as log,
          progress_path.open("w", encoding="utf-8", buffering=1) as progress,
          subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           encoding="utf-8", errors="replace") as process):
        assert process.stdout is not None
        try:
            for line in process.stdout:
                log.write(line)
                point = cp_sat_incumbent_from_log(line)
                if point is not None:
                    progress.write(json.dumps(point) + "\n")
                print(line, end="", flush=True)
        except BaseException:
            process.terminate()
            raise
        if process.wait() != 0:
            raise RuntimeError(f"CP-SAT exited with code {process.returncode}. See {log_path}")

    payload = json.loads(target.read_text(encoding="utf-8"))
    if payload["solution"] is not None:
        payload["solution"] = load_initial_solution(target)
    result = MilpResult(**{field.name: payload[field.name] for field in fields(MilpResult)})
    print(f"CP-SAT: status={result.status}, objective={result.objective}, UB={result.best_bound}, "
          f"GAP={result.objective_gap}, solve time={result.solve_seconds:.3f}s")
    print(f"Result JSON: {target}")
    return result


def cp_sat_main(arguments: Sequence[str] | None = None) -> MilpResult:
    """Parse command-line options and run the selected CP-SAT example."""
    parser = argparse.ArgumentParser(
        prog="main.py cp-sat", description="Solve the full scheduling model on OR-Tools CP-SAT",
    )
    parser.add_argument("--size", choices=EXAMPLE_SIZES, default="small",
                        help="example size class (default: small)")
    parser.add_argument("--test-number", type=int, default=1, help="example number (default: 1)")
    parser.add_argument("--warm-start", action=argparse.BooleanOptionalAction, default=False,
                        help="use a GFP solution as a CP-SAT hint (default: off)")
    parser.add_argument("--time-limit", type=float, default=3600,
                        help="CP-SAT search limit in seconds (default: 3600)")
    parser.add_argument("--output", type=Path, help="explicit result JSON path")
    args = parser.parse_args(arguments)
    try:
        return run_cp_sat_example(
            args.size, args.test_number, args.time_limit,
            warm_start=args.warm_start, output_path=args.output,
        )
    except (ValueError, OSError, RuntimeError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    if sys.argv[1:2] == ["plot"]:
        plot_main(sys.argv[2:])
    elif sys.argv[1:2] == ["generate"]:
        generate_main(sys.argv[2:])
    elif sys.argv[1:2] == ["cp-sat"]:
        cp_sat_main(sys.argv[2:])
    elif sys.argv[1:2] == ["_cp-sat-job"]:
        _solve_cp_sat_job(sys.argv[2])
    else:
        main()
