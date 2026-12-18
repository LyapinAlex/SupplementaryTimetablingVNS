# Configuring VNS for one instance

**English** · [Русская версия](README.ru.md) · [Project overview](../README.md) · [C++ build](../cpp/README.md)

Before the first run, [build the package and activate Conda](../README.md#install-on-windows-x64). In a new PowerShell session, load the Conda hook and activate the environment. Run all commands from the repository root.

```powershell
. "$HOME\miniconda3\shell\condabin\conda-hook.ps1"
conda activate timetabling
```

If you chose a different environment name, replace `timetabling` with that name.

Each invocation processes one TXT file. Edit a copy of [vns.json](vns.json) or supply command-line arguments. The commands below use `examples/small/test_1.txt` and `examples/small/dim.json`. If you do not have these files, use the [installation example](../README.md#check-the-installation).

## Settings from the paper

Choose the command for the desired search budget. Both commands start from GFP on `small/test_1` and use the removal rates and θ bounds from [vns.json](vns.json).

```powershell
# Section 7.3
python main.py --vns-config config/vns.json --time-limit 300 --theta-partitions 5 --output-dir results/runs/small/test_1/300s

# Section 7.4
python main.py --vns-config config/vns.json --time-limit 3600 --theta-partitions 3 --output-dir results/runs/small/test_1/3600s
```

[Search settings in the paper](../README.md#search-settings-in-the-paper)

## Start from scratch

```powershell
python main.py --vns-config config/vns.json
```

The example config uses GFP on `examples/small/test_1.txt`, a five-second limit and seed 42. The solver writes `results/runs/small/test_1/start/solution.json`. You can also run the same instance without a configuration file.

```powershell
python main.py examples/small/test_1.txt --time-limit 5 --seed 42 --no-diagnostics --output-dir results/runs/small/test_1/start
```

## Resume from a saved timetable

To continue from the file created above, pass it with `--resume`. The new timetable goes to `results/runs/small/test_1/resume/solution.json`.

```powershell
python main.py --vns-config config/vns.resume.json --resume results/runs/small/test_1/start/solution.json
```

Without `--resume`, [vns.resume.json](vns.resume.json) reads `results/VNS_record/small/test_1/solution.json`. If the timetable is in `VNS_record.rar`, extract it to that path or set `initial_solution` to another JSON file.

You can use schedules from `GFP`, `VNS_aver` and `VNS_record`, as well as output from `save_solve_result` and `save_initial_solution`. The loader accepts a `solution` or `reference_solution` object, or a schedule with `groups` at the root. Supply the original TXT and instance parameters to recover student availability and resource limits.

The solver restores groups, student assignments, teachers, lesson times, penalties and the waiting list. It checks feasibility and recomputes the objective. If the file contains `instance_hash`, the solver checks the SHA-256 digest of the original TXT bytes followed by the parameter JSON bytes. Changing the encoding or line endings can change the digest.

VNS starts with a fresh budget and a random generator initialized from the specified seed. The first VND uses the loaded timetable. The previous generator state, SHAKE level and iteration number are discarded. The objective can stay the same.

Use `--time-limit 0` to validate and export the starting timetable without searching. On resume, `resume=...` shows the loaded objective. With no starting file, a zero budget returns the GFP timetable.

```powershell
python main.py --vns-config config/vns.resume.json --resume results/runs/small/test_1/start/solution.json --time-limit 0 --output-dir results/runs/small/test_1/check
```

## Files and options

Relative paths in JSON start at the directory containing the configuration. Command-line paths start at the current working directory. Explicit arguments override the corresponding JSON fields and leave other settings intact.

| JSON field | Argument | Purpose |
| --- | --- | --- |
| `input` | First positional argument | Required TXT with two binary rows listing course choices and hourly availability. |
| `output_dir` | `--output-dir` | Required directory for the new `solution.json` and logs. An explicit `--output` path takes precedence. |
| `instance_config` | `--config` | Optional dimensions JSON. For `test_1.txt`, the loader first looks for `test_1.json`, then `dim.json` in the same folder. |
| `initial_solution` | `--resume` or `--initial-solution` | Saved timetable. Omit the field, set it to `null` or use `--from-scratch` to start from GFP. |
| `options` | See below | Optional VNS settings. |

The table shows `SolverOptions` defaults for fields omitted from a run JSON. Both supplied files select short runs with detailed logging disabled. Without `--vns-config`, `main.py` defaults to one second, seed 42 and profiling enabled.

| Field in `options` | Default | Argument and meaning |
| --- | --- | --- |
| `time_limit_seconds` | `300` | `--time-limit` sets a nonnegative search budget in seconds. |
| `random_seed` | `0` | `--seed` accepts integers from 0 to 18446744073709551615. |
| `shake_removal_rates` | `[0.05, 0.075, 0.125, 0.2]` | `--shake-removal-rates 0.05 0.075 0.125 0.2` sets a nonempty list of fractions in (0, 1]. |
| `theta_min` | `0` | `--theta-min` sets the lower bound for θ. |
| `theta_max` | `1` | `--theta-max` sets the initial θ at each level. The bounds must satisfy 0 ≤ θ_min ≤ θ_max ≤ 1. |
| `theta_partitions` | `3` | `--theta-partitions` sets the nonnegative number of intermediate θ values. |
| `collect_diagnostics` | `true` | `--diagnostics` or `--no-diagnostics` controls checkpoints, detailed profiling and VND output. |
| `collect_trace` | `false` | `--profile` or `--no-profile` controls iteration profiles and VND reports when diagnostics are enabled. |
| `print_vnd_summary` | `true` | `--quiet` suppresses console summaries. |

The timer starts after input loading and GFP construction. The first VND counts toward the limit. A step in progress runs to completion, so `runtime_seconds` can exceed the limit. Even with the same seed, machine speed can affect the number of completed iterations.

## Output and diagnostics

`solution.json` contains groups, waiting students, the starting score `initial_objective`, the best score `best_objective`, the final score `final_objective`, the seed and the elapsed time. Pass this file to `--resume` to continue. The output path must differ from the input timetable. Use a separate directory for each run to avoid overwriting the previous result.

The VNS command also writes [`schedule.png`](../README.md#plot-a-timetable) beside `solution.json` even with diagnostics disabled. Use `--no-schedule` to skip it or `--no-schedule-legend` to hide the statistics.

Enable checkpoints and profiling to inspect the search.

```powershell
python main.py --vns-config config/vns.json --time-limit 1 --diagnostics --profile --quiet --output-dir results/runs/small/test_1/debug
```

This creates `solution.search_metrics.csv`, `solution.solution_vectors.jsonl` and the `vnd_analysis` directory. Detailed logs can grow large during long runs. Use the supplied configuration settings to keep output small. For more detail, see `docs/vnd_logging.md` and `docs/vnd_log_analytics.md` in the local documentation (Russian).

## Python

```python
from dataclasses import replace
from pathlib import Path
from school_timetable import load_vns_config, run_vns

cfg = load_vns_config("config/vns.resume.json")
cfg = replace(
    cfg,
    initial_solution=Path("results/runs/small/test_1/start/solution.json"),
    output_dir=Path("results/runs/small/test_1/python"),
    options=replace(cfg.options, time_limit_seconds=5, random_seed=44),
)
result = run_vns(cfg)
print(result.initial_objective, result.best_objective, result.runtime_seconds)
```

`run_vns` also accepts a JSON path and saves the result automatically. To work in memory, use `solve_file` with `initial_solution` or pass an object from `load_initial_solution` to `solve`.

## Validate the configuration

Both examples reference [vns.schema.json](vns.schema.json) through `$schema`. In PowerShell 7 with JSON Schema 2020-12 support, check both files with the following commands.

```powershell
Test-Json -LiteralPath config/vns.json -SchemaFile config/vns.schema.json
Test-Json -LiteralPath config/vns.resume.json -SchemaFile config/vns.schema.json
```

The Python loader also checks types, field names, duplicate keys and θ bounds. An `instance_hash mismatch` means the input bytes differ from those used for the saved schedule. Check the instance size, number and dimensions file.
