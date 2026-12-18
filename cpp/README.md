# Building and debugging the C++ solver

**English** · [Русская версия](README.ru.md) · [Project overview](../README.md) · [VNS configuration](../config/README.md)

To run VNS on TXT and JSON files, [install the Python package](../README.md#installation).

The demo builds the C++17 library `school_timetable_core` and the executable `school_timetable_demo`. It includes the data generator in [demo/](../demo/) and does not require Python. On Windows, install the x64 MSVC tools and a Windows SDK in Visual Studio or Build Tools.

| [Preset](../CMakePresets.json) | Visual Studio | Minimum CMake |
| --- | --- | --- |
| `vs2019` | 2019 | 3.20 |
| `vs2022` | 2022 | 3.21 |
| `vs2026` | 2026 | 4.2 |

The example uses Visual Studio 2022. Replace `vs2022` throughout with the matching preset for your installation. CMake can also choose a generator automatically with `cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release` followed by `cmake --build build/native --config Release`. Single-configuration generators usually place the executable in `build/native`, Visual Studio in `build/native/Release`.

## Run the Release build

Run these commands in PowerShell from the repository root.

```powershell
cmake --preset vs2022
cmake --build --preset vs2022-release --target school_timetable_demo --parallel 1
.\build\vs2022\Release\school_timetable_demo.exe --seed 42 --time-limit 1
```

The demo generates an instance from the supplied seed. An independent validator checks the initial and final timetables. A successful run prints `final: status=ok`. With `--time-limit 0`, the demo stops after GFP.

## Debug in Visual Studio

Build the Debug configuration to step through the solver.

```powershell
cmake --preset vs2022
cmake --build --preset vs2022-debug --target school_timetable_demo --parallel 1
.\build\vs2022\Debug\school_timetable_demo.exe --seed 42 --time-limit 1
```

Open `build/vs2022/school_timetable.sln` (or `build/vs2026/school_timetable.slnx` for Visual Studio 2026) in Visual Studio. Select `Debug` and `x64`, then set `school_timetable_demo` as the startup project. Set a breakpoint in [`main.cpp`](../main.cpp) and press F5.

## Entry points

- `ProblemInstance::initialize_time_pairs()` prepares pairs of lesson start times and the students available for each pair. Call it again after changing the input. The problem instance must outlive all solutions that refer to it.
- `formation_of_groups` extends a copy of the timetable. `RebuildScope` restricts the start pairs, teachers and courses available to new groups.
- `management` solves a minimum-cost flow problem with lower bounds on group sizes. Pass a `ManagementTrace*` to collect detailed diagnostics.
- `ntr` and `ncr` rebuild groups for one teacher or course on a particular day. `ntcr` covers one teacher and course across the week. `ntd` changes the teacher’s day off and rebuilds groups on the remaining days.
- `vnd` takes the best improvement in each pass. `vns` returns the best timetable found. Use `search_detail::vns_with_rdg_trace` to trace which groups SHAKE removes.
- `validate_solution` checks group sizes, student availability, lesson days, room usage, teacher breaks, daily work spans and days off.

[`school_timetable/core.hpp`](school_timetable/core.hpp) collects the public interfaces. Installing the Python package builds the `_core` extension.
