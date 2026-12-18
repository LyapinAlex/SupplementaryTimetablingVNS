# Расписание школы дополнительного образования с помощью VNS

[English](README.md) · **Русская версия** · [Установка](#установка) · [Запуск примера](#проверка-установки) · [Генерация заявок](#генерация-заявок) · [Визуализация расписания](#визуализация-расписания) · [Параметры VNS](config/README.ru.md) · [Сборка и отладка C++](cpp/README.ru.md)

## Задача и ограничения

Каждый ученик выбирает один курс и указывает, когда может начинать занятия. Школе нужно определить, сколько групп открыть, кого в них зачислить, кто и когда будет вести занятия.

**Цель — максимизировать число зачисленных учеников за вычетом суммы штрафов за открытие групп.** Штраф зависит от курса и номера группы на этом курсе.

- **Ученики.** Каждый может попасть не более чем в одну группу выбранного курса. Время начала обоих занятий должно подходить всем участникам группы.
- **Группы.** Заданы минимальный и максимальный размеры группы. Число групп на каждом курсе ограничено.
- **Занятия.** Группа занимается дважды в неделю у одного преподавателя с промежутком хотя бы в один полный день. Длительность занятия зависит от курса. Каждое занятие должно целиком укладываться в учебный день.
- **Преподаватели.** Занятия одного преподавателя не пересекаются. Между занятиями в один день нужен перерыв заданной минимальной длины. Рабочий день ограничен по длительности и включает все окна между занятиями. У каждого преподавателя есть хотя бы один выходной в неделю.
- **Аудитории.** В любой момент число одновременных занятий не превышает число аудиторий.

## Как работает алгоритм

Решатель реализует метод из статьи *A VNS for supplementary school timetabling*.

1. **Построение расписания (GFP).** Жадный алгоритм выбирает курс с наибольшим ожидаемым приростом цели и допустимую пару занятий. Если желающих больше, чем мест в группе, приоритет получают ученики, которым подходит меньше пар занятий.
2. **Локальное улучшение (VND).** Перед каждым проходом Management перераспределяет учеников с помощью потока минимальной стоимости. VND перестраивает группы преподавателя за день (NTR), группы курса за день (NCR) и группы пары «преподаватель — курс» за неделю (NTCR). Затем пробует перенести выходной преподавателя (NTD). После улучшения поиск возвращается к NTR.
3. **Поиск с переменной окрестностью (VNS).** SHAKE удаляет часть групп, а VND восстанавливает и улучшает расписание. VNS меняет долю удаляемых групп, возвращается на первый уровень при строгом росте цели и сохраняет лучшее расписание. При равной цели предпочтение получает расписание с большей суммой потенциалов ожидающих учеников.

Ядро C++17 выполняет поиск и проверяет допустимость расписания. Python отвечает за ввод данных, настройки, журналы и экспорт через pybind11. VNS работает без внешнего решателя. Для сравнения доступна [модель CP-SAT](#модель-cp-sat).

## Установка

Используйте Python 3.10 или новее с `venv` и pip. Выберите один из двух способов установки и откройте терминал в папке с `main.py`.

- **[Сборка из исходников](#сборка-из-исходников)** подходит для работы с кодом проекта. Выполняйте команды из корня репозитория.
- **[Установка готового пакета](#установка-готового-пакета)** позволяет запустить решатель без компилятора. Распакуйте [ZIP-архив релиза](https://github.com/LyapinAlex/SupplementaryTimetablingVNS/releases/tag/v1.0.0) для вашей системы в отдельную папку и выполняйте команды в ней.

### Создание виртуального окружения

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

Дальнейшие команды выполняйте в активированном окружении. В новом терминале достаточно повторить команду активации.

### Сборка из исходников

Для сборки нужны компилятор C++17 и CMake 3.20 или новее. В Windows установите Build Tools или Visual Studio с компонентами «Разработка классических приложений на C++», MSVC x64 и Windows SDK. Проверьте [версию CMake для вашего генератора](cpp/README.ru.md). В Linux установите GCC или Clang и заголовочные файлы для вашей версии Python.

```bash
python -m pip install -e .
python -c "from school_timetable import _core; print(_core.__file__)"
```

pip загрузит зависимости сборки и скомпилирует расширение C++. Вторая команда выведет путь к модулю `_core`. Теперь можно запустить [пример с четырьмя учениками](#проверка-установки).

### Установка готового пакета

Архивы для Windows x64 и Linux x86_64 поддерживают стандартный CPython 3.10–3.15 на Intel и AMD. Для Linux нужна glibc 2.17 или новее. Выберите `school_timetable-1.0.0-windows-x64.zip` или `school_timetable-1.0.0-linux-x86_64.zip`. В распакованной папке pip выберет подходящее колесо без доступа к сети.

```bash
python -m pip install --no-index --find-links ./wheels school-timetable==1.0.0
python main.py examples/small/test_1.txt --time-limit 1 --no-schedule --quiet
```

Для установки только библиотеки выполните `python -m pip install ./имя_файла.whl`, указав полное имя совместимого колеса. Например, метка `cp312` означает CPython 3.12. Запускайте скрипты вне папки с исходниками, иначе локальный каталог пакета может скрыть установленное расширение. Если Windows сообщает об отсутствии `MSVCP140.dll` или `VCRUNTIME140_1.dll`, установите [Microsoft Visual C++ Redistributable x64](https://learn.microsoft.com/ru-ru/cpp/windows/latest-supported-vc-redist).

## Проверка установки

Выполните из корня репозитория ту же команду, что и для задач `small`, `medium` и `large`. Решатель прочитает заявки из [test_1.txt](examples/toy/test_1.txt) и автоматически подберёт [dim.json](examples/toy/dim.json) из той же папки.

```bash
python main.py examples/toy/test_1.txt --time-limit 1 --no-schedule --quiet --output-dir results/toy
```

При успешном запуске вы увидите `status=ok` и следующую строку с результатом.

```text
GFP=2.5 best=2.5 accepted=3 waiting=1 groups=1
```

Из четырёх учеников только трое могут прийти в оба дня занятий (0 и 2). Они образуют одну группу со штрафом 0,5. Значение цели равно 3 − 0,5 = **2,5**. Расписание сохраняется в `results/toy/solution.json`. Флаг `--no-schedule` позволяет запустить пример без Matplotlib.

### Формат входных данных

TXT содержит две строки нулей и единиц с разделителями-пробелами. В обеих строках данные расположены по порядку учеников.

| Строка | Порядок значений | Смысл |
| --- | --- | --- |
| 1 | Ученик × курс | Для каждого ученика выбран ровно один курс. |
| 2 | Ученик × день × час | Единица разрешает начало занятия в указанном часу. |

В `dim.json` параметр `T` задаёт число часовых столбцов, а `times_in_Hour` — число интервалов в часе. При `times_in_Hour = 4` каждый интервал длится 15 минут. В этих интервалах измеряются длительность занятия, перерыв преподавателя и максимальный размах рабочего дня. В примере `time_of_course: [4]` задаёт один курс с занятиями по часу.

Загрузчик ищет JSON с тем же именем, что у TXT, затем файл `dim.json` в той же папке. Для явного выбора файла параметров задачи используйте `--config`.

## Генерация заявок

[Генератор на Python](school_timetable/generators/orders.py) записывает две строки нулей и единиц в описанном выше формате. Выполните команды из корня проекта, чтобы создать новую задачу и решить её с помощью VNS. Если [Matplotlib](#визуализация-расписания) не установлен, добавляйте `--no-schedule` к командам VNS.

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

Установите Matplotlib в активном окружении командой `python -m pip install "matplotlib>=3.8"`. При запуске VNS рядом с `solution.json` сохраняется `schedule.png`. Флаг `--no-schedule` отключает создание картинки, а `--no-schedule-legend` скрывает статистику.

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
python main.py examples/toy/test_1.txt --resume results/toy/solution.json --time-limit 2 --seed 43 --no-diagnostics --quiet --no-schedule --output-dir results/toy-next
```

Решатель проверяет группы, учеников, штрафы и значение цели. При наличии хеша он сверяет его с исходными TXT и JSON. Загруженное расписание заменяет начальное построение групп. Отсчёт времени, генератор случайных чисел и обход окрестностей начинаются заново. Для сохранения первого решения выберите другую выходную папку.

## Настройка запуска

[Старт с GFP](config/vns.json) · [Продолжение из JSON](config/vns.resume.json) · [Все параметры](config/README.ru.md) · [JSON Schema](config/vns.schema.json)

Готовые конфигурации ссылаются на локальные исследовательские данные. Для запуска на примере выше укажите входные и выходные пути в командной строке.

```powershell
python main.py examples/toy/test_1.txt --vns-config config/vns.json --quiet --no-schedule --output-dir results/toy-config
python main.py examples/toy/test_1.txt --vns-config config/vns.resume.json --resume results/toy/solution.json --quiet --no-schedule --output-dir results/toy-resumed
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

Функция `run_vns("config/vns.json")` из `school_timetable` запускает поиск по конфигурации и автоматически сохраняет результат. Функции `solve_initial`, `solve_vnd` и `solve` принимают задачу в памяти.

## Модель CP-SAT

[Полная математическая модель](school_timetable/milp.py) использует OR-Tools CP-SAT. Установите дополнительную зависимость в активном окружении. Команды ниже сначала решают пример с четырьмя учениками, затем запускают `small/test_1` без подсказки GFP и с ней.

```powershell
python -m pip install "ortools>=9.12,<10"
python main.py cp-sat --size toy --test-number 1 --time-limit 5
python main.py cp-sat --size small --test-number 1 --time-limit 3600
python main.py cp-sat --size small --test-number 1 --time-limit 3600 --warm-start
```

В разделах 7.2 и 7.3 статьи указаны 24 потока и seed 42. Команда задаёт seed 42 и использует доступное число процессоров. Флаг `--warm-start` передаёт расписание GFP как подсказку. Лимит относится к поиску после построения модели. В `results/CP_SAT/` сохраняются результат в JSON, журнал решателя и история улучшений в `.progress.jsonl`. Для повторного запуска укажите новый путь к JSON через `--output`. При `solution: null` расписание отсутствует.

Для [примера проверки установки](#проверка-установки) или другого TXT вызовите ту же модель из Python.

```python
from pathlib import Path
from school_timetable import MilpOptions, load_problem, solve_cp_sat

problem = load_problem(Path("examples/toy/test_1.txt"))
result = solve_cp_sat(problem, MilpOptions(time_limit_seconds=60))
print(result.status, result.objective, result.best_bound)
```

## Демонстрация на C++

Демонстрационная программа сама генерирует входные данные. Для проверки сборки не нужны Python и исследовательские наборы задач. Команды ниже используют генератор по умолчанию в Windows. При сборке через Ninja программа находится в `build/native/school_timetable_demo.exe`.

```powershell
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --target school_timetable_demo --parallel 1
.\build\native\Release\school_timetable_demo.exe --seed 42 --time-limit 1
```

[Сборки Release и Debug](cpp/README.ru.md) · [Параметры VNS и журналы](config/README.ru.md)
