"""Assemble the Windows download, buildable sources and checksums from local files."""

import hashlib
from pathlib import Path
import tomllib
import zipfile


ROOT = Path(__file__).resolve().parents[1]
VERSION = tomllib.loads((ROOT / "pyproject.toml").read_text(encoding="utf-8"))["project"]["version"]
DIST = ROOT / "dist" / f"v{VERSION}"
NAME = f"school_timetable-{VERSION}"
TAGS = ("cp310", "cp311", "cp312", "cp313", "cp314", "cp315")


def add_examples(archive):
    archive.write(ROOT / "main.py", "main.py")
    for folder, count in (("toy", 1), ("small", 10), ("medium", 10), ("large", 10)):
        for name in ["dim.json", *(f"test_{i}.txt" for i in range(1, count + 1))]:
            path = Path("examples", folder, name)
            archive.write(ROOT / path, path)
    for name in ("examples/ub.json", "config/vns.json", "config/vns.resume.json", "config/vns.schema.json"):
        archive.write(ROOT / name, name)


def main():
    wheels = [DIST / f"{NAME}-{tag}-{tag}-win_amd64.whl" for tag in TAGS]
    for tag, wheel in zip(TAGS, wheels):
        with zipfile.ZipFile(wheel) as package:
            package.getinfo(f"school_timetable/_core.{tag}-win_amd64.pyd")
            if package.testzip():
                raise ValueError(f"Corrupt wheel: {wheel}")
            metadata = package.read(f"school_timetable-{VERSION}.dist-info/WHEEL").decode()
            if f"Tag: {tag}-{tag}-win_amd64" not in metadata.splitlines():
                raise ValueError(f"Wrong wheel tag: {wheel}")

    bundle = DIST / f"{NAME}-windows-x64.zip"
    with zipfile.ZipFile(bundle, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.write(ROOT / "release" / "WINDOWS.md", "README.md")
        add_examples(archive)
        for wheel in wheels:
            archive.write(wheel, f"wheels/{wheel.name}", compress_type=zipfile.ZIP_STORED)

    # The original GitHub tag lacks the standalone demo. Supply a separate buildable snapshot.
    sources = DIST / f"{NAME}-source.zip"
    with zipfile.ZipFile(sources, "w", zipfile.ZIP_DEFLATED) as archive:
        add_examples(archive)
        for name in ("CMakeLists.txt", "CMakePresets.json", "environment.yml", "main.cpp",
                     "pyproject.toml", "requirements.txt", "README.md", "README.ru.md",
                     "cpp/CMakeLists.txt", "cpp/README.md", "cpp/README.ru.md",
                     "config/README.md", "config/README.ru.md",
                     "demo/demo_generator.cpp", "demo/demo_generator.hpp"):
            archive.write(ROOT / name, name)
        for pattern in ("cpp/school_timetable/**/*.cpp", "cpp/school_timetable/**/*.hpp",
                        "school_timetable/**/*.py"):
            for path in sorted(ROOT.glob(pattern)):
                archive.write(path, path.relative_to(ROOT))

    write_checksums()


def write_checksums():
    """Keep downloads for both platforms in the same release manifest."""
    downloads = [*sorted(DIST.glob(f"{NAME}-*.zip")), *sorted(DIST.glob(f"{NAME}-*.whl"))]
    with (DIST / "SHA256SUMS.txt").open("w", encoding="ascii", newline="\n") as checksums:
        for path in downloads:
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            print(digest, path.name, sep="  ", file=checksums)
            print(path.name)


if __name__ == "__main__":
    main()
