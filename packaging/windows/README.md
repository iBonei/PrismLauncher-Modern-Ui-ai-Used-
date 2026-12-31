# Windows release packaging

This folder contains packaging for the unofficial Grove fork.

## Build a local release

Initialize submodules with `git submodule update --init --recursive` and install Prism 12 build dependencies including Qt 6.8 or newer, Ninja, a JDK and CMake 3.28 or newer. Make Qt discoverable through `CMAKE_PREFIX_PATH`.

From an **x64 Native Tools Command Prompt for VS 2022** at the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File .\packaging\windows\build-release.ps1 -Version 12.0.0
```

The Windows workflow renders the Grove icon before building and renames the portable executable to `Grove.exe` after packaging. Local builds retain the original executable name in the ZIP. The script builds the MSVC Release configuration, runs CMake's install/bundle step, creates a portable ZIP in `dist\`, and creates a Windows installer with Inno Setup 6 when `ISCC.exe` is available.

If Inno Setup is not installed yet, the ZIP is still produced. After installing Inno Setup 6, rerun:

```powershell
powershell -ExecutionPolicy Bypass -File .\packaging\windows\build-release.ps1 -Version 12.0.0 -SkipBuild
```

Outputs:

- `dist\Grove-Setup-12.0.0.exe`
- `dist\Prism-Modern-UI-Portable-12.0.0.zip`

## Distribution note

This is an unofficial modified fork of Prism Launcher and is not endorsed by or affiliated with the Prism Launcher project. Before publishing binaries publicly, review Prism Launcher's redistribution policy in the repository README and make sure fork-specific API keys/identifiers and licensing requirements are handled.
