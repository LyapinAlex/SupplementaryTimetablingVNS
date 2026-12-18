# Расписание школы дополнительного образования с помощью VNS

[English](README.md) · **Русская версия** · [Генерация заявок](#генерация-заявок) · [Визуализация расписания](#визуализация-расписания) · [Параметры VNS](config/README.ru.md) · [Сборка и отладка C++](cpp/README.ru.md)

По заявкам учеников и доступному им времени решатель формирует группы. У каждой группы два занятия в несоседние дни с одним преподавателем. Каждый ученик может войти только в одну группу. Цель — **максимизировать число принятых учеников за вычетом штрафов за открытие групп**.

## Как работает алгоритм

Решатель реализует метод из статьи *A VNS for supplementary school timetabling*.

1. **Построение расписания (GFP).** Жадный алгоритм выбирает курс с наибольшим ожидаемым приростом цели и допустимую пару занятий. Если желающих больше, чем мест в группе, приоритет получают ученики, которым подходит меньше пар занятий.
2. **Локальное улучшение (VND).** Перед каждым проходом Management перераспределяет учеников с помощью потока минимальной стоимости. VND перестраивает группы преподавателя за день (NTR), группы курса за день (NCR) и группы пары «преподаватель — курс» за неделю (NTCR). Затем пробует перенести выходной преподавателя (NTD). После улучшения поиск возвращается к NTR.
3. **Поиск с переменной окрестностью (VNS).** SHAKE удаляет часть групп, а VND восстанавливает и улучшает расписание. VNS меняет долю удаляемых групп, возвращается на первый уровень при строгом росте цели и сохраняет лучшее расписание. При равной цели предпочтение получает расписание с большей суммой потенциалов ожидающих учеников.

Ядро C++17 выполняет поиск и проверяет допустимость расписания. Python отвечает за ввод данных, настройки, журналы и экспорт через pybind11. VNS работает без внешнего решателя. Для сравнения доступна [модель CP-SAT](#модель-cp-sat).

## Установка

Для Windows x64 установите CMake 4.2 или новее и Visual Studio 2026 с компонентами **«Разработка классических приложений на C++»**, MSVC x64 и Windows SDK. Генератор для Windows указан в [pyproject.toml](pyproject.toml).

Откройте PowerShell с поддержкой Conda в корне проекта. Создайте окружение с Python 3.14 из [environment.yml](environment.yml) и соберите пакет.

```powershell
cmake --version
conda env create -f environment.yml
conda activate timetabling
python -m pip install -e . --no-build-isolation
python -c "import sys; from school_timetable import _core; print(sys.executable); print(_core.__file__)"
```

Последняя команда выводит путь к интерпретатору Python и собранному расширению `_core`. Если окружение уже существует, замените команду создания на `conda env update -n timetabling -f environment.yml`.

### Повторная активация и сборка

В новом терминале выполните `conda activate timetabling`. Если PowerShell остаётся в `base`, сначала подключите Conda. При другом расположении Miniconda исправьте путь в первой строке.

```powershell
. "$HOME\miniconda3\shell\condabin\conda-hook.ps1"
conda activate timetabling
```

Если проект уже собран в другом окружении Conda, активируйте его по имени. Проверьте, откуда Python загружает пакет.

```powershell
python -c "import school_timetable as st; print(st.__file__)"
```

Если путь ведёт в старую папку или импорт не работает после переноса проекта, повторите установку из нового корня репозитория. Повторите этот шаг и после изменений в C++ или привязках. Сначала закройте процессы, использующие `_core`. Если зависимости установлены, сборка работает без сети.

```powershell
python -m pip install -e . --no-build-isolation --no-index --no-deps
```

Правки Python и JSON действуют со следующего запуска. При ошибке импорта `_core` проверьте, что терминал и редактор используют один и тот же интерпретатор.

## Проверка установки

Если у вас есть `examples/medium/dim.json`, можно [сгенерировать задачу](#генерация-заявок) и запустить VNS. Чтобы проверить установку на примере с четырьмя учениками, создайте каталог `examples/toy/` и сохраните в нём два файла.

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

Все четыре ученика выбрали один курс. Первым трём подходят дни 0 и 2. Четвёртый может прийти только в день 0.

```powershell
python main.py examples/toy/toy.txt --time-limit 1 --seed 42 --no-diagnostics --output-dir results/toy
```

Решатель запишет расписание в `results/toy/solution.json`. Три ученика могут составить одну группу. После вычета штрафа 0,5 значение цели равно **2,5**.

### Формат входных данных

TXT содержит две строки нулей и единиц с разделителями-пробелами. В обеих строках данные расположены по порядку учеников.

| Строка | Порядок значений | Смысл |
| --- | --- | --- |
| 1 | Ученик × курс | Для каждого ученика выбран ровно один курс. |
| 2 | Ученик × день × час | Единица разрешает начало занятия в указанном часу. |

В этом формате `slots_per_day` задаёт число часовых столбцов. При `times_in_hour = 4` каждый час делится на четыре интервала по 15 минут. В этих интервалах измеряются длительность занятия, перерыв преподавателя и максимальный размах рабочего дня. В примере `courses: [4]` задаёт один курс с занятиями по часу.

Загрузчик ищет JSON с тем же именем, что у TXT, затем файл `dim.json` в той же папке. Для явного выбора файла параметров задачи используйте `--config`.

## Генерация заявок

[Генератор на Python](school_timetable/generators/orders.py) записывает две строки нулей и единиц в описанном выше формате. Выполните команды из корня проекта, чтобы создать новую задачу и решить её с помощью VNS.

```powershell
python main.py generate --size medium --seed 42
python main.py examples/medium/orders_4_10.txt --time-limit 5 --no-diagnostics --output-dir results/generated/medium
```

| Размер | Учеников | Курсов |
| --- | ---: | ---: |
| `small` | 150 | 3 |
| `medium` (по умолчанию) | 300 | 8 |
| `large` | 500 | 13 |

У каждого ученика один курс и от трёх до шести доступных дней в неделю. Во все выбранные дни действует одно и то же окно длительностью от двух до четырёх часов в пределах 11-часового учебного дня. Генератор воспроизводит действующие правила исходного `Source.cpp`, включая порядок перемешивания дней в Visual C++. Достаточно стандартной библиотеки Python.

По умолчанию файл создаётся в `examples/<size>/orders_4_10.txt`. Существующие файлы не перезаписываются. Для следующей задачи укажите новое имя, например `--output examples/medium/requests_2.txt`. Сохраняйте TXT рядом с соответствующим `dim.json`, из которого решатель читает ограничения и штрафы. Генератор эти параметры не меняет.

Без `--seed` команда выбирает и выводит случайное значение. Передайте его при следующем запуске для получения идентичного TXT. У поиска VNS свой seed.

```python
from school_timetable import generate_orders, load_problem

path = generate_orders("examples/small/requests.txt", size="small", seed=42)
problem = load_problem(path)
```

## Визуализация расписания

При запуске VNS из командной строки рядом с `solution.json` сохраняется `schedule.png`. Флаг `--no-schedule` отключает создание картинки, а `--no-schedule-legend` скрывает статистику. Matplotlib входит в окружение Conda. Если в вашем окружении библиотека отсутствует, выполните `python -m pip install "matplotlib>=3.8"`.

Команда `plot` строит расписание по готовому решению без повторного запуска VNS. Первая команда заново создаёт PNG. Вторая сохраняет отдельный SVG для преподавателя с номером 0.

```powershell
python main.py plot results/runs/small/test_1/start/solution.json
python main.py plot results/runs/small/test_1/start/solution.json --teacher-id 0 --output results/teacher_0.svg
```

В каждом блоке две строки. Например, **G3 · C2** означает группу № 3 на курсе № 2, а **T0 · N6** — преподавателя № 0 и шесть учеников. На каждом курсе нумерация групп начинается с 1 (`penalty_slot + 1`). Номера курса и преподавателя совпадают с JSON. Оба занятия группы подписаны одинаково. Цвет обозначает преподавателя.

Статистика относится ко всему решению. Чтобы скрыть легенду, добавьте `--no-legend`. Число столбцов аудиторий берётся из поля `room_count`. Если этого поля нет, укажите, например, `--room-count 2` для двух аудиторий или оставьте автоматическое размещение одновременных занятий.

В Python функция [`plot_schedule`](school_timetable/visualization/__init__.py) принимает путь к JSON, начальное расписание или результат VNS и возвращает объект Figure из Matplotlib.

```python
from school_timetable.visualization import plot_schedule

figure = plot_schedule("results/runs/small/test_1/start/solution.json",
                       output_path="results/schedule.png")
```

## Продолжение из сохранённого расписания

```powershell
python main.py examples/toy/toy.txt --resume results/toy/solution.json --time-limit 2 --seed 43 --no-diagnostics --output-dir results/toy-next
```

Решатель проверяет группы, учеников, штрафы и значение цели. При наличии хеша он сверяет его с исходными TXT и JSON. Загруженное расписание заменяет начальное построение групп. Отсчёт времени, генератор случайных чисел и обход окрестностей начинаются заново. Для сохранения первого решения выберите другую выходную папку.

## Настройка запуска

[Старт с GFP](config/vns.json) · [Продолжение из JSON](config/vns.resume.json) · [Все параметры](config/README.ru.md) · [JSON Schema](config/vns.schema.json)

Готовые конфигурации ссылаются на локальные исследовательские данные. Для запуска на примере выше укажите входные и выходные пути в командной строке.

```powershell
python main.py examples/toy/toy.txt --vns-config config/vns.json --output-dir results/toy-config
python main.py examples/toy/toy.txt --vns-config config/vns.resume.json --resume results/toy/solution.json --output-dir results/toy-resumed
```

Пути в конфигурации отсчитываются от её папки, а пути из командной строки — от текущей рабочей папки. Аргументы командной строки имеют приоритет над JSON. Для записи подробных показателей и журналов VND без вывода сводок в консоль добавьте `--diagnostics --profile --quiet`.

## Параметры поиска из статьи

В разделе 7 статьи *A VNS for supplementary school timetabling* рассмотрены 30 задач, по десять каждого размера (`small`, `medium`, `large`). В пятиминутной и часовой сериях VNS начинает с GFP. Доли удаления групп составляют 5%, 7,5%, 12,5% и 20%. Аргумент `--theta-partitions` задаёт число делений *q*.

| Раздел | Время поиска VNS | *q* | Запусков на задачу |
| --- | ---: | ---: | ---: |
| 7.3 | 300 с | 5 | 20 |
| 7.4 | 3600 с | 3 | 2 |

Каждая команда запускает один поиск для локальной задачи `small/test_1`. Лимит времени и число делений из команды заменяют значения из JSON.

```powershell
python main.py --vns-config config/vns.json --time-limit 300 --theta-partitions 5 --output-dir results/runs/small/test_1/300s
python main.py --vns-config config/vns.json --time-limit 3600 --theta-partitions 3 --output-dir results/runs/small/test_1/3600s
```

Начальный VND входит в лимит. Решатель завершает начатый шаг, поэтому фактическое время работы может превысить заданное.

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

Функция `run_vns("config/vns.json")` из `school_timetable` запускает поиск по конфигурации и автоматически сохраняет результат. Функции `solve_initial`, `solve_vnd` и `solve` принимают задачу в памяти.

## Модель CP-SAT

[Полная математическая модель](school_timetable/milp.py) использует OR-Tools CP-SAT. Установите дополнительную зависимость в активном окружении. Для команд ниже нужны локальные файлы `examples/small/test_1.txt` и `dim.json` из той же папки.

```powershell
python -m pip install "ortools>=9.12,<10"
python main.py cp-sat --size small --test-number 1 --time-limit 3600
python main.py cp-sat --size small --test-number 1 --time-limit 3600 --warm-start
```

В разделах 7.2 и 7.3 статьи указаны 24 потока и seed 42. Команда задаёт seed 42 и использует доступное число процессоров. Флаг `--warm-start` передаёт расписание GFP как подсказку. Лимит относится к поиску после построения модели. В `results/CP_SAT/` сохраняются результат в JSON, журнал решателя и история улучшений в `.progress.jsonl`. Для повторного запуска укажите новый путь к JSON через `--output`. При `solution: null` расписание отсутствует.

Для [примера проверки установки](#проверка-установки) или другого TXT вызовите ту же модель из Python.

```python
from pathlib import Path
from school_timetable import MilpOptions, load_problem, solve_cp_sat

problem = load_problem(Path("examples/toy/toy.txt"))
result = solve_cp_sat(problem, MilpOptions(time_limit_seconds=60))
print(result.status, result.objective, result.best_bound)
```

## Демонстрация на C++

Демонстрационная программа сама генерирует входные данные. Для проверки сборки не нужны Python и исследовательские наборы задач.

```powershell
cmake --preset vs2026
cmake --build --preset vs2026-release --target school_timetable_demo --parallel 1
.\build\vs2026\Release\school_timetable_demo.exe --seed 42 --time-limit 1
```

[Сборки Release и Debug](cpp/README.ru.md) · [Параметры VNS и журналы](config/README.ru.md)
