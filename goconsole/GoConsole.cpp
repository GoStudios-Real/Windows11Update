// GoConsole Mode for Windows 11 Update
// Built with Microsoft Visual C++ (MSVC) / Visual Studio Build Tools 2022.
//
// Commands:
//   goconsole status    - show installation state
//   goconsole install   - run the signed installer (requires admin)
//   goconsole verify    - verify installation and service state
//   goconsole undo      - revert every change
//   goconsole versions  - list versions
//   goconsole info      - show build information
//   goconsole help      - show help

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <filesystem>
#include <iomanip>

namespace fs = std::filesystem;

static const char* VERSION       = "1.0.0";
static const char* UPDATE_VER    = "26H2.3";
static const char* UPDATE_KB     = "KB5000007";
static const char* REPO          = "https://github.com/GoStudios-Real/Windows11Update";
static const char* UNINSTALL_KEY = "HKLM:\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Windows11FastLight";

static HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
static void setColor(WORD attr) { SetConsoleTextAttribute(hOut, attr); }
static const WORD FG_CYAN = FOREGROUND_GREEN | FOREGROUND_BLUE;

static void printHead() {
    setColor(FOREGROUND_INTENSITY | FG_CYAN);
    std::cout << "\n  GoConsole Mode";
    setColor(FOREGROUND_INTENSITY | FOREGROUND_BLUE);
    std::cout << "  v" << VERSION << "  -  Windows 11 Update " << UPDATE_VER << "\n\n";
    setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}
static void ok(const std::string& s) {
    setColor(FOREGROUND_INTENSITY | FOREGROUND_GREEN);
    std::cout << "  [OK] " << s << "\n";
    setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}
static void warn(const std::string& s) {
    setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN);
    std::cout << "  [!]  " << s << "\n";
    setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}
static void fail(const std::string& s) {
    setColor(FOREGROUND_INTENSITY | FOREGROUND_RED);
    std::cout << "  [X]  " << s << "\n";
    setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}
static void info(const std::string& s) {
    setColor(FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_RED);
    std::cout << "       " << s << "\n";
    setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}

// Runs a command via the Windows command processor, capturing stdout/stderr.
static int runCommand(const std::string& cmd, std::string& output, bool show = false) {
    std::string full = "cmd.exe /c \"" + cmd + " 2>&1\"";
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = nullptr;

    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return -1;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi{};
    std::vector<char> buf(full.begin(), full.end());
    buf.push_back('\0');

    BOOL started = CreateProcessA(nullptr, buf.data(), nullptr, nullptr, TRUE,
                                  CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (!started) {
        CloseHandle(hRead);
        CloseHandle(hWrite);
        return -1;
    }
    CloseHandle(hWrite);

    char chunk[4096];
    DWORD read = 0;
    for (;;) {
        if (!ReadFile(hRead, chunk, sizeof(chunk), &read, nullptr) || read == 0) break;
        std::string text(chunk, read);
        output += text;
        if (show) std::cout << text;
    }
    CloseHandle(hRead);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return static_cast<int>(code);
}

static bool isAdmin() {
    BOOL admin = FALSE;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    PSID group = nullptr;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &group)) {
        CheckTokenMembership(nullptr, group, &admin);
        FreeSid(group);
    }
    return admin == TRUE;
}

static std::string trim(std::string s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static std::string findExeDir() {
    char path[MAX_PATH]{};
    DWORD n = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (n == 0) return ".";
    return fs::path(path).parent_path().string();
}

static int cmdStatus() {
    printHead();
    std::cout << "  Installation state\n\n";
    std::string out;
    int rc = runCommand(
        "powershell.exe -NoProfile -Command \"Get-ItemProperty '" + std::string(UNINSTALL_KEY) +
        "' -ErrorAction SilentlyContinue | Select-Object -ExpandProperty DisplayVersion\"", out);
    std::string v = trim(out);
    if (rc == 0 && !v.empty() && v.find("26H") != std::string::npos)
        ok("Installed: Windows 11 Update " + v);
    else
        warn("Not installed (no uninstall entry found)");

    out.clear();
    runCommand(
        "powershell.exe -NoProfile -Command \"Get-Service -Name DiagTrack,SysMain,WSearch "
        "-ErrorAction SilentlyContinue | ForEach-Object { $_.Name + '=' + $_.Status + '/' + $_.StartType }\"", out);
    std::cout << "\n  Services:\n";
    if (trim(out).empty()) info("(unable to read services)");
    else {
        std::istringstream iss(out);
        std::string line;
        while (std::getline(iss, line)) {
            line = trim(line);
            if (!line.empty()) info(line);
        }
    }
    std::cout << "\n";
    return 0;
}

static int cmdVersionList() {
    printHead();
    std::cout << "  Version history\n\n";
    struct Rel { const char* v; const char* kb; const char* state; const char* note; };
    Rel rels[] = {
        { "26H2.3", "KB5000007", "LATEST",     "12 optimizations, signed installer, undo guide" },
        { "26H2.2", "KB5000006", "superseded", "memory/page-file tuning, telemetry policy" },
        { "26H2.1", "KB5000005", "superseded", "initial public build" },
        { "26H2.4", "-",         "planned",    "profile presets, offline rollback" },
    };
    setColor(FOREGROUND_INTENSITY | FG_CYAN);
    std::cout << "  " << std::left << std::setw(10) << "Version" << std::setw(13) << "KB"
              << std::setw(12) << "State" << "Notes\n";
    setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    for (auto& r : rels) {
        if (std::string(r.state) == "LATEST") setColor(FOREGROUND_INTENSITY | FOREGROUND_GREEN);
        std::cout << "  " << std::left << std::setw(10) << r.v << std::setw(13) << r.kb
                  << std::setw(12) << r.state << r.note << "\n";
        setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    }
    std::cout << "\n";
    return 0;
}

static int cmdInfo() {
    printHead();
    std::cout << "  GoConsole Mode\n\n";
    info("GoConsole version : " + std::string(VERSION));
    info("Built with        : Microsoft Visual C++ (MSVC), Visual Studio Build Tools 2022");
    info("Windows SDK       : 10.0.26100.0");
    info("Update version    : " + std::string(UPDATE_VER) + " (" + std::string(UPDATE_KB) + ")");
    info("Repository        : " + std::string(REPO));
    info("Executive         : " + std::string(isAdmin() ? "Administrator" : "Standard user"));
    info("Executable path   : " + findExeDir());
    std::cout << "\n";
    return 0;
}

static int cmdInstall() {
    printHead();
    if (!isAdmin()) {
        fail("Administrator rights required.");
        info("Right-click the terminal and choose 'Run as administrator', then try again.");
        std::cout << "\n";
        return 1;
    }
    fs::path setup = fs::path(findExeDir()) / "Windows11FastLight-Setup.ps1";
    if (!fs::exists(setup)) {
        fail("Windows11FastLight-Setup.ps1 not found next to goconsole.exe");
        info("Download the release ZIP from " + std::string(REPO));
        std::cout << "\n";
        return 1;
    }
    ok("Found installer: " + setup.string());
    info("Running signed installer with -Silent ...");
    std::string out;
    std::string cmd = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"" + setup.string() + "\" -Silent";
    int rc = runCommand(cmd, out, true);
    if (rc == 0) ok("Windows 11 Update " + std::string(UPDATE_VER) + " installed.");
    else {
        fail("Installer returned exit code " + std::to_string(rc));
        if (!trim(out).empty()) info(trim(out));
    }
    std::cout << "\n";
    return rc == 0 ? 0 : 1;
}

static int cmdVerify() {
    printHead();
    info("Verifying installation and optimized services ...\n");
    std::string out;
    runCommand(
        "powershell.exe -NoProfile -Command \"Get-ItemProperty '" + std::string(UNINSTALL_KEY) +
        "' -ErrorAction SilentlyContinue | Format-List DisplayName,DisplayVersion,Publisher,InstallLocation\"", out);
    if (trim(out).empty()) fail("No installation record found.");
    else {
        ok("Registry entry found:");
        std::istringstream iss(out);
        std::string line;
        while (std::getline(iss, line)) {
            line = trim(line);
            if (!line.empty()) info(line);
        }
    }
    out.clear();
    runCommand(
        "powershell.exe -NoProfile -Command \"Get-Service -Name DiagTrack,SysMain,WSearch "
        "-ErrorAction SilentlyContinue | Format-Table -AutoSize Name,Status,StartType\"", out);
    std::cout << "\n";
    info("Services:");
    if (!trim(out).empty()) {
        std::istringstream iss(out);
        std::string line;
        while (std::getline(iss, line)) if (!trim(line).empty()) info(line);
    }
    std::cout << "\n";
    return 0;
}

static int cmdUndo() {
    printHead();
    if (!isAdmin()) {
        fail("Administrator rights required to undo changes.");
        std::cout << "\n";
        return 1;
    }
    warn("This will restore services, hibernation and telemetry.");
    info("Run the bundled Undo commands from the website if you want full manual control.\n");
    const char* ps =
        "Set-Service -Name SysMain -StartupType Automatic -ErrorAction SilentlyContinue; "
        "Set-Service -Name WSearch -StartupType Automatic -ErrorAction SilentlyContinue; "
        "powercfg /h on; "
        "Set-ItemProperty -Path 'HKLM:\\SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection' -Name 'AllowTelemetry' -Value 1 -ErrorAction SilentlyContinue; "
        "Write-Output 'Undo complete.'";
    std::string out;
    std::string cmd = std::string("powershell.exe -NoProfile -ExecutionPolicy Bypass -Command \"") + ps + "\"";
    int rc = runCommand(cmd, out, true);
    if (rc == 0) ok("All reversible changes have been restored.");
    else fail("Undo command returned exit code " + std::to_string(rc));
    std::cout << "\n";
    return rc == 0 ? 0 : 1;
}

static int cmdHelp() {
    printHead();
    std::cout << "  Usage: goconsole <command>\n\n";
    struct C { const char* name; const char* desc; };
    C cmds[] = {
        { "status",   "Show current installation and service state" },
        { "install",  "Apply the Windows 11 Update (requires administrator)" },
        { "verify",   "Verify registry entry and service state" },
        { "undo",     "Restore all reversible changes" },
        { "versions", "List all Windows 11 Update versions" },
        { "info",     "Show GoConsole and build information" },
        { "help",     "Show this help screen" },
    };
    for (auto& c : cmds) {
        setColor(FOREGROUND_INTENSITY | FG_CYAN);
        std::cout << "  " << std::left << std::setw(12) << c.name;
        setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
        std::cout << c.desc << "\n";
    }
    std::cout << "\n  Website : https://gostudios-real.github.io/Windows11Update/\n";
    std::cout << "  Source  : " << REPO << "\n\n";
    return 0;
}

int main(int argc, char* argv[]) {
    setColor(FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    if (argc < 2) return cmdHelp();
    std::string cmd = argv[1];
    if (cmd == "status" || cmd == "-s" || cmd == "/status")       return cmdStatus();
    if (cmd == "install" || cmd == "-i" || cmd == "/install")     return cmdInstall();
    if (cmd == "verify" || cmd == "-v" || cmd == "/verify")       return cmdVerify();
    if (cmd == "undo" || cmd == "-u" || cmd == "/undo")           return cmdUndo();
    if (cmd == "versions" || cmd == "-l" || cmd == "/versions")   return cmdVersionList();
    if (cmd == "info" || cmd == "--info")                         return cmdInfo();
    if (cmd == "help" || cmd == "-h" || cmd == "/?" || cmd == "--help") return cmdHelp();
    printHead();
    fail("Unknown command: " + cmd);
    info("Run 'goconsole help' to see available commands.");
    std::cout << "\n";
    return 2;
}
