"""Bundle the six audited Linux wheels with the CLI, examples and offline instructions."""

import zipfile

from package_windows import DIST, NAME, ROOT, TAGS, add_examples, write_checksums


def check_wheel(tag):
    platform = "manylinux_2_17_x86_64"
    matches = list(DIST.glob(f"{NAME}-{tag}-{tag}-*{platform}*.whl"))
    if len(matches) != 1:
        raise ValueError(f"Expected one {platform} wheel for {tag}, found {matches}")
    wheel = matches[0]
    with zipfile.ZipFile(wheel) as package:
        if package.testzip():
            raise ValueError(f"Corrupt wheel: {wheel}")
        metadata = package.read(f"{NAME}.dist-info/WHEEL").decode()
        if f"Tag: {tag}-{tag}-{platform}" not in metadata.splitlines():
            raise ValueError(f"Wrong wheel tag: {wheel}")
        module = f"school_timetable/_core.cpython-{tag[2:]}-x86_64-linux-gnu.so"
        with package.open(module) as extension:
            header = extension.read(20)
        if header[:6] != b"\x7fELF\x02\x01" or header[16:20] != b"\x03\x00\x3e\x00":
            raise ValueError(f"Expected an x86-64 ELF shared object: {module}")
    return wheel


def main():
    wheels = [check_wheel(tag) for tag in TAGS]
    bundle = DIST / f"{NAME}-linux-x86_64.zip"
    with zipfile.ZipFile(bundle, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.write(ROOT / "release" / "LINUX.md", "README.md")
        add_examples(archive)
        for wheel in wheels:
            archive.write(wheel, f"wheels/{wheel.name}", compress_type=zipfile.ZIP_STORED)
    write_checksums()


if __name__ == "__main__":
    main()
