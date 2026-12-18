# School Timetable 1.0.0 · Windows x64

**English.** Extract the archive into a new folder. Open PowerShell in the folder containing `main.py`. Use standard 64-bit CPython 3.10–3.15 on Intel or AMD. The commands below install the matching wheel offline and solve a sample instance. The result is saved in `results/demo/solution.json`.

**По-русски.** Распакуйте архив в новую папку. Откройте PowerShell рядом с `main.py`. Нужен стандартный 64-разрядный CPython 3.10–3.15 для Intel или AMD. Команды ниже установят подходящую библиотеку без сети и решат пример. Результат появится в `results/demo/solution.json`.

```powershell
python -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install --no-index --find-links ./wheels school-timetable==1.0.0
python -c "from school_timetable import _core; print(_core.__file__)"
python main.py examples/small/test_1.txt --time-limit 1 --no-schedule --quiet --output-dir results/demo
```

## Python API

```python
from school_timetable import SolverOptions, solve_file

result = solve_file("examples/small/test_1.txt", SolverOptions(time_limit_seconds=1, print_vnd_summary=False))
print(result.status, result.final_objective)
```

## Optional features / Дополнительные возможности

Install Matplotlib for plots or OR-Tools for CP-SAT. These downloads need Internet access and a compatible Python version.

Для графиков установите Matplotlib, для CP-SAT — OR-Tools. Для загрузки этих пакетов нужен интернет и совместимая версия Python.

```powershell
python -m pip install "matplotlib>=3.8"
python main.py plot results/demo/solution.json
python -m pip install "ortools>=9.12,<10"
```

Missing `MSVCP140.dll` or `VCRUNTIME140_1.dll`? Если Windows не находит эти DLL, установите [Microsoft Visual C++ Redistributable x64](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist).

[Project and documentation / Проект и документация](https://github.com/LyapinAlex/SupplementaryTimetablingVNS)
