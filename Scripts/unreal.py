#!/usr/bin/env python3
"""Build, prepare, test, package or play the native Unreal project."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
project = root / "Playroom.uproject"


def run(command):
    subprocess.run(command, cwd=root, check=True)


def prepare(base):
    assets = [root / "Content/Playroom" / f"{name}.uasset"
              for name in ("M_Surface", "M_Preview", "M_Lamp", "M_JadeGlass", "M_Track")]
    if all(asset.is_file() for asset in assets):
        return
    # MaterialEditingLibrary.recompile_material requires a renderer in UE 5.9.
    run(base + ["-run=pythonscript", f"-script={root / 'Scripts/materials.py'}",
                "-unattended", "-nosplash", "-AllowCommandletRendering", "-RenderOffscreen"])
    if not all(asset.is_file() for asset in assets):
        sys.exit("Material creation failed. Check Saved/Logs/Playroom.log.")


def test(base, group, mode):
    report = root / "Saved/AutomationReport" / group
    index = report / "index.json"
    index.unlink(missing_ok=True)
    run(base + mode + ["-unattended", "-nosplash", "-nullrhi", "-nosound",
                       f"-ExecCmds=Automation RunTests Playroom.{group}.;Quit",
                       f"-ReportExportPath={report}"])
    if not index.is_file():
        sys.exit(f"Missing Unreal automation results for {group}")
    results = json.loads(index.read_text(encoding="utf-8-sig"))
    if not results["tests"] or any(case["state"] != "Success" for case in results["tests"]):
        sys.exit(f"Unreal automation failed or skipped tests. See {index}")
    print(f"{group} passed ({len(results['tests'])} tests). Report at {index}", flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["build", "prepare", "test", "play", "editor", "package", "shipping"],
                        nargs="?", default="play")
    parser.add_argument("--engine", default=os.getenv("UE_ROOT"),
                        help="Engine directory or its parent (defaults to UE_ROOT or ~/Downloads/Engine on Linux)")
    args = parser.parse_args()
    if not args.engine and sys.platform.startswith("linux"):
        args.engine = Path.home() / "Downloads" / "Engine"
    if not args.engine:
        parser.error("Pass --engine or set UE_ROOT to the Unreal Engine installation root")
    engine = Path(args.engine).expanduser().resolve()
    if not (engine / "Build/Build.version").is_file():
        engine /= "Engine"
    windows = sys.platform == "win32"
    platform = "Win64" if windows else "Mac" if sys.platform == "darwin" else "Linux"
    scripts = engine / "Build/BatchFiles"
    build = scripts / ("Build.bat" if windows else f"{platform}/Build.sh")
    editor = engine / "Binaries" / platform / ("UnrealEditor.exe" if windows else "UnrealEditor")
    if platform == "Mac":
        editor = editor.with_name("UnrealEditor.app") / "Contents/MacOS/UnrealEditor"
    if not build.is_file() or not editor.is_file():
        parser.error(f"Expected {build} and {editor}")
    run([str(build), "PlayroomEditor", platform, "Development", f"-Project={project}", "-WaitMutex"])
    if args.action == "build":
        return
    base = [str(editor), str(project)]
    prepare(base)
    if args.action == "test":
        test(base, "Railway", [])
        test(base, "World", ["-game"])
    elif args.action in ("package", "shipping"):
        config = "Shipping" if args.action == "shipping" else "Development"
        uat = scripts / ("RunUAT.bat" if windows else "RunUAT.sh")
        run([str(uat), "BuildCookRun", f"-project={project}", "-nop4", "-unattended", "-utf8output",
             f"-platform={platform}", f"-clientconfig={config}", "-skipbuildeditor",
             "-build", "-cook", "-map=/Engine/Maps/Entry", "-stage", "-pak", "-package", "-nodebuginfo"])
    elif args.action in ("play", "editor"):
        run(base + (["-game"] if args.action == "play" else []))


if __name__ == "__main__":
    main()
