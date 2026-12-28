#!/usr/bin/env python3
"""Wrap a staged Linux game in a native x86-64 AppImage without modifying the stage."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import urllib.request

ASSETS = Path(__file__).resolve().parents[1] / "Packaging/Linux"
# https://github.com/AppImage/type2-runtime/releases/tag/20251108
RUNTIME = "https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64"
SHA256 = "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d"


def runtime_bytes(local):
    if local:
        data = local.read_bytes()
    else:
        with urllib.request.urlopen(RUNTIME, timeout=60) as response:
            data = response.read()
    if hashlib.sha256(data).hexdigest() != SHA256:
        raise ValueError("Unexpected AppImage runtime SHA-256. Expected " + SHA256)
    return data


def prepare(stage, appdir):
    binaries = Path("Playroom/Binaries/Linux")
    binary = binaries / "Playroom-Linux-Shipping"
    if not (stage / binary).is_file():
        binary = binaries / "Playroom"
    if not (stage / binary).is_file():
        raise ValueError(f"Expected a packaged Playroom executable in {stage / binaries}")
    with (stage / binary).open("rb") as executable:
        header = executable.read(20)
    if header[:6] != b"\x7fELF\x02\x01" or header[18:20] != b"\x3e\x00":
        raise ValueError(f"{stage / binary} is not an x86-64 Linux executable")

    # Package only staged content. Never include an existing profile, logs or symbols.
    game = appdir / "usr/lib/playroom"
    shutil.copytree(stage, game, symlinks=True, ignore=shutil.ignore_patterns(
        "Saved", "Manifest_*_Linux.txt", "*.debug", "*.sym"))
    for path in game.rglob("*"):
        if path.is_symlink():
            if os.readlink(path).startswith("/") or not path.resolve().is_relative_to(game):
                raise ValueError(f"Non-portable symlink in stage: {path.relative_to(game)}")
        elif path.is_dir() or path == game / binary or path.stat().st_mode & 0o111:
            path.chmod(0o755)
        else:
            path.chmod(0o644)
    game.chmod(0o755)

    shutil.copyfile(ASSETS / "AppRun", appdir / "AppRun")
    (appdir / "AppRun").chmod(0o755)
    # Resolve the real executable name before Unreal discovers its project directory.
    (appdir / "game-bin").symlink_to((game / binary).relative_to(appdir))
    shutil.copyfile(ASSETS / "AppImage-runtime-LICENSE", appdir / "AppImage-runtime-LICENSE")
    shutil.copyfile(ASSETS / "playroom.desktop", appdir / "playroom.desktop")
    icon = appdir / "playroom.png"
    subprocess.run(["rsvg-convert", "-w", "256", "-h", "256", "-o", icon, ASSETS / "playroom.svg"], check=True)
    shutil.copyfile(icon, appdir / ".DirIcon")
    for folder, name in [("applications", "playroom.desktop"), ("icons/hicolor/256x256/apps", icon.name)]:
        target = appdir / "usr/share" / folder
        target.mkdir(parents=True)
        shutil.copyfile(appdir / name, target / name)


def build(stage, output, runtime):
    if output.is_relative_to(stage):
        raise ValueError("Choose an output file outside the Linux stage")
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        appdir = Path(temp) / "AppDir"
        image = Path(temp) / "Playroom.AppImage"
        prepare(stage, appdir)
        data = runtime_bytes(runtime)
        env = os.environ.copy()
        epoch = env.pop("SOURCE_DATE_EPOCH", "0")
        # A type-2 image is the unmodified runtime followed immediately by SquashFS.
        subprocess.run([
            "mksquashfs", appdir, image, "-offset", str(len(data)), "-noappend",
            "-all-root", "-no-xattrs", "-mkfs-time", epoch, "-all-time", epoch,
            "-comp", "zstd", "-Xcompression-level", "12", "-exit-on-error", "-no-progress",
        ], check=True, env=env)
        with image.open("r+b") as stream:
            stream.write(data)
        image.chmod(0o755)
        image.replace(output)
    print(f"Created {output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", required=True, type=Path, help="Linux directory created by Unreal BuildCookRun")
    parser.add_argument("--output", required=True, type=Path, help="Destination .AppImage path outside the stage")
    parser.add_argument("--runtime", type=Path, help="Offline copy of the pinned runtime-x86_64 from " + RUNTIME)
    args = parser.parse_args()
    os.umask(0o022)
    try:
        build(args.stage.resolve(), args.output.parent.resolve() / args.output.name, args.runtime)
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"AppImage build failed: {error}\n")


if __name__ == "__main__":
    main()
