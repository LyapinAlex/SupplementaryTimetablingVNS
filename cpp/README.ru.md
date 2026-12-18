# Сборка и отладка C++

[English](README.md) · **Русская версия** · [Главная страница](../README.ru.md) · [Параметры VNS](../config/README.ru.md)

Для запуска VNS на данных из TXT и JSON используйте
[установку Python-пакета и активацию Conda](../README.ru.md#установка).

При использовании [пресета `vs2026`](../CMakePresets.json) CMake собирает библиотеку `school_timetable_core` и демонстрационную программу `school_timetable_demo`. Сборка расширения Python отключена. Для демонстрации нужны Visual Studio 2026 с MSVC x64, Windows SDK и CMake 4.2 или новее.

## Запуск Release

Выполните команды в PowerShell из корня проекта.

```powershell
cmake --preset vs2026
cmake --build --preset vs2026-release --target school_timetable_demo --parallel 1
.\build\vs2026\Release\school_timetable_demo.exe --seed 42 --time-limit 1
```

Демонстрационная программа генерирует задачу по заданному seed. Независимый валидатор проверяет начальное и итоговое расписания. Признак успешного запуска — `final: status=ok`. При `--time-limit 0` программа останавливается после GFP.

## Отладка в Visual Studio

Для пошаговой отладки соберите конфигурацию Debug.

```powershell
cmake --preset vs2026
cmake --build --preset vs2026-debug --target school_timetable_demo --parallel 1
.\build\vs2026\Debug\school_timetable_demo.exe --seed 42 --time-limit 1
```

В Visual Studio откройте `build/vs2026/school_timetable.slnx`.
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
