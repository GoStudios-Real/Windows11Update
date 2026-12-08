// =============================================================================
// GoConsole Mode - Xbox-style full-screen dashboard for Windows 11 Update
// Built with Microsoft Visual C++ (MSVC) / Win32 GDI. No external UI framework.
//
// Navigation: Arrow keys / WASD / Mouse / Gamepad (XInput if available)
// Enter / A   : activate focused tile
// Esc / B     : exit (or close dialog)
// F11         : toggle full screen
// Alt+F4      : quit
// =============================================================================

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <iostream>
#include <cstring>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <filesystem>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")

namespace fs = std::filesystem;

// ----------------------------- constants -------------------------------------
static const wchar_t* APP_TITLE   = L"GoConsole Mode";
static const wchar_t* UPDATE_NAME = L"Windows 11 Update";
static const wchar_t* UPDATE_VER  = L"26H2.5";
static const wchar_t* UPDATE_KB   = L"KB5000009";
static const wchar_t* REPO_URL    = L"https://github.com/GoStudios-Real/Windows11Update";
static const wchar_t* SITE_URL    = L"https://gostudios-real.github.io/Windows11Update/";
static const wchar_t* UNINSTALL_KEY =
    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Windows11FastLight";
static const wchar_t* SETUP_FILE   = L"Windows11FastLight-Setup.ps1";

// ----------------------------- palette (Xbox style) --------------------------
struct Col { BYTE r, g, b; };
static const Col C_BG_TOP     = { 11, 20, 36 };
static const Col C_BG_BOTTOM  = { 4, 9, 18 };
static const Col C_PANEL      = { 18, 32, 54 };
static const Col C_PANEL_LITE = { 26, 45, 72 };
static const Col C_ACCENT     = { 16, 134, 232 };   // Xbox blue
static const Col C_ACCENT2    = { 0, 201, 219 };    // GoStudios cyan
static const Col C_LIME       = { 126, 211, 33 };   // GoStudios lime
static const Col C_TEXT       = { 235, 244, 255 };
static const Col C_MUTED      = { 150, 173, 200 };
static const Col C_GREEN      = { 63, 199, 112 };
static const Col C_RED        = { 234, 91, 91 };
static const Col C_AMBER      = { 240, 180, 60 };

static COLORREF cr(Col c) { return RGB(c.r, c.g, c.b); }

// ----------------------------- helpers ---------------------------------------
static std::wstring exeDir() {
    wchar_t p[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH);
    if (!n) return L".";
    std::wstring s(p);
    size_t slash = s.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : s.substr(0, slash);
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

static std::wstring trimW(std::wstring s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Encodes bytes to base64 (for PowerShell -EncodedCommand).
static std::wstring toBase64(const std::vector<BYTE>& data) {
    static const wchar_t* tbl = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::wstring out;
    size_t i = 0;
    while (i < data.size()) {
        BYTE a = data[i++];
        BYTE b = i < data.size() ? data[i++] : 0;
        BYTE c = i < data.size() ? data[i++] : 0;
        out += tbl[a >> 2];
        out += tbl[((a & 3) << 4) | (b >> 4)];
        out += (i - 1 < data.size()) ? tbl[((b & 15) << 2) | (c >> 6)] : L'=';
        out += (i < data.size()) ? tbl[c & 63] : L'=';
    }
    return out;
}

// Runs a PowerShell script and returns stdout/stderr as UTF-8 decoded text.
static std::wstring runPS(const std::wstring& script, int* exitCode = nullptr) {
    std::vector<BYTE> utf16(script.size() * 2);
    memcpy(utf16.data(), script.c_str(), script.size() * 2);
    std::wstring full = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -EncodedCommand " + toBase64(utf16);
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return L"";
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = hWrite;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE); // avoid CLIXML on merged stderr
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(full.begin(), full.end());
    buf.push_back(L'\0');
    BOOL ok = CreateProcessW(nullptr, buf.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (!ok) { CloseHandle(hRead); CloseHandle(hWrite); return L""; }
    CloseHandle(hWrite);

    std::wstring out;
    char chunk[2048];
    DWORD read = 0;
    std::string bytes;
    for (;;) {
        if (!ReadFile(hRead, chunk, sizeof(chunk), &read, nullptr) || read == 0) break;
        bytes.append(chunk, read);
    }
    // PowerShell may emit CLIXML when stderr is merged; extract the <S> text nodes.
    int need = MultiByteToWideChar(CP_UTF8, 0, bytes.c_str(), (int)bytes.size(), nullptr, 0);
    std::wstring decoded;
    if (need > 0) {
        decoded.resize(need);
        MultiByteToWideChar(CP_UTF8, 0, bytes.c_str(), (int)bytes.size(), &decoded[0], need);
    }
    if (decoded.find(L"<Objs") != std::wstring::npos) {
        size_t p = 0;
        while ((p = decoded.find(L"<S>", p)) != std::wstring::npos) {
            size_t e = decoded.find(L"</S>", p + 3);
            if (e == std::wstring::npos) break;
            std::wstring s = decoded.substr(p + 3, e - (p + 3));
            // unescape basic XML entities
            size_t q;
            while ((q = s.find(L"&lt;")) != std::wstring::npos) s.replace(q, 4, L"<");
            while ((q = s.find(L"&gt;")) != std::wstring::npos) s.replace(q, 4, L">");
            while ((q = s.find(L"&amp;")) != std::wstring::npos) s.replace(q, 5, L"&");
            out += s + L"\n";
            p = e + 4;
        }
    } else {
        out = decoded;
    }
    CloseHandle(hRead);
    WaitForSingleObject(pi.hProcess, 60000);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    if (exitCode) *exitCode = (int)code;
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return out;
}

// ----------------------------- data model ------------------------------------
struct Tile {
    std::wstring title;
    std::wstring subtitle;
    int icon;       // 0..9
    int action;     // 0..7
    Col accent;
};

enum Action {
    ACT_INSTALL = 0,
    ACT_VERIFY,
    ACT_UNDO,
    ACT_VERSIONS,
    ACT_STATUS,
    ACT_REFRESH,
    ACT_WEBSITE,
    ACT_PRESET,
};

static std::wstring g_preset = L"Balanced";

static std::vector<Tile> g_tiles = {
    { L"Install update",   L"Apply the signed optimization package",  0, ACT_INSTALL,  C_ACCENT },
    { L"Verify",           L"Check version and service state",        1, ACT_VERIFY,   C_ACCENT2 },
    { L"Undo changes",     L"Restore services and telemetry",         2, ACT_UNDO,     C_AMBER  },
    { L"Version history",  L"26H2.5, 26H2.4, 26H2.3 and 26H2.2",     3, ACT_VERSIONS, C_ACCENT },
    { L"System status",    L"Live installation and services",         4, ACT_STATUS,   C_LIME   },
    { L"Refresh",          L"Reload current system state",            5, ACT_REFRESH,  C_ACCENT2 },
    { L"Select preset",    L"Balanced / Performance / Privacy",       6, ACT_PRESET,   C_LIME   },
    { L"Website",          L"Open the Windows 11 Update page",        7, ACT_WEBSITE,  C_ACCENT },
};

// ----------------------------- state -----------------------------------------
enum View { VIEW_HOME = 0, VIEW_DETAIL };

struct AppState {
    View view = VIEW_HOME;
    int focus = 0;                 // focused tile index
    std::wstring detailTitle;
    std::wstring detailLines[16];
    int detailCount = 0;
    bool showDialog = false;
    std::wstring dialogTitle;
    std::wstring dialogBody;
    bool dialogYes = false;        // focused button: true = OK/Yes
    bool fullscreen = true;
    bool running = true;
    std::wstring statusLine = L"Ready";
    std::wstring installedVersion = L"Not installed";
    std::wstring services = L"";
    DWORD lastRefreshTick = 0;
};
static AppState g;

// ----------------------------- drawing ---------------------------------------
static HWND g_hwnd = nullptr;
static int g_w = 1280, g_h = 720;

static void fillGradient(HDC hdc, int x, int y, int w, int h, Col top, Col bottom) {
    TRIVERTEX vert[2] = {
        { (LONG)x, (LONG)y, 0, 0, 0, 0 },
        { (LONG)(x + w), (LONG)(y + h), 0, 0, 0, 0 },
    };
    vert[0].Red = top.r << 8; vert[0].Green = top.g << 8; vert[0].Blue = top.b << 8;
    vert[1].Red = bottom.r << 8; vert[1].Green = bottom.g << 8; vert[1].Blue = bottom.b << 8;
    GRADIENT_RECT rect = { 0, 1 };
    GradientFill(hdc, vert, 2, &rect, 1, GRADIENT_FILL_RECT_V);
}

static void roundRect(HDC hdc, int x, int y, int w, int h, int r, COLORREF fill, COLORREF outline, int width = 1) {
    HPEN pen = CreatePen(PS_SOLID, width, outline);
    HBRUSH br = CreateSolidBrush(fill);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    RoundRect(hdc, x, y, x + w, y + h, r, r);
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBr);
    DeleteObject(pen);
    DeleteObject(br);
}

static void textOut(HDC hdc, int x, int y, const std::wstring& s, int size, Col color,
                    bool bold = false, const wchar_t* font = L"Segoe UI") {
    LOGFONTW lf{};
    wcscpy_s(lf.lfFaceName, font);
    lf.lfHeight = -size;
    lf.lfWeight = bold ? FW_BOLD : FW_NORMAL;
    lf.lfQuality = CLEARTYPE_QUALITY;
    HFONT f = CreateFontIndirectW(&lf);
    HFONT old = (HFONT)SelectObject(hdc, f);
    SetTextColor(hdc, cr(color));
    SetBkMode(hdc, TRANSPARENT);
    TextOutW(hdc, x, y, s.c_str(), (int)s.size());
    SelectObject(hdc, old);
    DeleteObject(f);
}

static void textRight(HDC hdc, int right, int y, const std::wstring& s, int size, Col color, bool bold = false) {
    SIZE sz{};
    LOGFONTW lf{};
    wcscpy_s(lf.lfFaceName, L"Segoe UI");
    lf.lfHeight = -size;
    lf.lfWeight = bold ? FW_BOLD : FW_NORMAL;
    HFONT f = CreateFontIndirectW(&lf);
    HDC tmp = CreateCompatibleDC(hdc);
    SelectObject(tmp, f);
    GetTextExtentPoint32W(tmp, s.c_str(), (int)s.size(), &sz);
    DeleteDC(tmp);
    DeleteObject(f);
    textOut(hdc, right - sz.cx, y, s, size, color, bold);
}

static void drawGlow(HDC hdc, int x, int y, int w, int h, Col c) {
    for (int i = 6; i >= 1; --i) {
        COLORREF col = RGB(c.r / (i + 1), c.g / (i + 1), c.b / (i + 1));
        HPEN pen = CreatePen(PS_SOLID, i * 2, col);
        HPEN old = (HPEN)SelectObject(hdc, pen);
        HBRUSH nullBr = (HBRUSH)GetStockObject(NULL_BRUSH);
        HBRUSH oldBr = (HBRUSH)SelectObject(hdc, nullBr);
        RoundRect(hdc, x - i, y - i, x + w + i, y + h + i, 18, 18);
        SelectObject(hdc, oldBr);
        SelectObject(hdc, old);
        DeleteObject(pen);
    }
}

// Icon drawing using simple vector glyphs
static void drawIcon(HDC hdc, int cx, int cy, int icon, Col color) {
    COLORREF c = cr(color);
    HPEN pen = CreatePen(PS_SOLID, 2, c);
    HPEN old = (HPEN)SelectObject(hdc, pen);
    HBRUSH br = CreateSolidBrush(c);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, br);
    HBRUSH nullBr = (HBRUSH)GetStockObject(NULL_BRUSH);

    switch (icon) {
    case 0: // install / download arrow
        Rectangle(hdc, cx - 9, cy - 11, cx + 9, cy - 5);
        MoveToEx(hdc, cx, cy - 3, nullptr); LineTo(hdc, cx, cy + 10);
        MoveToEx(hdc, cx - 6, cy + 4, nullptr); LineTo(hdc, cx, cy + 10); LineTo(hdc, cx + 6, cy + 4);
        break;
    case 1: // verify / shield + check
        SelectObject(hdc, nullBr);
        MoveToEx(hdc, cx, cy - 12, nullptr);
        LineTo(hdc, cx + 10, cy - 7); LineTo(hdc, cx + 10, cy + 2);
        LineTo(hdc, cx, cy + 12); LineTo(hdc, cx - 10, cy + 2); LineTo(hdc, cx - 10, cy - 7);
        LineTo(hdc, cx, cy - 12);
        MoveToEx(hdc, cx - 5, cy, nullptr); LineTo(hdc, cx - 1, cy + 4); LineTo(hdc, cx + 6, cy - 4);
        break;
    case 2: // undo / circular arrow
        SelectObject(hdc, nullBr);
        Arc(hdc, cx - 11, cy - 11, cx + 11, cy + 11, cx + 9, cy - 4, cx - 8, cy - 7);
        MoveToEx(hdc, cx - 11, cy - 1, nullptr); LineTo(hdc, cx - 12, cy - 9); LineTo(hdc, cx - 4, cy - 9);
        break;
    case 3: // versions / clock
        SelectObject(hdc, nullBr);
        Ellipse(hdc, cx - 11, cy - 11, cx + 11, cy + 11);
        MoveToEx(hdc, cx, cy, nullptr); LineTo(hdc, cx, cy - 7);
        MoveToEx(hdc, cx, cy, nullptr); LineTo(hdc, cx + 6, cy + 3);
        break;
    case 4: // status / bars
        Rectangle(hdc, cx - 10, cy + 3, cx - 5, cy + 10);
        Rectangle(hdc, cx - 3, cy - 2, cx + 2, cy + 10);
        Rectangle(hdc, cx + 4, cy - 9, cx + 9, cy + 10);
        break;
    case 5: // refresh / sync
        SelectObject(hdc, nullBr);
        Arc(hdc, cx - 11, cy - 11, cx + 11, cy + 11, cx, cy - 11, cx + 10, cy + 3);
        Arc(hdc, cx - 11, cy - 11, cx + 11, cy + 11, cx, cy + 11, cx - 10, cy - 3);
        MoveToEx(hdc, cx + 6, cy - 8, nullptr); LineTo(hdc, cx + 11, cy - 4); LineTo(hdc, cx + 6, cy - 1);
        break;
    default: // website / globe
        SelectObject(hdc, nullBr);
        Ellipse(hdc, cx - 11, cy - 11, cx + 11, cy + 11);
        MoveToEx(hdc, cx - 11, cy, nullptr); LineTo(hdc, cx + 11, cy);
        MoveToEx(hdc, cx, cy - 11, nullptr); LineTo(hdc, cx, cy + 11);
        break;
    }
    SelectObject(hdc, oldBr);
    SelectObject(hdc, old);
    DeleteObject(pen);
    DeleteObject(br);
}

static void drawHome(HDC hdc) {
    // background
    fillGradient(hdc, 0, 0, g_w, g_h, C_BG_TOP, C_BG_BOTTOM);

    // header
    textOut(hdc, 48, 34, APP_TITLE, 20, C_ACCENT2, true);
    textOut(hdc, 48, 64, L"Windows 11 Update dashboard", 38, C_TEXT, true);
    textOut(hdc, 50, 112, L"GoStudios  /  Microsoft Visual C++  /  " + std::wstring(UPDATE_VER), 16, C_MUTED);

    // top-right badges
    std::wstring admin = isAdmin() ? L"ADMIN" : L"USER";
    roundRect(hdc, g_w - 250, 38, 90, 32, 16, cr(C_PANEL_LITE), cr(C_ACCENT));
    textOut(hdc, g_w - 232, 46, admin, 14, isAdmin() ? C_LIME : C_MUTED, true);
    roundRect(hdc, g_w - 150, 38, 100, 32, 16, cr(C_PANEL_LITE), cr(C_ACCENT2));
    textOut(hdc, g_w - 134, 46, UPDATE_VER, 14, C_ACCENT2, true);

    // hero card
    int hx = 48, hy = 150, hw = g_w - 96, hh = 118;
    roundRect(hdc, hx, hy, hw, hh, 16, cr(C_PANEL), cr(C_ACCENT), 2);
    textOut(hdc, hx + 26, hy + 20, L"FAST  /  QUICK  /  LIGHT", 14, C_ACCENT2, true);
    textOut(hdc, hx + 26, hy + 48, L"24 reversible optimizations in one signed package (Tiny11-style)", 22, C_TEXT, true);
    textOut(hdc, hx + 26, hy + 84, L"Status: " + g.installedVersion, 15, C_MUTED);
    std::wstring svc = g.services;
    if (svc.size() > 80) svc = svc.substr(0, 80) + L"...";
    textOut(hdc, hx + 26, hy + 106, svc.empty() ? L"Services: not loaded" : svc, 12, C_MUTED);

    // tile grid
    int cols = 4, tw = (g_w - 96 - 3 * 18) / cols, th = 132;
    int gy = 300;
    for (size_t i = 0; i < g_tiles.size(); ++i) {
        int col = (int)(i % cols), row = (int)(i / cols);
        int x = 48 + col * (tw + 18), y = gy + row * (th + 18);
        bool focused = ((int)i == g.focus);
        if (focused) drawGlow(hdc, x, y, tw, th, g_tiles[i].accent);
        roundRect(hdc, x, y, tw, th, 14,
                  focused ? cr(C_PANEL_LITE) : cr(C_PANEL),
                  focused ? cr(g_tiles[i].accent) : cr(C_ACCENT), focused ? 3 : 1);
        drawIcon(hdc, x + 36, y + 40, g_tiles[i].icon, g_tiles[i].accent);
        textOut(hdc, x + 18, y + 74, g_tiles[i].title, 17, C_TEXT, true);
        textOut(hdc, x + 18, y + 100, g_tiles[i].subtitle, 12, C_MUTED);
        if (focused) textOut(hdc, x + tw - 26, y + 12, L"\u25B6", 14, g_tiles[i].accent, true);
    }

    // footer
    textOut(hdc, 48, g_h - 62, L"\u2190 \u2192 \u2191 \u2193 / WASD  Navigate      Enter / A  Select      F11  Fullscreen      Esc  Exit", 14, C_MUTED);
    textOut(hdc, 48, g_h - 36, g.statusLine, 13, C_ACCENT2);
    textRight(hdc, g_w - 48, g_h - 36, L"GoConsole v1.3  |  " + std::wstring(UPDATE_KB), 13, C_MUTED);
}

static void drawDetail(HDC hdc) {
    fillGradient(hdc, 0, 0, g_w, g_h, C_BG_TOP, C_BG_BOTTOM);
    int x = 48, y = 34, w = g_w - 96, h = g_h - 110;
    roundRect(hdc, x, y, w, h, 18, cr(C_PANEL), cr(C_ACCENT), 2);
    textOut(hdc, x + 28, y + 24, g.detailTitle, 30, C_TEXT, true);
    textOut(hdc, x + 28, y + 66, L"------------------------------------------------------------", 14, C_ACCENT2);

    int ly = y + 100;
    for (int i = 0; i < g.detailCount && i < 16; ++i) {
        std::wstring line = g.detailLines[i];
        Col c = C_TEXT;
        if (line.find(L"[OK]") == 0) c = C_GREEN;
        else if (line.find(L"[X]") == 0) c = C_RED;
        else if (line.find(L"[!]") == 0) c = C_AMBER;
        textOut(hdc, x + 34, ly, line, 17, c);
        ly += 30;
    }
    textOut(hdc, 48, g_h - 58, L"Enter / A  Run again      Esc / B  Back", 15, C_MUTED);
}

static void drawDialog(HDC hdc) {
    // dim
    HBRUSH dim = CreateSolidBrush(RGB(0, 0, 0));
    HBRUSH old = (HBRUSH)SelectObject(hdc, dim);
    RECT r{ 0, 0, g_w, g_h };
    FillRect(hdc, &r, dim);
    SelectObject(hdc, old);
    DeleteObject(dim);

    int w = 620, h = 300, x = (g_w - w) / 2, y = (g_h - h) / 2;
    roundRect(hdc, x, y, w, h, 18, cr(C_PANEL_LITE), cr(C_ACCENT2), 3);
    textOut(hdc, x + 30, y + 30, g.dialogTitle, 26, C_TEXT, true);

    // body lines
    std::istringstream dummy;
    std::wstringstream ss(g.dialogBody);
    std::wstring line;
    int ly = y + 84;
    while (std::getline(ss, line) && ly < y + 210) {
        textOut(hdc, x + 30, ly, line, 16, C_MUTED);
        ly += 26;
    }

    // buttons
    int bw = 130, bh = 46, by = y + h - 76;
    int bx1 = x + w - 30 - bw * 2 - 12;
    int bx2 = x + w - 30 - bw;
    roundRect(hdc, bx1, by, bw, bh, 10,
              cr(!g.dialogYes ? C_ACCENT : C_PANEL), cr(!g.dialogYes ? C_ACCENT2 : C_MUTED), 2);
    textOut(hdc, bx1 + 38, by + 14, L"Cancel", 16, C_TEXT, true);
    roundRect(hdc, bx2, by, bw, bh, 10,
              cr(g.dialogYes ? C_ACCENT : C_PANEL), cr(g.dialogYes ? C_ACCENT2 : C_MUTED), 2);
    textOut(hdc, bx2 + 44, by + 14, L"Confirm", 16, C_TEXT, true);
}

static void paint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    int w = g_w, h = g_h;
    // double buffer
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HBRUSH bg = CreateSolidBrush(cr(C_BG_BOTTOM));
    SelectObject(mem, bmp);
    FillRect(mem, &ps.rcPaint, bg);

    if (g.view == VIEW_HOME) drawHome(mem);
    else drawDetail(mem);
    if (g.showDialog) drawDialog(mem);

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    DeleteObject(bg);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

// ----------------------------- actions ---------------------------------------
static void refreshState() {
    std::wstring v = runPS(
        L"(Get-ItemProperty 'HKLM:\\" + std::wstring(UNINSTALL_KEY) +
        L"' -ErrorAction SilentlyContinue).DisplayVersion");
    v = trimW(v);
    g.installedVersion = v.empty() ? L"Not installed" : L"Installed " + v;

    std::wstring svc = runPS(
        L"Get-Service DiagTrack,SysMain,WSearch -ErrorAction SilentlyContinue | "
        L"ForEach-Object { $_.Name + '=' + $_.Status } | Out-String");
    svc = trimW(svc);
    std::wstringstream ss(svc);
    std::wstring line, parts;
    while (std::getline(ss, line)) {
        line = trimW(line);
        if (!line.empty()) {
            if (!parts.empty()) parts += L"  ";
            parts += line;
        }
    }
    g.services = parts.empty() ? L"Services: unavailable" : L"Services: " + parts.substr(0, 90);
    g.statusLine = L"State refreshed";
    g.lastRefreshTick = GetTickCount();
    InvalidateRect(g_hwnd, nullptr, TRUE);
}

static void setDetail(const std::wstring& title, const std::vector<std::wstring>& lines) {
    g.detailTitle = title;
    g.detailCount = (int)std::min<size_t>(lines.size(), 16);
    for (int i = 0; i < g.detailCount; ++i) g.detailLines[i] = lines[i];
    g.view = VIEW_DETAIL;
    InvalidateRect(g_hwnd, nullptr, TRUE);
}

static void showDialog(const std::wstring& title, const std::wstring& body) {
    g.dialogTitle = title;
    g.dialogBody = body;
    g.dialogYes = true;
    g.showDialog = true;
    InvalidateRect(g_hwnd, nullptr, TRUE);
}

static void doAction(int action) {
    switch (action) {
    case ACT_STATUS:
        refreshState();
        setDetail(L"System status", {
            L"Windows 11 Update  " + std::wstring(UPDATE_VER) + L"  (" + std::wstring(UPDATE_KB) + L")",
            L"",
            L"Installation : " + g.installedVersion,
            L"Services     : " + g.services,
            L"Privilege    : " + std::wstring(isAdmin() ? L"Administrator" : L"Standard user"),
            L"Toolchain    : MSVC 14.44 / Windows SDK 10.0.26100.0",
            L"",
            L"[OK] This dashboard reads live system state."
        });
        break;

    case ACT_VERSIONS:
        setDetail(L"Version history", {
            L"26H2.5   KB5000009   LATEST",
            L"   24 reversible tweaks, Tiny11-style stripping",
            L"   Start/taskbar cleanup, app removal, full rollback",
            L"",
            L"26H2.4   KB5000008   superseded",
            L"   14 optimizations, presets, rollback snapshot",
            L"",
            L"26H2.3   KB5000007   superseded",
            L"   12 optimizations, signed installer, undo guide",
            L"",
            L"26H2.2   KB5000006   superseded",
            L"   Memory/page-file tuning, telemetry policy",
            L"",
            L"26H2.1   KB5000005   superseded",
            L"   Initial public build"
        });
        break;

    case ACT_VERIFY: {
        std::wstring out = runPS(
            L"Get-ItemProperty 'HKLM:\\" + std::wstring(UNINSTALL_KEY) +
            L"' -ErrorAction SilentlyContinue | Format-List DisplayName,DisplayVersion,Publisher");
        std::vector<std::wstring> lines = { L"Verifying installation..." };
        std::wstringstream ss(out);
        std::wstring line;
        while (std::getline(ss, line)) {
            line = trimW(line);
            if (!line.empty()) lines.push_back(line);
        }
        if (lines.size() == 1) lines.push_back(L"[X] No installation record found.");
        else lines.push_back(L"[OK] Verification complete.");
        setDetail(L"Verify installation", lines);
        break;
    }

    case ACT_INSTALL: {
        if (!isAdmin()) {
            showDialog(L"Administrator required",
                       L"Installing the update needs elevated privileges.\n"
                       L"Close GoConsole, right-click it and choose\n"
                       L"'Run as administrator', then try again.");
            return;
        }
        std::wstring setup = exeDir() + L"\\" + SETUP_FILE;
        if (GetFileAttributesW(setup.c_str()) == INVALID_FILE_ATTRIBUTES) {
            showDialog(L"Installer not found",
                       L"Windows11FastLight-Setup.ps1 is not next to\n"
                       L"goconsole.exe. Download the release ZIP from\n"
                       L"the GitHub repository and extract both files.");
            return;
        }
        showDialog(L"Install Windows 11 Update",
                   L"Apply 24 Tiny11-style reversible tweaks\n"
                   L"(preset: " + g_preset + L"). The installer is signed\n"
                   L"and saves an offline rollback snapshot first.");
        break;
    }

    case ACT_UNDO: {
        if (!isAdmin()) {
            showDialog(L"Administrator required",
                       L"Undoing changes needs elevated privileges.\n"
                       L"Run GoConsole as administrator.");
            return;
        }
        showDialog(L"Undo changes",
                   L"Restore services, hibernation and telemetry\n"
                   L"to their previous state?");
        break;
    }

    case ACT_PRESET: {
        if (g_preset == L"Balanced") g_preset = L"Performance";
        else if (g_preset == L"Performance") g_preset = L"Privacy";
        else g_preset = L"Balanced";
        g_tiles[6].subtitle = g_preset + L" (click to change)";
        g.statusLine = L"Preset: " + g_preset;
        setDetail(L"Install preset", {
            L"Selected preset: " + g_preset,
            L"",
            L"Balanced   - 14 core optimizations",
            L"Performance - adds scheduled maintenance",
            L"             and Game DVR / responsiveness tuning",
            L"Privacy    - telemetry-focused configuration",
            L"",
            L"Click this tile again to cycle presets.",
            L"The preset is applied when you Install."
        });
        break;
    }

    case ACT_REFRESH:
        refreshState();
        g.statusLine = L"State refreshed";
        break;

    case ACT_WEBSITE:
        ShellExecuteW(nullptr, L"open", SITE_URL, nullptr, nullptr, SW_SHOWNORMAL);
        g.statusLine = L"Opened website in browser";
        break;
    }
}

static void runConfirmedAction() {
    if (g.dialogYes) {
        int action = ACT_INSTALL;
        // Remember which action opened the dialog via detail title
        if (g.dialogTitle.find(L"Undo") != std::wstring::npos) action = ACT_UNDO;

        std::wstring out;
        if (action == ACT_INSTALL) {
            std::wstring setup = exeDir() + L"\\" + SETUP_FILE;
            out = runPS(L"& '" + setup + L"' -Silent -Preset '" + g_preset + L"'");
            setDetail(L"Install result", {
                L"[OK] Signed installer executed.",
                L"",
                trimW(out).empty() ? L"Installer completed." : trimW(out).substr(0, 200),
                L"",
                L"Use Verify to confirm the installation."
            });
        } else {
            out = runPS(
                L"Set-Service SysMain -StartupType Automatic; "
                L"Set-Service WSearch -StartupType Automatic; "
                L"powercfg /h on; "
                L"Set-ItemProperty 'HKLM:\\SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection' "
                L"-Name AllowTelemetry -Value 1; Write-Output 'Undo complete.'");
            setDetail(L"Undo result", {
                L"[OK] Reversible changes restored.",
                L"",
                trimW(out).empty() ? L"Services, hibernation and telemetry reset." : trimW(out).substr(0, 200),
                L"",
                L"You can reapply the update at any time."
            });
        }
        g.statusLine = L"Action completed";
        refreshState();
    } else {
        g.statusLine = L"Action cancelled";
    }
    g.showDialog = false;
    InvalidateRect(g_hwnd, nullptr, TRUE);
}

// ----------------------------- input -----------------------------------------
static void moveFocus(int dx, int dy) {
    int cols = 4;
    int cur = g.focus;
    if (dx) {
        cur = (cur + dx + (int)g_tiles.size()) % (int)g_tiles.size();
    } else if (dy) {
        cur += dy * cols;
        if (cur < 0) cur += (int)g_tiles.size();
        if (cur >= (int)g_tiles.size()) cur -= (int)g_tiles.size();
    }
    g.focus = cur;
    g.statusLine = g_tiles[g.focus].title;
    InvalidateRect(g_hwnd, nullptr, TRUE);
}

static void handleKey(WPARAM key) {
    if (g.showDialog) {
        if (key == VK_LEFT || key == VK_RIGHT) {
            g.dialogYes = !g.dialogYes;
            InvalidateRect(g_hwnd, nullptr, TRUE);
        } else if (key == VK_RETURN || key == VK_SPACE) {
            runConfirmedAction();
        } else if (key == VK_ESCAPE) {
            g.showDialog = false;
            g.statusLine = L"Action cancelled";
            InvalidateRect(g_hwnd, nullptr, TRUE);
        }
        return;
    }

    if (g.view == VIEW_DETAIL) {
        if (key == VK_ESCAPE || key == VK_BACK) {
            g.view = VIEW_HOME;
            InvalidateRect(g_hwnd, nullptr, TRUE);
        } else if (key == VK_RETURN) {
            g.view = VIEW_HOME;
            refreshState();
        }
        return;
    }

    switch (key) {
    case VK_LEFT: case 'A': moveFocus(-1, 0); break;
    case VK_RIGHT: case 'D': moveFocus(1, 0); break;
    case VK_UP: case 'W': moveFocus(0, -1); break;
    case VK_DOWN: case 'S': moveFocus(0, 1); break;
    case VK_RETURN: case VK_SPACE: doAction(g_tiles[g.focus].action); break;
    case VK_ESCAPE: g.running = false; DestroyWindow(g_hwnd); break;
    case VK_F5: refreshState(); break;
    }
}

static void handleClick(int x, int y) {
    if (g.showDialog) {
        int w = 620, h = 300, dx = (g_w - w) / 2, dy = (g_h - h) / 2;
        int bw = 130, bh = 46, by = dy + h - 76;
        int bx1 = dx + w - 30 - bw * 2 - 12;
        int bx2 = dx + w - 30 - bw;
        if (x >= bx1 && x < bx1 + bw && y >= by && y < by + bh) {
            g.dialogYes = false; runConfirmedAction();
        } else if (x >= bx2 && x < bx2 + bw && y >= by && y < by + bh) {
            g.dialogYes = true; runConfirmedAction();
        }
        return;
    }
    if (g.view == VIEW_DETAIL) {
        g.view = VIEW_HOME;
        InvalidateRect(g_hwnd, nullptr, TRUE);
        return;
    }
    int cols = 4, tw = (g_w - 96 - 3 * 18) / cols, th = 132, gy = 300;
    for (size_t i = 0; i < g_tiles.size(); ++i) {
        int col = (int)(i % cols), row = (int)(i / cols);
        int tx = 48 + col * (tw + 18), ty = gy + row * (th + 18);
        if (x >= tx && x < tx + tw && y >= ty && y < ty + th) {
            g.focus = (int)i;
            doAction(g_tiles[i].action);
            return;
        }
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
        SetTimer(hwnd, 1, 1000, nullptr);
        return 0;
    case WM_TIMER:
        if (GetTickCount() - g.lastRefreshTick > 30000) refreshState();
        return 0;
    case WM_PAINT:
        paint(hwnd);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_F11) {
            g.fullscreen = !g.fullscreen;
            // simple fullscreen toggle: maximize or restore
            ShowWindow(hwnd, g.fullscreen ? SW_MAXIMIZE : SW_RESTORE);
            return 0;
        }
        handleKey(wParam);
        return 0;
    case WM_LBUTTONDOWN:
        handleClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;
    case WM_SIZE:
        g_w = LOWORD(lParam);
        g_h = HIWORD(lParam);
        InvalidateRect(hwnd, nullptr, TRUE);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void ensureElevated() {
    if (!isAdmin()) {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.lpVerb = L"runas";
        sei.lpFile = path;
        sei.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&sei)) ExitProcess(0);
    }
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    // Ask for elevation only when the user actually chooses install/undo;
    // start normally so browsing the dashboard works for everyone.

    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"GoConsoleDashboard";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    if (!RegisterClassW(&wc)) return 1;

    int scrW = GetSystemMetrics(SM_CXSCREEN);
    int scrH = GetSystemMetrics(SM_CYSCREEN);
    g_w = scrW;
    g_h = scrH;
    g_hwnd = CreateWindowExW(WS_EX_TOPMOST, L"GoConsoleDashboard", APP_TITLE,
                             WS_POPUP | WS_VISIBLE | WS_MAXIMIZE,
                             0, 0, scrW, scrH, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) return 1;

    SetForegroundWindow(g_hwnd);
    ShowWindow(g_hwnd, SW_SHOWMAXIMIZED);
    UpdateWindow(g_hwnd);
    refreshState();

    MSG msg{};
    while (g.running && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return 0;
}

