# Сборка и отладка C++

[English](README.md) · **Русская версия** · [Главная страница](../README.ru.md) · [Параметры VNS](../config/README.ru.md)

Чтобы запустить VNS на данных из TXT и JSON, [установите пакет Python](../README.ru.md#установка).

Демонстрация включает библиотеку C++17 `school_timetable_core`, программу `school_timetable_demo` и генератор из [demo/](../demo/). Python не требуется. В Windows установите MSVC x64 и Windows SDK через Visual Studio или Build Tools.

| [Пресет](../CMakePresets.json) | Visual Studio | Минимальная версия CMake |
| --- | --- | --- |
| `vs2019` | 2019 | 3.20 |
| `vs2022` | 2022 | 3.21 |
| `vs2026` | 2026 | 4.2 |

Пример ниже рассчитан на Visual Studio 2022. Для другой версии замените `vs2022` во всех командах на подходящий пресет. Для автоматического выбора генератора выполните `cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release`, затем `cmake --build build/native --config Release`. Генераторы с одной конфигурацией обычно сохраняют программу в `build/native`, Visual Studio — в `build/native/Release`.

## Запуск Release

Выполните команды в PowerShell из корня проекта.

```powershell
cmake --preset vs2022
cmake --build --preset vs2022-release --target school_timetable_demo --parallel 1
.\build\vs2022\Release\school_timetable_demo.exe --seed 42 --time-limit 1
```

Демонстрационная программа генерирует задачу по заданному seed. Независимый валидатор проверяет начальное и итоговое расписания. Признак успешного запуска — `final: status=ok`. При `--time-limit 0` программа останавливается после GFP.

## Отладка в Visual Studio

Для пошаговой отладки соберите конфигурацию Debug.

```powershell
cmake --preset vs2022
cmake --build --preset vs2022-debug --target school_timetable_demo --parallel 1
.\build\vs2022\Debug\school_timetable_demo.exe --seed 42 --time-limit 1
```

В Visual Studio откройте `build/vs2022/school_timetable.sln` (для Visual Studio 2026 — `build/vs2026/school_timetable.slnx`).
Выберите `Debug`, `x64` и запускаемый проект `school_timetable_demo`.
Установите точку останова в [`main.cpp`](../main.cpp) и нажмите F5.

## Точки входа

- `ProblemInstance::initialize_time_pairs()` готовит список пар занятий и
  соответствующих им учеников. Повторите вызов после изменения входных данных.
  Экземпляр задачи должен существовать дольше всех связанных с ним решений.
- `formation_of_groups` достраивает копию расписания. `RebuildScope` задаёт,
  какие пары, преподаватели и курсы доступны новым группам.
- `management` решает задачу о потоке минимальной стоимости с учётом минимальной численности групп. Для детальной диагностики передайте `ManagementTrace*`.
- `ntr` и `ncr` перестраивают группы преподавателя или курса за один день.
  `ntcr` охватывает пару преподаватель–курс за неделю. `ntd` переносит
  выходной и заново формирует группы преподавателя на остальных днях.
- `vnd` принимает лучшее улучшение за проход. `vns` возвращает лучшее
  найденное расписание. Для журнала выбора групп в SHAKE используйте
  `search_detail::vns_with_rdg_trace`.
- `validate_solution` проверяет размеры групп, доступность учеников,
  дни занятий, занятость комнат, перерывы, размах дня и выходные преподавателей.

Публичные интерфейсы собраны в [`school_timetable/core.hpp`](school_timetable/core.hpp).
Для Python расширение `_core` собирается при установке пакета.
