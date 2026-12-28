#!/usr/bin/env python3
"""Archive a staged Playroom Shipping game and write a SHA-256 sidecar."""
import argparse
import hashlib
import os
from pathlib import Path
import plistlib
import subprocess
import sys
import tarfile
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[1]
SAVED = ROOT / "Saved"


def require_file(path, executable=False):
    if not path.is_file() or not path.stat().st_size:
        raise ValueError(f"Expected a nonempty file at {path}")
    if executable and not os.access(path, os.X_OK):
        raise ValueError(f"Missing execute permission on {path}")


def check_content(paks):
    if not any(paks.glob("*.pak")):
        raise ValueError(f"No cooked game in {paks}")
    for path in paks.glob("*.pak"):
        require_file(path)
    for toc in paks.glob("*.utoc"):
        require_file(toc)
        require_file(toc.with_suffix(".ucas"))


def runtime_files(stage, linux):
    # Preserve engine libraries, redistributables and notices. Leave out local
    # profiles, logs, debug data and the build machine's staging manifests.
    for path in sorted(stage.rglob("*")):
        rel = path.relative_to(stage)
        if ("Saved" in rel.parts or path.name == ".DS_Store" or path.match("Manifest_*.txt")
                or path.suffix.lower() in {".pdb", ".debug", ".sym"}):
            continue
        if path.is_symlink():
            if (not linux or os.path.isabs(os.readlink(path))
                    or not path.resolve(strict=True).is_relative_to(stage)):
                raise ValueError(f"Non-portable link in stage at {rel}")
        elif path.is_dir():
            continue
        elif not path.is_file():
            raise ValueError(f"Unexpected special file in stage at {rel}")
        yield path, "Playroom/" + rel.as_posix()


def linux_tar(stage, output):
    launcher = ROOT / "Packaging/Linux/AppRun"
    binary = stage / "Playroom/Binaries/Linux/Playroom-Linux-Shipping"
    require_file(launcher)
    require_file(binary, executable=True)

    def portable(info):
        info.uid = info.gid = 0
        info.uname = info.gname = "root"
        info.mode = 0o755 if info.mode & 0o111 or info.name == "Playroom/Playroom.sh" else 0o644
        return info

    with tarfile.open(output, "w:gz", compresslevel=5, dereference=False) as archive:
        # Both Linux packages use the same writable profile outside the install.
        archive.add(launcher, arcname="Playroom/Playroom.sh", filter=portable)
        link = tarfile.TarInfo("Playroom/game-bin")
        link.type = tarfile.SYMTYPE
        link.linkname = binary.relative_to(stage).as_posix()
        archive.addfile(link)
        for path, name in runtime_files(stage, linux=True):
            if name not in {"Playroom/Playroom.sh", "Playroom/game-bin"}:
                archive.add(path, arcname=name, recursive=False, filter=portable)


def windows_zip(stage, output):
    require_file(stage / "Playroom.exe")
    require_file(stage / "Playroom/Binaries/Win64/Playroom-Win64-Shipping.exe")
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=5) as archive:
        for path, name in runtime_files(stage, linux=False):
            archive.write(path, name)


def mac_zip(stage, output):
    if sys.platform != "darwin":
        raise ValueError("Package the macOS app on its native Mac using Apple's ditto")
    # Modern Unreal stages the complete Xcode app at the root. The nested
    # Playroom/Binaries/Mac app can be an incomplete build product.
    apps = [p for p in stage.glob("Playroom*.app") if p.is_dir() and not p.is_symlink()]
    if len(apps) != 1:
        raise ValueError(f"Expected one complete top-level Playroom app in {stage}")
    app = apps[0]
    with (app / "Contents/Info.plist").open("rb") as stream:
        name = plistlib.load(stream).get("CFBundleExecutable")
    if not name or Path(name).name != name:
        raise ValueError(f"Missing or invalid CFBundleExecutable in {app}")
    require_file(app / "Contents/MacOS" / name, executable=True)
    paks = next(app.glob("**/Playroom/Content/Paks"), None)
    if paks is None:
        raise ValueError(f"Missing cooked Playroom content inside {app}")
    check_content(paks)
    # Keep signing metadata, macOS resource forks and framework symlinks intact.
    subprocess.run(["/usr/bin/ditto", "-c", "-k", "--sequesterRsrc", "--keepParent",
                    app, output], check=True)
    notices = stage / "NOTICES.txt"
    if notices.is_file():
        with zipfile.ZipFile(output, "a") as archive:
            archive.write(notices, notices.name)


def distribute(platform, stage, directory):
    if not stage.is_dir():
        raise ValueError(f"Missing stage {stage}. Run Scripts/unreal.py shipping first")
    if directory.is_relative_to(stage):
        raise ValueError("Choose an output directory outside the staged game")
    if platform != "Mac":
        check_content(stage / "Playroom/Content/Paks")
    builders = {"Linux": linux_tar, "Windows": windows_zip, "Mac": mac_zip}
    extension = "tar.gz" if platform == "Linux" else "zip"
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=directory) as temp:
        output = Path(temp) / f"Playroom-{platform}.{extension}"
        builders[platform](stage, output)
        digest = hashlib.sha256()
        with output.open("rb") as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b""):
                digest.update(block)
        sidecar = output.with_name(output.name + ".sha256")
        sidecar.write_text(f"{digest.hexdigest()}  {output.name}\n", encoding="ascii")
        for file in (output, sidecar):
            print(f"Created {file.replace(directory / file.name)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--platform", choices=["Linux", "Windows", "Mac"], required=True)
    parser.add_argument("--stage", type=Path, help="Defaults to Saved/StagedBuilds/<platform>")
    parser.add_argument("--output-dir", type=Path, default=SAVED / "Distributions")
    args = parser.parse_args()
    stage = args.stage or SAVED / "StagedBuilds" / args.platform
    try:
        distribute(args.platform, stage.resolve(), args.output_dir.resolve())
    except (OSError, ValueError, plistlib.InvalidFileException, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Distribution failed: {error}\n")


if __name__ == "__main__":
    main()
