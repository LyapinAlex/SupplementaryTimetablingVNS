# Variable Neighborhood Search for Supplementary School Timetabling

**English** · [Русская версия](README.ru.md) · [Installation](#installation) · [Run the example](#check-the-installation) · [Generate data](#generate-student-requests) · [Plot a timetable](#plot-a-timetable) · [VNS configuration](config/README.md) · [C++ build and debugging](cpp/README.md)

## Problem and constraints

Each student requests one course and lists the times they can start a lesson. The school must decide how many groups to open, which students to admit, who will teach each group and when the lessons will take place.

**The goal is to maximize the number of students admitted minus the total penalties for opening groups.** Each penalty depends on the course and the group number within that course.

- **Students.** Each student may join at most one group on their requested course. Both lesson start times must suit every student in the group.
- **Groups.** Each group must meet the minimum and maximum size limits. Each course has a cap on the number of groups.
- **Lessons.** Each group meets twice a week with the same teacher, with at least one full day between lessons. The course sets the lesson duration. Each lesson must fit within the school day.
- **Teachers.** A teacher’s lessons cannot overlap and must allow the required break. The daily limit covers the time from the first lesson’s start to the last lesson’s end, including gaps. Each teacher must have at least one day off per week.
- **Rooms.** The number of simultaneous lessons cannot exceed the number of rooms.

## How the algorithm works

The solver implements the method from *A VNS for supplementary school timetabling*.

1. **Greedy group formation (GFP).** Choose the course with the largest estimated gain and a feasible pair of lesson times. If more students are available than the group can hold, give priority to those with fewer feasible pairs.
2. **Improve it locally (VND).** Before each pass, Management reassigns students by minimum-cost flow. Variable Neighborhood Descent rebuilds groups for a teacher on a given day (NTR), a course on a given day (NCR), and a teacher–course pair across the week (NTCR). Finally, it tries changing a teacher’s day off (NTD). An improvement restarts the search at NTR.
3. **Explore other timetables (VNS).** SHAKE removes a fraction of the groups. VND rebuilds and improves the timetable. Variable Neighborhood Search varies the removal fraction, returns to the first level after a strict score improvement and keeps the best timetable found. When scores tie, it prefers the timetable with higher total potential for waiting students.

The C++17 core runs the search and checks feasibility. Python handles input, configuration, logs and export through pybind11. VNS needs no external solver. [CP-SAT](#optional-cp-sat-model) is available for comparison.

## Installation

Use Python 3.10 or newer with `venv` and pip. Choose one installation method and open a terminal in the folder containing `main.py`.

- **[Build from source](#build-from-source)** to work with a clone of this repository. Start in the repository root.
- **[Install a prebuilt wheel](#install-a-prebuilt-wheel)** to run the solver without a compiler. Extract the [release ZIP](https://github.com/LyapinAlex/SupplementaryTimetablingVNS/releases/tag/v1.0.0) for your system into a separate directory and start there.

### Create a virtual environment

**Windows (PowerShell)**

```powershell
python -m venv .venv
.\.venv\Scripts\Activate.ps1
```

**Linux (Bash)**

```bash
python3 -m venv .venv
source .venv/bin/activate
```

Run the remaining commands in the activated environment. In a new terminal, repeat only the activation command.

### Build from source

You need a C++17 compiler and CMake 3.20 or newer. On Windows, install Build Tools or Visual Studio with **Desktop development with C++**, MSVC x64 and a Windows SDK. Check the [CMake version for your generator](cpp/README.md). On Linux, install GCC or Clang and the development headers for your Python version.

```bash
python -m pip install -e .
python -c "from school_timetable import _core; print(_core.__file__)"
```

pip downloads the build dependencies and compiles the C++ extension. The second command prints the path to `_core`. Continue with the [four-student example](#check-the-installation).

### Install a prebuilt wheel

The Windows x64 and Linux x86_64 bundles support standard CPython 3.10–3.15 on Intel and AMD. Linux requires glibc 2.17 or newer. Choose `school_timetable-1.0.0-windows-x64.zip` or `school_timetable-1.0.0-linux-x86_64.zip`. In the extracted folder, pip selects the matching wheel offline.

```bash
python -m pip install --no-index --find-links ./wheels school-timetable==1.0.0
python main.py examples/small/test_1.txt --time-limit 1 --no-schedule --quiet
```

For the library alone, install a compatible wheel with `python -m pip install ./filename.whl`, using its full name. For example, `cp312` means CPython 3.12. Run scripts outside the source checkout so the local package directory does not hide the installed extension. If Windows reports missing `MSVCP140.dll` or `VCRUNTIME140_1.dll`, install the [Microsoft Visual C++ Redistributable for x64](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist).

## Check the installation

Run the four-student example from the repository root with the same command you use for `small`, `medium` and `large`. The solver reads [test_1.txt](examples/toy/test_1.txt) and automatically loads [dim.json](examples/toy/dim.json) from the same directory.

```bash
python main.py examples/toy/test_1.txt --time-limit 1 --no-schedule --quiet --output-dir results/toy
```

A successful run prints `status=ok` and the following summary.

```text
GFP=2.5 best=2.5 accepted=3 waiting=1 groups=1
```

Only three of the four students can attend both lessons on days 0 and 2. They form one group with a penalty of 0.5, giving an objective of 3 − 0.5 = **2.5**. The solver saves the timetable to `results/toy/solution.json`. The `--no-schedule` flag lets you run the example without Matplotlib.

### Input format

The TXT file contains two rows of space-separated binary values. Both rows list data in student order.

| Row | Layout | Meaning |
| --- | --- | --- |
| 1 | Student × course | Exactly one course must be selected per student. |
| 2 | Student × day × hour | A 1 allows lesson starts during the indicated hour. |

In `dim.json`, `T` counts hourly columns and `times_in_Hour` sets the number of start slots per hour. With `times_in_Hour = 4`, each slot lasts 15 minutes. Lesson lengths, teacher breaks and maximum daily spans use these slots. The example's `time_of_course: [4]` defines one course with one-hour lessons.

The loader reads the JSON file with the same stem as the TXT file and falls back to the dataset's `dim.json`. Use `--config` to specify a different instance JSON.

## Generate student requests

The [Python generator](school_timetable/generators/orders.py) writes the two binary rows described above. Run these commands from the repository root to generate a new instance and solve it with VNS. If you have not installed [Matplotlib](#plot-a-timetable), add `--no-schedule` to VNS commands.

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

Install Matplotlib in the active virtual environment with `python -m pip install "matplotlib>=3.8"`. The VNS command saves `schedule.png` beside `solution.json`. Add `--no-schedule` to skip the image or `--no-schedule-legend` to hide the statistics.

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
python main.py examples/toy/test_1.txt --resume results/toy/solution.json --time-limit 2 --seed 43 --no-diagnostics --quiet --no-schedule --output-dir results/toy-next
```

The solver checks the saved groups, students, penalties and objective against the input. When available, it also compares the stored hash of the TXT and dimensions JSON. It skips initial group construction and starts a fresh search from the saved timetable. The time budget, random generator and neighborhood sequence restart. Use a separate output directory to keep the previous solution.

## Configure a run

[Start from GFP](config/vns.json) · [Resume from JSON](config/vns.resume.json) · [All options](config/README.md) · [JSON Schema](config/vns.schema.json)

The supplied configurations use local research data. To use the example above, override the input and output paths on the command line.

```powershell
python main.py examples/toy/test_1.txt --vns-config config/vns.json --quiet --no-schedule --output-dir results/toy-config
python main.py examples/toy/test_1.txt --vns-config config/vns.resume.json --resume results/toy/solution.json --quiet --no-schedule --output-dir results/toy-resumed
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

instance = Path("examples/toy/test_1.txt")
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

The [reference model](school_timetable/milp.py) uses OR-Tools CP-SAT. Install the optional dependency in the active environment. The commands below first solve the four-student example, then run `small/test_1` with and without a GFP hint.

```powershell
python -m pip install "ortools>=9.12,<10"
python main.py cp-sat --size toy --test-number 1 --time-limit 5
python main.py cp-sat --size small --test-number 1 --time-limit 3600
python main.py cp-sat --size small --test-number 1 --time-limit 3600 --warm-start
```

Sections 7.2 and 7.3 use 24 threads and seed 42. The command line uses seed 42 and the available CPU count. `--warm-start` supplies the GFP timetable as a hint. The time limit covers search after model construction. Each run writes a result JSON, a solver log and a `.progress.jsonl` history under `results/CP_SAT/`. Use `--output` to choose a new JSON path for repeated runs. A result with `solution: null` contains no timetable.

For the [installation example](#check-the-installation) or another TXT file, call the same model from Python.

```python
from pathlib import Path
from school_timetable import MilpOptions, load_problem, solve_cp_sat

problem = load_problem(Path("examples/toy/test_1.txt"))
result = solve_cp_sat(problem, MilpOptions(time_limit_seconds=60))
print(result.status, result.objective, result.best_bound)
```

## Standalone C++ demo

This target generates its own input. You can check the native build without Python or the research datasets. These commands use the default generator on Windows. For Ninja the executable is `build/native/school_timetable_demo.exe`.

```powershell
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --target school_timetable_demo --parallel 1
.\build\native\Release\school_timetable_demo.exe --seed 42 --time-limit 1
```

[Release and Debug instructions](cpp/README.md) · [VNS options and logging](config/README.md)
