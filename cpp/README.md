# Building and debugging the C++ solver

**English** · [Русская версия](README.ru.md) · [Project overview](../README.md) · [VNS configuration](../config/README.md)

To run VNS on TXT and JSON files, [install the Python package and activate Conda](../README.md#install-on-windows-x64).

The [`vs2026` preset](../CMakePresets.json) builds the `school_timetable_core` library and the standalone `school_timetable_demo` executable. It disables the Python extension. The demo requires Visual Studio 2026 with MSVC x64, a Windows SDK and CMake 4.2 or newer.

## Run the Release build

Run these commands in PowerShell from the repository root.

```powershell
cmake --preset vs2026
cmake --build --preset vs2026-release --target school_timetable_demo --parallel 1
.\build\vs2026\Release\school_timetable_demo.exe --seed 42 --time-limit 1
```

The demo generates an instance from the supplied seed. An independent validator checks the initial and final timetables. A successful run prints `final: status=ok`. With `--time-limit 0`, the demo stops after GFP.

## Debug in Visual Studio

Build the Debug configuration to step through the solver.

```powershell
cmake --preset vs2026
cmake --build --preset vs2026-debug --target school_timetable_demo --parallel 1
.\build\vs2026\Debug\school_timetable_demo.exe --seed 42 --time-limit 1
```

Open `build/vs2026/school_timetable.slnx` in Visual Studio. Select `Debug` and `x64`, then set `school_timetable_demo` as the startup project. Set a breakpoint in [`main.cpp`](../main.cpp) and press F5.

## Entry points

- `ProblemInstance::initialize_time_pairs()` prepares pairs of lesson start times and the students available for each pair. Call it again after changing the input. The problem instance must outlive all solutions that refer to it.
- `formation_of_groups` extends a copy of the timetable. `RebuildScope` restricts the start pairs, teachers and courses available to new groups.
- `management` solves a minimum-cost flow problem with lower bounds on group sizes. Pass a `ManagementTrace*` to collect detailed diagnostics.
- `ntr` and `ncr` rebuild groups for one teacher or course on a particular day. `ntcr` covers one teacher and course across the week. `ntd` changes the teacher’s day off and rebuilds groups on the remaining days.
- `vnd` takes the best improvement in each pass. `vns` returns the best timetable found. Use `search_detail::vns_with_rdg_trace` to trace which groups SHAKE removes.
- `validate_solution` checks group sizes, student availability, lesson days, room usage, teacher breaks, daily work spans and days off.

[`school_timetable/core.hpp`](school_timetable/core.hpp) collects the public interfaces. Installing the Python package builds the `_core` extension.
