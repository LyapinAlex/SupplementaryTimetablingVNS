# Параметры VNS для одной задачи

[English](README.md) · **Русская версия** · [Главная страница](../README.ru.md) · [Сборка C++](../cpp/README.ru.md)

Перед первым запуском выполните [сборку и активацию Conda](../README.ru.md#установка).
В новом окне PowerShell подключите Conda и активируйте окружение.
Все команды запуска выполняйте из корня проекта.

```powershell
. "$HOME\miniconda3\shell\condabin\conda-hook.ps1"
conda activate timetabling
```

Если вы выбрали другое имя окружения, подставьте его вместо `timetabling`.

Один вызов обрабатывает один TXT. Для нового запуска измените копию
[vns.json](vns.json) или передайте параметры в командной строке.
Для команд ниже нужны `examples/small/test_1.txt` и `examples/small/dim.json`.
Если этих файлов нет, используйте [пример для проверки установки](../README.ru.md#проверка-установки).

## Параметры из статьи

Для одного запуска с GFP на `small/test_1` выберите команду по лимиту поиска.
Обе команды используют доли удаления и границы θ из [vns.json](vns.json).

```powershell
# Раздел 7.3
python main.py --vns-config config/vns.json --time-limit 300 --theta-partitions 5 --output-dir results/runs/small/test_1/300s

# Раздел 7.4
python main.py --vns-config config/vns.json --time-limit 3600 --theta-partitions 3 --output-dir results/runs/small/test_1/3600s
```

[Параметры серий из статьи](../README.ru.md#параметры-поиска-из-статьи)

## Запуск с нуля

```powershell
python main.py --vns-config config/vns.json
```

Для быстрой проверки интерфейса в JSON заданы `examples/small/test_1.txt`,
старт с GFP, лимит 5 секунд и seed 42. Результат записывается в
`results/runs/small/test_1/start/solution.json`. Ту же задачу можно запустить без файла настроек.

```powershell
python main.py examples/small/test_1.txt --time-limit 5 --seed 42 --no-diagnostics --output-dir results/runs/small/test_1/start
```

## Из сохранённого расписания

Чтобы продолжить поиск из файла, созданного при проверке запуска с нуля, передайте его через `--resume`. Новое решение попадёт в `results/runs/small/test_1/resume/solution.json`.

```powershell
python main.py --vns-config config/vns.resume.json --resume results/runs/small/test_1/start/solution.json
```

Без `--resume` конфигурация [vns.resume.json](vns.resume.json) читает `results/VNS_record/small/test_1/solution.json`. Если расписание находится в архиве `VNS_record.rar`, распакуйте его так, чтобы файл оказался по этому пути, или укажите другой JSON в `initial_solution`.

Подходят файлы из `GFP`, `VNS_aver`, `VNS_record`, а также результаты
`save_solve_result` и `save_initial_solution`. Загрузчик читает объект
`solution`, `reference_solution` или расписание с `groups` в корне JSON.
Укажите исходный TXT и параметры задачи. В них хранятся
доступность всех учеников и ограничения ресурсов.

Решатель восстанавливает группы, состав учеников,
преподавателей, время занятий, штрафы и список ожидания. Проверяет
допустимость и пересчитывает цель. При наличии `instance_hash` проверяется
также SHA-256 исходных байтов TXT и JSON параметров задачи в этом порядке.
Даже смена кодировки или конца строк может изменить хеш.

VNS получает новый лимит и новый генератор
с указанным seed. Первый VND работает с загруженным расписанием. Состояние
генератора, текущий уровень SHAKE и номер итерации из старого запуска не
восстанавливаются. Новый запуск может вернуть то же значение цели.

Чтобы проверить входной файл без поиска, задайте `--time-limit 0`.
При продолжении строка `resume=...` показывает цель загруженного решения.
Без `--resume` и при пустом `initial_solution` нулевой лимит оставит результат GFP.

```powershell
python main.py --vns-config config/vns.resume.json --resume results/runs/small/test_1/start/solution.json --time-limit 0 --output-dir results/runs/small/test_1/check
```

## Файлы и параметры

Пути в JSON отсчитываются от папки самого конфига. Пути из командной строки
отсчитываются от текущей рабочей папки. Явно переданные аргументы заменяют
соответствующие поля JSON. Остальные настройки сохраняются.

| Поле JSON | Аргумент | Назначение |
|---|---|---|
| `input` | Первый аргумент | Обязательный TXT с двумя строками нулей и единиц. Первая задаёт курсы, вторая — часы доступности. |
| `output_dir` | `--output-dir` | Обязательная папка для нового `solution.json` и журналов. Флаг `--output` задаёт полный путь к результату и имеет приоритет. |
| `instance_config` | `--config` | Необязательный JSON размеров задачи. По умолчанию для `test_1.txt` ищется `test_1.json`, затем `dim.json` в той же папке. |
| `initial_solution` | `--resume` или `--initial-solution` | Путь к расписанию. Отсутствие поля, `null` или флаг `--from-scratch` выбирают GFP. |
| `options` | См. ниже | Необязательный объект параметров VNS. |

Таблица показывает значения `SolverOptions`, когда поле отсутствует в
JSON. Оба готовых примера явно задают короткий запуск без детальных журналов.
При вызове `main.py` без `--vns-config` по умолчанию заданы лимит 1 секунда,
seed 42 и включённый профиль.

| Поле в `options` | По умолчанию | Аргумент и смысл |
|---|---|---|
| `time_limit_seconds` | `300` | `--time-limit`. Неотрицательный бюджет поиска в секундах. |
| `random_seed` | `0` | `--seed`. Целое от 0 до 18446744073709551615. |
| `shake_removal_rates` | `[0.05, 0.075, 0.125, 0.2]` | `--shake-removal-rates 0.05 0.075 0.125 0.2`. Непустой список долей удаления в интервале (0, 1]. |
| `theta_min` | `0` | `--theta-min`. Нижняя граница θ. |
| `theta_max` | `1` | `--theta-max`. Начало обхода на каждом уровне. Требуется 0 ≤ θ_min ≤ θ_max ≤ 1. |
| `theta_partitions` | `3` | `--theta-partitions`. Неотрицательное целое число промежуточных точек. |
| `collect_diagnostics` | `true` | `--diagnostics` или `--no-diagnostics`. Флаг `--no-diagnostics` отключает контрольные точки, подробный профиль и вывод VND. |
| `collect_trace` | `false` | `--profile` или `--no-profile`. Профиль итераций и отчёты VND при включённой диагностике. |
| `print_vnd_summary` | `true` | `--quiet` отключает вывод сводок VND в консоль. |

Лимит включает первый VND. Чтение данных и построение GFP выполняются до
запуска таймера. Начатый шаг завершается полностью, поэтому
`runtime_seconds` иногда превышает лимит. При одинаковом seed количество
завершённых итераций зависит от скорости машины.

## Результат и диагностика

В `solution.json` сохранены группы, ожидающие ученики, начальная цель
`initial_objective`, рекорд `best_objective`, итоговая цель `final_objective`,
seed и время. Для продолжения передайте этот файл через `--resume`.
Выходной путь не должен совпадать с входным расписанием. При повторном
запуске с той же выходной папкой предыдущий выходной файл заменяется.
Для разных запусков выбирайте отдельные папки.

При запуске VNS из командной строки рядом с `solution.json` сохраняется
[`schedule.png`](../README.ru.md#визуализация-расписания) даже при отключённой
диагностике. Флаг `--no-schedule` отключает создание картинки,
а `--no-schedule-legend` скрывает статистику.

Чтобы посмотреть ход поиска, включите контрольные точки и профиль.

```powershell
python main.py --vns-config config/vns.json --time-limit 1 --diagnostics --profile --quiet --output-dir results/runs/small/test_1/debug
```

При этом появятся `solution.search_metrics.csv`, `solution.solution_vectors.jsonl`
и папка `vnd_analysis`. Подробные журналы увеличивают размер результатов.
Для длительных запусков достаточно настроек в примерах.
В локальной папке `docs/` файлы `vnd_logging.md` и `vnd_log_analytics.md` описывают журналы и их разбор.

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

`run_vns` принимает также путь к JSON и сохраняет результат автоматически.
Для работы без записи на диск используйте `solve_file` с параметром
`initial_solution` или `solve` с объектом из `load_initial_solution`.

## Проверка конфигурации

Файл [vns.schema.json](vns.schema.json) подключён в обоих примерах через
`$schema`. В PowerShell 7 с поддержкой JSON Schema 2020-12 проверьте оба файла следующими командами.

```powershell
Test-Json -LiteralPath config/vns.json -SchemaFile config/vns.schema.json
Test-Json -LiteralPath config/vns.resume.json -SchemaFile config/vns.schema.json
```

Загрузчик Python отдельно проверяет типы, имена полей, повторяющиеся ключи
и порядок границ θ. Ошибка `instance_hash mismatch` означает, что для
расписания выбран другой TXT или изменились параметры задачи. Проверьте
размерность, номер примера и файл параметров.
