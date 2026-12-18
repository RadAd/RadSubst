# <img src="docs/icon.png" width="48" height="48" alt=""> RadSubst

[![Build](https://github.com/RadAd/RadSubst/actions/workflows/build.yml/badge.svg?branch=master)](https://github.com/RadAd/RadSubst/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/RadAd/RadSubst)](https://github.com/RadAd/RadSubst/releases/latest)
![GitHub Downloads](https://img.shields.io/github/downloads/RadAd/RadSubst/total)
![GitHub Commits Since Latest](https://img.shields.io/github/commits-since/RadAd/RadSubst/latest)
![Platform](https://img.shields.io/badge/platform-Windows%2010%20%7C%2011-0078D4?logo=windows&logoColor=white)
![Architectures](https://img.shields.io/badge/arch-x64%20%7C%20ARM64-2F5C8F)
[![Visual Studio 2026](https://img.shields.io/badge/Visual%20Studio-2026-5C2D91)](#requirements)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![WinUI 3](https://img.shields.io/badge/WinUI%203-Windows%20App%20SDK%202.7-5B7CFA)

A WinUI 3 (C++/WinRT) front end for `subst`.

- Lists every subst drive in your session, plus drives saved for sign-in that aren't mounted.
- Add a drive: pick a free letter, pick a folder (type it or **Browse**), click **Add**.
- Remove a drive with the bin icon. That unmounts it and forgets it.
- **At sign-in** toggle: saved drives are re-created when you sign in to Windows.
  Mount a saved-but-unmounted drive now with the ▶ icon.

## How sign-in restore works

- Saved mappings live in `HKCU\Software\RadSubst\Drives` (value name = letter, data = folder).
- While at least one mapping is saved, RadSubst writes
  `HKCU\Software\Microsoft\Windows\CurrentVersion\Run\RadSubst = "<path>\RadSubst.exe" --restore`.
  It removes that entry when nothing is saved. Opening the app refreshes the path, so moving the
  exe is fine as long as you open it once afterwards.
- `RadSubst.exe --restore` runs headless (no XAML, no window). It mounts each saved drive whose
  letter is free, then exits.

## Notes

- Subst drives belong to the logon session that creates them. Don't run RadSubst as administrator:
  drives made from an elevated process don't show up in File Explorer. The app shows a warning if it
  detects elevation.
- RadSubst only removes drives whose target is a DOS path (`\??\...`). It won't touch real volumes
  or network drives.

## Requirements
- Visual Studio 2026 with **Desktop development with C++** and **WinUI application development** (including *C++ WinUI app development tools*)
- Windows 10 1809 or later

## Build

Requires Visual Studio 2022 with the C++ desktop and WinUI (Windows App SDK) workloads.

```
msbuild RadSubst.sln -t:restore -p:RestorePackagesConfig=true
msbuild RadSubst.sln -p:Configuration=Release -p:Platform=x64
```

The app is unpackaged and self-contained (Windows App SDK 2.7), so `Bin\x64Release\` is the
whole app: copy the folder anywhere and run `RadSubst.exe`.

For a much smaller build that uses the shared Windows App Runtime (2.7 or a later 2.x) installed on the PC,
build the `ReleaseShared` configuration; the app goes to `Bin\x64ReleaseShared\`. If the runtime is missing
when it starts, a prompt offers the download.

```
msbuild RadSubst.sln -p:Configuration=ReleaseShared -p:Platform=x64
```

Release and ReleaseShared builds also zip the app, with the Visual C++ runtime it needs, into `dist\`:
`RadSubst-<platform>-full.zip` (self-contained) and `RadSubst-<platform>.zip` (needs the Windows App Runtime).
The GitHub workflow (`.github/workflows/build.yml`) builds both for x64 and ARM64 and keeps the zips; pushing a
tag such as `v1.0.0`, matching `RadSubst/Version.h`, publishes them as a GitHub release.

To make an installer (Inno Setup 6), build the configuration first, then compile `installer\RadSubst.iss`:

```
iscc installer\RadSubst.iss /DPlatform=x64 /DConfiguration=Release
```

That writes `dist\RadSubst-<platform>-full-setup.exe` (Release) or `dist\RadSubst-<platform>-setup.exe` (ReleaseShared).
It installs for the current user by default (no admin prompt); installing for all users is offered. Uninstalling removes
the sign-in entry and asks whether to forget the saved drives. The workflow builds the installers too.

Code map:
- `SubstService.*`: Win32 layer (`QueryDosDevice`/`DefineDosDevice`, registry, Run key)
- `Main.cpp`: custom `wWinMain` that handles `--restore`
- `MainWindow.xaml*`: UI
- `DriveMapping.*`: list row view model
- `RadSubst.ico`: app icon, drawn by `tools/MakeIcon.ps1` (`powershell -File tools/MakeIcon.ps1 -OutIco RadSubst/RadSubst.ico`). Copy its 256-pixel preview (`-PreviewDir <folder>`, `icon_256.png`) to `docs/icon.png` for this README.
