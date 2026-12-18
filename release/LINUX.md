# School Timetable 1.0.0 · Linux x86_64

**English.** Extract the archive to a new directory and open a terminal next to `main.py`. Use standard 64-bit CPython 3.10–3.15 with `venv` and pip on x86_64 Linux with glibc 2.17 or newer. This bundle targets Intel and AMD processors. Alpine Linux with musl, ARM64 and free-threaded Python require separate wheels.

**По-русски.** Распакуйте архив в новую папку и откройте терминал рядом с `main.py`. Нужен стандартный 64-разрядный CPython 3.10–3.15 с `venv` и pip на Linux x86_64 с glibc 2.17 или новее. Архив подходит для Intel и AMD. Для Alpine Linux с musl, ARM64 и свободнопоточного Python нужны отдельные колёса.

## Offline installation and sample run / Установка без сети и запуск примера

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install --no-index --find-links ./wheels school-timetable==1.0.0
python -c "from school_timetable import _core; print(_core.__file__)"
python main.py examples/small/test_1.txt --time-limit 1 --no-schedule --quiet --output-dir results/demo
```

A successful run prints `status=ok` and saves the solution to `results/demo/solution.json`. In a new terminal, activate the environment again with `. .venv/bin/activate`.

При успешном запуске вы увидите `status=ok`. Решение сохранится в `results/demo/solution.json`. В новом терминале снова активируйте окружение командой `. .venv/bin/activate`.

## Python API

```python
from school_timetable import SolverOptions, solve_file

result = solve_file("examples/small/test_1.txt", SolverOptions(time_limit_seconds=1, print_vnd_summary=False))
print(result.status, result.final_objective)
```

## Optional features / Дополнительные возможности

Install Matplotlib for plots or OR-Tools for CP-SAT. These downloads need Internet access and compatible package versions.

Для графиков установите Matplotlib, для CP-SAT — OR-Tools. Для загрузки этих пакетов нужен интернет и совместимые версии зависимостей.

```bash
python -m pip install "matplotlib>=3.8"
python main.py plot results/demo/solution.json
python -m pip install "ortools>=9.12,<10"
```

[Project and documentation / Проект и документация](https://github.com/LyapinAlex/SupplementaryTimetablingVNS)
