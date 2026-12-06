# GoConsole Mode

A command-line interface for **Windows 11 Update**, built with Microsoft tools:

- **Compiler:** Microsoft Visual C++ (MSVC) `cl.exe` 14.44
- **Toolset:** Visual Studio Build Tools 2022 (`v143`)
- **SDK:** Windows SDK 10.0.26100.0
- **Language:** C++17, x64

## Commands

| Command | Description |
|---------|-------------|
| `goconsole status` | Show installation state and service status |
| `goconsole install` | Run the signed installer (requires administrator) |
| `goconsole verify` | Verify the uninstall registry entry and services |
| `goconsole undo` | Restore all reversible changes |
| `goconsole versions` | List all versions with KB numbers and status |
| `goconsole info` | Show GoConsole version and build toolchain |
| `goconsole help` | Show the help screen |

Short forms: `-s`, `-i`, `-v`, `-u`, `-l`, `-h`, `/?`.

## Usage

Put `goconsole.exe` and `Windows11FastLight-Setup.ps1` in the same directory:

```bat
goconsole status
goconsole verify
goconsole versions
```

`install` and `undo` require administrator rights, checked via the Win32 `CheckTokenMembership` API.

## Building from source

Install the C++ compiler component if needed:

```bat
setup.exe modify --installPath "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools" ^
  --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64
```

Then run `build.bat`. Output: `bin\goconsole.exe`.

`build.bat` uses a response file so paths containing spaces are parsed correctly by `cl.exe`.

## Implementation notes

- Win32 `CreateProcessA` + anonymous pipes run PowerShell commands and capture output.
- `CheckTokenMembership` performs the administrator check.
- `GetModuleFileNameA` locates the installer next to the executable.
- Console output uses `SetConsoleTextAttribute`.
- `install` calls `Windows11FastLight-Setup.ps1 -Silent`; the CLI never modifies the system directly.
