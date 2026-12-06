# GoConsole Mode

A **full-screen, Xbox-style dashboard** for Windows 11 Update, built with Microsoft Visual C++ (MSVC) and native Win32 GDI. It is the GoStudios/GoConsole-branded counterpart to Steam Big Picture / Xbox dashboard mode — but for managing the Windows 11 optimization update.

- **Compiler:** Microsoft Visual C++ (MSVC) `cl.exe` 14.44
- **Toolset:** Visual Studio Build Tools 2022 (`v143`)
- **SDK:** Windows SDK 10.0.26100.0
- **Framework:** Native Win32 (no external UI framework)
- **Platform:** Windows x64, full-screen

## What it does

| Tile | Action |
|------|--------|
| **Install update** | Runs the signed installer with the selected preset (confirmation, requires admin) |
| **Verify** | Shows live registry entry and version from the installed update |
| **Undo changes** | Restores services, hibernation and telemetry (requires admin) |
| **Version history** | Lists 26H2.4, 26H2.3, 26H2.2 and 26H2.1 |
| **System status** | Live installation state, service status, privilege and toolchain |
| **Refresh** | Reloads the current system state (also refreshes every 30 s) |
| **Select preset** | Cycles Balanced / Performance / Privacy for the next install |
| **Website** | Opens the Windows 11 Update page in the browser |

The dashboard reads real system state through PowerShell (`-EncodedCommand`) and Win32 APIs. It never modifies the system without an explicit confirmation.

## Controls

| Input | Action |
|-------|--------|
| Arrow keys / WASD | Navigate the tile grid |
| Mouse click | Select a tile |
| Enter / Space | Activate focused tile; confirm dialog; re-run detail action |
| Esc / Backspace | Back from detail view; close dialog; exit from home |
| F5 | Refresh state |
| F11 | Toggle fullscreen |
| Alt+F4 | Quit |

## Build from source

Install the C++ compiler component if needed:

```bat
setup.exe modify --installPath "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools" ^
  --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64
```

Then run `build.bat`. Output: `bin\goconsole.exe`.

`build.bat` uses a response file so paths containing spaces are parsed correctly by `cl.exe`. You can also open `GoConsole.vcxproj` in Visual Studio and build **Release|x64**.

## Layout

Full-screen window with:
- Header: GoConsole Mode branding, page title, toolchain line, ADMIN/USER and version badges
- Hero card: "FAST / QUICK / LIGHT" with live install status and service states
- Seven navigation tiles with vector icons and a glowing focus ring (Xbox-style)
- Detail view for action results, version history and system status
- Confirmation dialog for install/undo (Cancel / Confirm)
- Footer with navigation hints, current status and build info

Colours: Xbox blue accents, GoStudios cyan and lime, dark navy gradient background.
