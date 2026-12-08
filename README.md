# Windows 11 Update 26H2.4

**Makes Windows 11 genuinely faster, quicker and lighter.** A free, open optimization package with 14 reversible changes, profile presets, an offline rollback snapshot, and a full-screen GoConsole dashboard — all in one small signed update.

[![Latest version](https://img.shields.io/badge/version-26H2.4-0067c0)](https://github.com/GoStudios-Real/Windows11Update/releases/latest)
[![Package](https://img.shields.io/badge/package-~11%20KB-0f7b3f)](https://github.com/GoStudios-Real/Windows11Update/releases/latest/download/Windows11FastLight-Package.zip)
[![License: MIT](https://img.shields.io/badge/license-MIT-555555)](LICENSE)

**[Download the latest release](https://github.com/GoStudios-Real/Windows11Update/releases/latest/download/Windows11FastLight-Package-26H2.5.zip)** · **[Website](https://gostudios-real.github.io/Windows11Update/)**

## What's new in 26H2.5 — Tiny11-style, but reversible

- **24 reversible tweaks**: the 14 core optimizations plus 10 Tiny11-style stripping changes
- **Bloatware apps removed**: Bing, Weather, Maps, Xbox, Teams, Copilot, Clipchamp, Paint 3D and more — full package list saved for reinstall
- **Start menu and taskbar stripped**: recommendations, Copilot button, widgets, task view, small taskbar
- **More services disabled**: Spooler, WpnService and others — original start types recorded
- **Storage cleanup**: component store (WinSxS), temp files and Windows Update leftovers
- **Full offline rollback snapshot** at `%PROGRAMDATA%\Windows11FastLight\Rollback\snapshot-26H2.5.txt`
- Windows Update and Windows Defender remain enabled; no system files are deleted

## What's new in 26H2.4

| Feature | Description |
|---------|-------------|
| **Profile presets** | Choose `Balanced`, `Performance` or `Privacy` at install time |
| **Offline rollback snapshot** | Saves service states, telemetry value and hibernation status before any change |
| **Scheduled maintenance** | Optional weekly cleanup task (Performance preset) |
| **Gaming / performance mode** | Game DVR off, system responsiveness tuned (Performance preset) |
| **14 optimizations** | Up from 12 in 26H2.3 |

## What it does

1. Disable telemetry & data collection
2. Disable unnecessary startup apps (OneDrive, Skype, Cortana, Teams, Xbox, Phone Link, Widgets, Spotify, Discord, Steam)
3. Disable unnecessary services (DiagTrack, SysMain, WSearch, MapsBroker and 9 more)
4. Optimize visual effects for speed
5. Disable tips, tricks & suggestions
6. Optimize SSD drives (ReTrim, disable defrag)
7. Disable hibernation (frees disk space equal to RAM)
8. Clean temporary files and Windows Update cache
9. Disable background apps
10. Optimize network (TCP autotuning, RSS, chimney, ECN)
11. Optimize search indexing
12. Optimize memory management
13. Profile presets + offline rollback snapshot
14. Scheduled maintenance + gaming/performance mode

All changes are reversible. No system files are deleted or modified.

## Versions

| Version | KB | Status | Notes |
|---------|----|--------|-------|
| **26H2.5** | KB5000009 | **Latest** | 24 reversible tweaks, Tiny11-style stripping, full rollback snapshot |
| 26H2.4 | KB5000008 | Superseded | 14 optimizations, presets, rollback snapshot, maintenance, gaming mode |
| 26H2.3 | KB5000007 | Superseded | 12-optimization set, signed installer, undo guide |
| 26H2.2 | KB5000006 | Superseded | Memory/page-file tuning, telemetry policy 0, visual effects |
| 26H2.1 | KB5000005 | Superseded | Initial public build |

Every release is cumulative.

## System requirements

- Windows 11, 64-bit
- Administrator PowerShell
- ~11 KB for the package
- No reboot required

## Install

### Direct install (recommended)

```powershell
# Run as Administrator after extracting the release ZIP
powershell -ExecutionPolicy Bypass -File "Windows11FastLight-Setup.ps1" -Preset Balanced
```

Available presets: `Balanced` (default), `Performance`, `Privacy`.

### Download and install in one block

```powershell
Invoke-WebRequest -Uri "https://github.com/GoStudios-Real/Windows11Update/releases/latest/download/Windows11FastLight-Package.zip" -OutFile "C:\temp\update.zip"
Expand-Archive "C:\temp\update.zip" -DestinationPath "C:\temp\update" -Force
powershell -ExecutionPolicy Bypass -File "C:\temp\update\Windows11FastLight-Setup.ps1" -Silent -Preset Balanced
```

### Trust the certificate first

```powershell
powershell -ExecutionPolicy Bypass -File "Trust-GoStudiosCert.ps1" -CerPath "GoStudios.cer"
Get-AuthenticodeSignature ".\Windows11FastLight-Setup.ps1" | Select-Object Status, SignerCertificate
powershell -ExecutionPolicy Bypass -File "Windows11FastLight-Setup.ps1" -Silent
```

## Verify

```powershell
Get-ItemProperty "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Windows11FastLight" |
  Select-Object DisplayName, DisplayVersion, Preset
Get-Item "$env:PROGRAMDATA\Windows11FastLight\Rollback\snapshot-26H2.4.txt"
Get-Service -Name DiagTrack, SysMain, WSearch | Select-Object Name, Status, StartType
```

`DisplayVersion` should read **26H2.4**.

## Undo

```powershell
Set-Service -Name SysMain -StartupType Automatic
Set-Service -Name WSearch -StartupType Automatic
powercfg /h on
Set-ItemProperty -Path "HKLM:\SOFTWARE\Policies\Microsoft\Windows\DataCollection" -Name "AllowTelemetry" -Value 1
```

The 26H2.4 rollback snapshot at `%PROGRAMDATA%\Windows11FastLight\Rollback\snapshot-26H2.4.txt` records the original service start types, telemetry value and hibernation state for a precise restore.

## GoConsole Mode

A **full-screen, Xbox-style dashboard** for the update — GoConsole/GoStudios branded, like Steam Big Picture or Xbox dashboard mode. Built with **Microsoft Visual C++ (MSVC)** and native Win32, no external UI framework.

Tiles: **Install update**, **Verify**, **Undo changes**, **Version history**, **System status**, **Refresh**, **Select preset**, **Website**. Navigate with arrow keys / WASD / mouse, activate with Enter, cycle presets with the Select preset tile, toggle fullscreen with F11, exit with Esc. Install and undo ask for confirmation and require administrator rights.

```bat
cd goconsole
build.bat
```

`build.bat` calls `cl.exe` from Visual Studio Build Tools 2022 with the Windows 10.0.26100.0 SDK. Requires `Microsoft.VisualStudio.Component.VC.Tools.x86.x64`.

## FAQ

**Is it safe?** Yes — every change is a registry value or service start type, reversible, and a rollback snapshot is saved first. No system files are removed.

**Will it break Windows Update?** No. Windows Update services stay enabled.

**Does it work on Windows 10?** It targets Windows 11; some changes work on Windows 10 but are untested.

**Is this from Microsoft?** No. Community project by GoStudios, built on documented Windows 11 settings. Not affiliated with or endorsed by Microsoft.

## Based on

Microsoft's official Windows 11 page: <https://www.microsoft.com/en-us/software-download/windows11>

## License

MIT License — Copyright (c) 2026 GoStudios. Windows and Windows 11 are trademarks of Microsoft Corporation.
