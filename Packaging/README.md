# Playroom desktop packages

Build each target on its own operating system. [Scripts/unreal.py](../Scripts/unreal.py) builds the editor target, prepares materials if needed, then cooks and stages a **Shipping** game in `Saved/StagedBuilds/<platform>`. [Scripts/distribute.py](../Scripts/distribute.py) archives that stage in `Saved/Distributions`. Players can run the extracted games without an Unreal installation.

| Build host | Files to distribute | How to play |
| --- | --- | --- |
| Linux x86-64 | `Playroom-Linux.AppImage` or `Playroom-Linux.tar.gz` | Mark the AppImage executable and run it, or extract the tarball and run `./Playroom/Playroom.sh` |
| Windows x64 | `Playroom-Windows.zip` | Extract all files and launch `Playroom\Playroom.exe` |
| macOS | `Playroom-Mac.zip` | Expand with Archive Utility and open the Playroom app |

Keep each archive's contents together. Both Linux launchers use the same [save directory](../README.md#save-your-layout). The Mac package retains the architectures built by Xcode. Check the app executable with `lipo -archs` before advertising Intel, Apple silicon or universal support.

## Local builds

Run these commands from the checkout root with Python 3.9 or newer. Set `UE_ROOT` to your installed Unreal Engine 5.9 directory or the `Engine` folder within it. Use an installation with C++ build tools, Unreal AutomationTool and the native target platform installed. Material generation needs a working graphics device when the generated assets are absent. Start with a clean stage and keep build output outside the source tree or under the ignored `Saved` directory.

### Linux

Use the [Unreal native Linux toolchain](https://dev.epicgames.com/documentation/en-us/unreal-engine/linux-development-requirements-for-unreal-engine) and a Vulkan-capable driver. For AppImage packaging, install `mksquashfs` with zstd support and `rsvg-convert`. The [AppImage builder](../Scripts/appimage.py) fetches a pinned x86-64 runtime and checks its SHA-256. For offline builds, pass `--runtime /path/to/runtime-x86_64` with the matching file. The tarball works independently of these AppImage tools.

```bash
export UE_ROOT="$HOME/Downloads/Engine"
python3 Scripts/unreal.py shipping --engine "$UE_ROOT"
python3 Scripts/distribute.py --platform Linux
python3 Scripts/appimage.py --stage Saved/StagedBuilds/Linux --output Saved/Distributions/Playroom-Linux.AppImage
(
  cd Saved/Distributions
  sha256sum Playroom-Linux.AppImage > Playroom-Linux.AppImage.sha256
  sha256sum -c Playroom-Linux.AppImage.sha256
  sha256sum -c Playroom-Linux.tar.gz.sha256
)
```

### Windows

Use PowerShell 7, the Python launcher (`py -3`) and [Visual Studio with the Game development with C++ workload](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine). One supported configuration is Visual Studio 2022 17.14 with MSVC 14.44 and Windows SDK 10.0.26100. On a clean test machine, check that the Visual C++ runtime is available.

```powershell
$env:UE_ROOT = 'C:\Program Files\Epic Games\UE_5.9'
py -3 Scripts/unreal.py shipping --engine "$env:UE_ROOT"
if ($LASTEXITCODE -ne 0) { throw "Unreal build failed" }
py -3 Scripts/distribute.py --platform Windows
if ($LASTEXITCODE -ne 0) { throw "ZIP creation failed" }
$zip = "Saved\Distributions\Playroom-Windows.zip"
if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne ((Get-Content "$zip.sha256") -split ' ')[0]) {
    throw "Checksum mismatch"
}
```

### macOS

Install a [compatible Xcode and macOS SDK](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine), select the full Xcode toolchain and complete first-run setup. The archive step uses Apple's `ditto` to preserve the app's executable permissions, framework links and resource forks. It checks for a complete top-level `Playroom*.app` in the Mac stage. The intermediate bundle in `Playroom/Binaries/Mac` can lack cooked assets.

```bash
export UE_ROOT="/Users/Shared/Epic Games/UE_5.9"
python3 Scripts/unreal.py shipping --engine "$UE_ROOT"
python3 Scripts/distribute.py --platform Mac
(cd Saved/Distributions && shasum -a 256 -c Playroom-Mac.zip.sha256)
```

To repackage a signed or relocated stage, use `--stage <directory>` and optionally `--output-dir <directory>` on `distribute.py`. Every archive gets a matching `.sha256` file. The executable name in a Mac bundle can be identical across configurations, so use the output from the `shipping` command.

## GitHub Actions

### Windows and Mac previews on GitHub-hosted runners

In [Desktop previews](https://github.com/castledking/Playroom/actions/workflows/preview.yml), choose **Run workflow** on the default branch and select **Both**, **Windows** or **Mac**. The [workflow](../.github/workflows/preview.yml) runs manually with read-only repository access. It builds the [SDL client](../Tools/Playtest/README.md) with checksum-pinned SDL2 and SDL2_ttf sources and the bundled FreeType library. It neither requires Unreal nor modifies GitHub Releases.

Each successful job uploads an artifact containing one ZIP and its SHA-256 checksum. Download and expand the outer ZIP first. The Windows package contains a standalone x64 executable. The Mac universal bundle targets macOS 13 or newer and includes arm64 and x86_64. Unzip into a writable directory, keeping the readme, license notices and all resources together. The Windows executable is unsigned. The Mac app is ad hoc signed and has no Apple notarization.

CTest runs the shared sandbox tests and a headless check of the title screen, fonts, Grand Tour, City Express, pause, resume and autosave recovery. Both jobs repeat the headless check on the unpacked game. The Mac job also checks the code signature and both CPU architectures. A runner without an OpenGL context can still run the headless tests. For manual testing, check the actual 3D view, input, saves and relaunch on a desktop with OpenGL 3.3 on Windows or 4.1 on Mac.

### Unreal Shipping on dedicated runners

The [Package Playroom workflow](../.github/workflows/distribute.yml) accepts only manual runs on the default branch of a **private** repository. It skips public checkouts, including the public Playroom repository. Pushes and pull requests do not start builds. The job uses read-only repository access and uploads workflow artifacts without creating a release.

1. For each desired target, provide a trusted, up-to-date [self-hosted runner](https://docs.github.com/en/actions/how-tos/manage-runners/self-hosted-runners/use-in-a-workflow) with the local dependencies above. Use its standard `self-hosted` and OS label (`Linux`, `Windows` or `macOS`) and add `playroom-ue59`. Reserve this label for compatible machines. Set `UE_ROOT` in the runner service's environment and ensure its account can access Unreal and the required tools.
2. On GitHub, open **Actions → Package Playroom → Run workflow**. Select the default branch and choose **Linux**, **Windows**, **Mac**, **WindowsAndMac** or **All**. Choose **All** only when all three runners are available. See [GitHub's manual run guide](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/manually-run-a-workflow).
3. [Download the artifact](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/download-workflow-artifacts) named `Playroom-Linux`, `Playroom-Windows` or `Playroom-Mac` from the run summary. Unpack GitHub's outer ZIP first, then verify the inner package against its sidecar. On Linux, use `chmod +x Playroom-Linux.AppImage` after downloading.

## Before sharing

The workflow does not provision signing identities, sign Windows binaries or submit Mac apps for notarization. For trusted distribution, apply [Windows Authenticode signatures](https://learn.microsoft.com/en-us/windows/win32/seccrypto/signtool) before archiving. On macOS, use [Developer ID signing and notarization](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution), staple the accepted ticket to the app and regenerate the final ZIP and checksum. Unsigned builds may trigger an operating system warning or be blocked.

Test each final package on a clean target machine. Open **Play Grand Tour**, run a train, save to a free slot, quit and load that slot after relaunching. Confirm the build works without the editor and that no personal saves or build logs are included.
