"""Single-instance VNS runs from Python or a JSON configuration."""

from dataclasses import asdict, dataclass, field, fields
import json
from pathlib import Path

from .solver import SolveResult, SolverOptions, save_solve_result, solve_file


@dataclass(frozen=True)
class VnsConfig:
    """Files and solver parameters for one run. A missing initial solution selects GFP."""

    input: Path
    output_dir: Path
    initial_solution: Path | None = None
    instance_config: Path | None = None
    options: SolverOptions = field(default_factory=SolverOptions)


def _unique_keys(pairs: list[tuple[str, object]]) -> dict[str, object]:
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate key {key!r}")
        result[key] = value
    return result


def load_vns_config(path: Path | str) -> VnsConfig:
    """Read one UTF-8 run file. Resolve relative paths beside it and reject invalid options."""
    source = Path(path).resolve()
    try:
        data = json.loads(source.read_text(encoding="utf-8-sig"), object_pairs_hook=_unique_keys)
        if not isinstance(data, dict):
            raise ValueError("expected a JSON object")
        allowed = {f.name for f in fields(VnsConfig)} | {"$schema"}
        if unknown := data.keys() - allowed:
            raise ValueError(f"unknown run fields: {', '.join(sorted(unknown))}")
        if "$schema" in data and not isinstance(data["$schema"], str):
            raise ValueError("$schema must be a string")
        options = data.get("options", {})
        if not isinstance(options, dict):
            raise ValueError("options must be a JSON object")
        if unknown := options.keys() - {f.name for f in fields(SolverOptions)}:
            raise ValueError(f"unknown solver options: {', '.join(sorted(unknown))}")

        paths = {}
        for key in ("input", "output_dir", "initial_solution", "instance_config"):
            value = data.get(key)
            if value is None and key in ("initial_solution", "instance_config"):
                continue
            if not isinstance(value, str) or not value.strip():
                raise ValueError(f"{key} must be a nonempty path string")
            paths[key] = (source.parent / value).resolve()
        return VnsConfig(**paths, options=SolverOptions(**options))
    except ValueError as exc:
        raise ValueError(f"{source}: {exc}") from exc


def run_vns(config: VnsConfig | Path | str, *, output: Path | None = None) -> SolveResult:
    """Solve one configured problem, save the solution and requested logs, and return it.

    A saved starting solution is checked against the input before a fresh VNS
    run. Refuse to overwrite the input files, including the starting solution.
    """
    source = None
    if not isinstance(config, VnsConfig):
        source = Path(config)
        config = load_vns_config(source)
    target = Path(output) if output is not None else Path(config.output_dir) / "solution.json"
    problem = Path(config.input)
    inputs = (source, problem, config.initial_solution, config.instance_config,
              problem.with_suffix(".json"), problem.with_name("dim.json"))
    if any(target.resolve() == Path(p).resolve() for p in inputs if p is not None):
        raise ValueError("output would overwrite an input file; choose a different output directory")
    if target.is_dir():
        raise ValueError(f"expected a solution filename, got a directory: {target}")
    target.parent.mkdir(parents=True, exist_ok=True)
    result = solve_file(problem, config.options, config.instance_config,
                        initial_solution=config.initial_solution)
    save_solve_result(result, target)
    if result.profile and result.profile.vns.initial_vnd:
        from .analytics.vnd_logs import analyze_lines, logs_from_profile

        profile = asdict(result.profile)
        analyze_lines(logs_from_profile(profile), target.parent / "vnd_analysis", save_log=True,
                      profiles=[("", profile)])
    return result
