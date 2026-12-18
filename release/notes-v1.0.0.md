## Windows and Linux downloads

Choose your operating system for Intel 64 or AMD64. Each archive includes a compiled solver for standard 64-bit CPython 3.10–3.15, the command-line script, 30 benchmark instances and configuration files.

- [Windows x64 ZIP](https://github.com/LyapinAlex/SupplementaryTimetablingVNS/releases/download/v1.0.0/school_timetable-1.0.0-windows-x64.zip)
- [Linux x86_64 ZIP](https://github.com/LyapinAlex/SupplementaryTimetablingVNS/releases/download/v1.0.0/school_timetable-1.0.0-linux-x86_64.zip) for glibc 2.17 or newer. Alpine Linux with musl requires a separate build.

Extract the ZIP to a new folder. Open a terminal next to `main.py`. On Linux, create and activate a virtual environment first.

```bash
python3 -m venv .venv
. .venv/bin/activate
```

On either system, run these commands to install the matching wheel offline and solve a sample instance.

```powershell
python -m pip install --no-index --find-links ./wheels school-timetable==1.0.0
python main.py examples/small/test_1.txt --time-limit 1 --no-schedule --quiet --output-dir results/demo
```

Open `results/demo/solution.json` to see the schedule. Install Matplotlib for plots or OR-Tools for CP-SAT if available for your Python version. If Windows reports missing MSVC runtime DLLs, install the [Visual C++ Redistributable for x64](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist).

### Python library only

Download one wheel from **Assets** and run `python -m pip install ./filename.whl` using its full filename. Import the package as `school_timetable`. Choose `win_amd64` for Windows or `manylinux_2_17_x86_64` for Linux. The wheels target standard CPython builds with the GIL.

| CPython | Wheel tag |
| --- | --- |
| 3.10 | `cp310` |
| 3.11 | `cp311` |
| 3.12 | `cp312` |
| 3.13 | `cp313` |
| 3.14 | `cp314` |
| 3.15 | `cp315` |

### Building from source

Use **[school_timetable-1.0.0-source.zip](https://github.com/LyapinAlex/SupplementaryTimetablingVNS/releases/download/v1.0.0/school_timetable-1.0.0-source.zip)** for the updated build settings, C++ demo generator and English and Russian build instructions. This supplemental archive keeps the original solver code and omits the experimental result archives. GitHub’s automatic **Source code** downloads still reflect the original tag.

The build now lets CMake select the compiler. Tested with Visual Studio 2022 and CMake 3.31.6, and Visual Studio 2026 and CMake 4.4.3. The Linux wheels passed `auditwheel` checks and ran on Debian 12 under QEMU. Checksums for all three ZIP files and twelve wheels are in `SHA256SUMS.txt`.
