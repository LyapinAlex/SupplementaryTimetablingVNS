# Variable Neighborhood Search for Supplementary School Timetabling

**English** · [Русская версия](README.ru.md) · [Generate data](#generate-student-requests) · [Plot a timetable](#plot-a-timetable) · [VNS configuration](config/README.md) · [C++ build and debugging](cpp/README.md)

Given students’ course requests and availability, the solver forms groups and schedules two lessons per group on nonconsecutive days with the same teacher. Each student can join at most one group. The goal is to **maximize the number of students admitted minus the penalties for opening groups**.

## How the algorithm works

The solver implements the method from *A VNS for supplementary school timetabling*.

1. **Greedy group formation (GFP).** Choose the course with the largest estimated gain and a feasible pair of lesson times. If more students are available than the group can hold, give priority to those with fewer feasible pairs.
2. **Improve it locally (VND).** Before each pass, Management reassigns students by minimum-cost flow. Variable Neighborhood Descent rebuilds groups for a teacher on a given day (NTR), a course on a given day (NCR), and a teacher–course pair across the week (NTCR). Finally, it tries changing a teacher’s day off (NTD). An improvement restarts the search at NTR.
3. **Explore other timetables (VNS).** SHAKE removes a fraction of the groups. VND rebuilds and improves the timetable. Variable Neighborhood Search varies the removal fraction, returns to the first level after a strict score improvement and keeps the best timetable found. When scores tie, it prefers the timetable with higher total potential for waiting students.

The C++17 core runs the search and checks feasibility. Python handles input, configuration, logs and export through pybind11. VNS needs no external solver. [CP-SAT](#optional-cp-sat-model) is available for comparison.

## Install on Windows x64

Install CMake 4.2 or newer and Visual Studio 2026 with **Desktop development with C++**, the x64 MSVC toolchain and a Windows SDK. The Windows build uses the generator specified in [pyproject.toml](pyproject.toml).

From the repository root in a Conda-enabled PowerShell session, create the Python 3.14 environment from [environment.yml](environment.yml) and build the package.

```powershell
cmake --version
conda env create -f environment.yml
conda activate timetabling
python -m pip install -e . --no-build-isolation
python -c "import sys; from school_timetable import _core; print(sys.executable); print(_core.__file__)"
```

The last command prints the Python executable and the compiled `_core` extension. If the environment already exists, replace the creation command with `conda env update -n timetabling -f environment.yml`.

### Reactivate and rebuild

In a new terminal, run `conda activate timetabling`. If PowerShell stays in `base`, load the Conda hook first. Adjust the path if you installed Miniconda elsewhere.

```powershell
. "$HOME\miniconda3\shell\condabin\conda-hook.ps1"
conda activate timetabling
```

If you already built the project in another Conda environment, activate that environment by name. Check where Python loads the package from.

```powershell
python -c "import school_timetable as st; print(st.__file__)"
```

If the path points to an old checkout or the import fails after moving the repository, reinstall the editable package from the new root. Repeat this step after editing C++ code or bindings. Close processes using `_core` first. With the dependencies installed, you can rebuild offline.

```powershell
python -m pip install -e . --no-build-isolation --no-index --no-deps
```

Python and JSON edits take effect on the next run. If Python cannot import `_core`, check that your terminal and editor use the same interpreter.

## Check the installation

If you have `examples/medium/dim.json`, you can [generate a full instance](#generate-student-requests) and run VNS. To check the installation with a four-student example, create `examples/toy/` and save these two files inside it.

**`examples/toy/toy.txt`**

```text
1 1 1 1
1 0 1  1 0 1  1 0 1  1 0 0
```

**`examples/toy/toy.json`**

```json
{
  "days": 3,
  "slots_per_day": 1,
  "times_in_hour": 4,
  "teacher_count": 1,
  "room_count": 1,
  "g_min": 2,
  "g_max": 4,
  "teacher_max_day_span": 4,
  "teacher_break": 1,
  "courses": [4],
  "max_groups_per_course": 1,
  "group_penalties": [[0.5]]
}
```

All four students request the same course. The first three are available on days 0 and 2. The fourth can attend only on day 0.

```powershell
python main.py examples/toy/toy.txt --time-limit 1 --seed 42 --no-diagnostics --output-dir results/toy
```

The solver writes `results/toy/solution.json`. The three eligible students can form one group. The objective for that group is **2.5** after the 0.5 opening penalty.

### Input format

The TXT file contains two rows of space-separated binary values. Both rows list data in student order.

| Row | Layout | Meaning |
| --- | --- | --- |
| 1 | Student × course | Exactly one course must be selected per student. |
| 2 | Student × day × hour | A 1 allows lesson starts during the indicated hour. |

In this format, `slots_per_day` counts hourly columns in the input. With `times_in_hour` set to 4, each hour expands into four 15-minute start slots. Course lengths, teacher breaks and maximum daily spans use these smaller slots. The example's `courses: [4]` defines one course with one-hour lessons.

The loader reads the JSON file with the same stem as the TXT file and falls back to the dataset's `dim.json`. Use `--config` to specify a different instance JSON.

## Generate student requests

The [Python generator](school_timetable/generators/orders.py) writes the two binary rows described above. Run these commands from the repository root to generate a new instance and solve it with VNS.

```powershell
python main.py generate --size medium --seed 42
python main.py examples/medium/orders_4_10.txt --time-limit 5 --no-diagnostics --output-dir results/generated/medium
```

| Size | Students | Courses |
| --- | ---: | ---: |
| `small` | 150 | 3 |
| `medium` (default) | 300 | 8 |
| `large` | 500 | 13 |

Each student requests one course and selects three to six days per week. The same two- to four-hour window applies on every selected day, within the school's eleven-hour day. The generator follows the active rules in the original C++ `Source.cpp`, including the Visual C++ day shuffle. It needs only the Python standard library.

The default output is `examples/<size>/orders_4_10.txt`. Existing files are protected. For another instance, pass a new path such as `--output examples/medium/requests_2.txt`. Keep the TXT beside the matching `dim.json` so the solver can read the resource limits and penalties. The generator leaves these parameters unchanged.

Omit `--seed` to print a fresh seed. Reuse it to reproduce the same TXT. The solver has its own search seed.

```python
from school_timetable import generate_orders, load_problem

path = generate_orders("examples/small/requests.txt", size="small", seed=42)
problem = load_problem(path)
```

## Plot a timetable

The VNS command saves `schedule.png` beside `solution.json`. Add `--no-schedule` to skip the image or `--no-schedule-legend` to hide the statistics. The Conda environment includes Matplotlib. For an existing environment without it, run `python -m pip install "matplotlib>=3.8"`.

To draw a saved solution without running VNS, use `plot`. The first command recreates the PNG. The second saves a separate SVG for teacher 0.

```powershell
python main.py plot results/runs/small/test_1/start/solution.json
python main.py plot results/runs/small/test_1/start/solution.json --teacher-id 0 --output results/teacher_0.svg
```

Each lesson has two lines. For example, **G3 · C2** means group 3 of course 2, and **T0 · N6** means teacher 0 and six students. The group number starts at 1 within each course (`penalty_slot + 1`). Course and teacher IDs match the JSON. Both lessons carry the same labels, and colors identify teachers.

The legend summarizes the full solution. Use `--no-legend` to hide it. Room columns come from the saved `room_count`. If it is missing, pass `--room-count 2` for two rooms or omit it to pack overlapping lessons automatically.

In Python, [`plot_schedule`](school_timetable/visualization/__init__.py) accepts a JSON path, an initial timetable or a VNS result and returns a Matplotlib figure.

```python
from school_timetable.visualization import plot_schedule

figure = plot_schedule("results/runs/small/test_1/start/solution.json",
                       output_path="results/schedule.png")
```

## Continue from a saved timetable

```powershell
python main.py examples/toy/toy.txt --resume results/toy/solution.json --time-limit 2 --seed 43 --no-diagnostics --output-dir results/toy-next
```

The solver checks the saved groups, students, penalties and objective against the input. When available, it also compares the stored hash of the TXT and dimensions JSON. It skips initial group construction and starts a fresh search from the saved timetable. The time budget, random generator and neighborhood sequence restart. Use a separate output directory to keep the previous solution.

## Configure a run

[Start from GFP](config/vns.json) · [Resume from JSON](config/vns.resume.json) · [All options](config/README.md) · [JSON Schema](config/vns.schema.json)

The supplied configurations use local research data. To use the example above, override the input and output paths on the command line.

```powershell
python main.py examples/toy/toy.txt --vns-config config/vns.json --output-dir results/toy-config
python main.py examples/toy/toy.txt --vns-config config/vns.resume.json --resume results/toy/solution.json --output-dir results/toy-resumed
```

Paths in a configuration file are relative to that file. Command-line paths are relative to the working directory. Command-line arguments override JSON settings. Add `--diagnostics --profile --quiet` to save detailed search metrics and VND logs without console summaries.

## Search settings in the paper

Section 7 of *A VNS for supplementary school timetabling* covers 30 instances, ten each of `small`, `medium` and `large`. The five-minute and one-hour VNS series start from GFP and use removal rates of 5%, 7.5%, 12.5% and 20%. The argument `--theta-partitions` sets the number of subdivisions *q*.

| Section | VNS search time | *q* | Runs per instance |
| --- | ---: | ---: | ---: |
| 7.3 | 300 s | 5 | 20 |
| 7.4 | 3,600 s | 3 | 2 |

Each command below starts one search on the local instance `small/test_1`. The time and subdivision settings override the values in the example JSON.

```powershell
python main.py --vns-config config/vns.json --time-limit 300 --theta-partitions 5 --output-dir results/runs/small/test_1/300s
python main.py --vns-config config/vns.json --time-limit 3600 --theta-partitions 3 --output-dir results/runs/small/test_1/3600s
```

The initial VND counts toward the limit. A search step already in progress finishes before the solver stops, so elapsed time can exceed the requested budget.

## Python API

```python
from pathlib import Path
from school_timetable import SolverOptions, save_solve_result, solve_file

instance = Path("examples/toy/toy.txt")
options = SolverOptions(time_limit_seconds=1, random_seed=42, collect_diagnostics=False)
result = solve_file(instance, options)
print(result.status, result.best_objective, result.solution.accepted_students)

output = Path("results/python")
output.mkdir(parents=True, exist_ok=True)
save_solve_result(result, output / "solution.json")
continued = solve_file(instance, options, initial_solution=output / "solution.json")
print(continued.initial_objective, continued.best_objective)
```

Use `run_vns("config/vns.json")` from `school_timetable` to run a configured instance and save its output automatically. The lower-level functions `solve_initial`, `solve_vnd` and `solve` accept an in-memory problem.

## Optional CP-SAT model

The [reference model](school_timetable/milp.py) uses OR-Tools CP-SAT. Install the optional dependency in the active environment. The commands below use the local research instance `examples/small/test_1.txt` and its `dim.json`.

```powershell
python -m pip install "ortools>=9.12,<10"
python main.py cp-sat --size small --test-number 1 --time-limit 3600
python main.py cp-sat --size small --test-number 1 --time-limit 3600 --warm-start
```

Sections 7.2 and 7.3 use 24 threads and seed 42. The command line uses seed 42 and the available CPU count. `--warm-start` supplies the GFP timetable as a hint. The time limit covers search after model construction. Each run writes a result JSON, a solver log and a `.progress.jsonl` history under `results/CP_SAT/`. Use `--output` to choose a new JSON path for repeated runs. A result with `solution: null` contains no timetable.

For the [installation example](#check-the-installation) or another TXT file, call the same model from Python.

```python
from pathlib import Path
from school_timetable import MilpOptions, load_problem, solve_cp_sat

problem = load_problem(Path("examples/toy/toy.txt"))
result = solve_cp_sat(problem, MilpOptions(time_limit_seconds=60))
print(result.status, result.objective, result.best_bound)
```

## Standalone C++ demo

This target generates its own input. You can check the native build without Python or the research datasets.

```powershell
cmake --preset vs2026
cmake --build --preset vs2026-release --target school_timetable_demo --parallel 1
.\build\vs2026\Release\school_timetable_demo.exe --seed 42 --time-limit 1
```

[Release and Debug instructions](cpp/README.md) · [VNS options and logging](config/README.md)
