#include "app.h"
#include <shellapi.h>
#include <windowsx.h>
#include <cstdlib>

namespace {

constexpr UINT TrayEvent = WM_APP + 100;
constexpr UINT Refresh = 1;
constexpr UINT Quit = 2;
constexpr UINT Open = 3;
constexpr UINT RetryIcon = 1;
constexpr UINT WaitForPanel = 2;
const UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

NOTIFYICONDATAW icon{};
HPOWERNOTIFY batteryEvents = nullptr;
charge::State state;
HANDLE panelProcess = nullptr;
HWND panel = nullptr;
int pending = 0;

void refresh(bool readDevice = true) {
    if (readDevice) state = charge::readState();
    const Battery battery(state);
    auto text = L"电量 " + battery.percent + L"  ·  " + limitText(state) + L"\n" + battery.status;
    if (text != icon.szTip) {
        wcscpy_s(icon.szTip, text.c_str());
        Shell_NotifyIconW(NIM_MODIFY, &icon);
    }
}

void addIcon(HWND window) {
    if (!Shell_NotifyIconW(NIM_ADD, &icon)) {
        // Explorer may still be starting. Only retry while the icon is missing.
        SetTimer(window, RetryIcon, 2000, nullptr);
        return;
    }
    KillTimer(window, RetryIcon);
    icon.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &icon);
}

bool panelRunning() {
    if (!panelProcess) return false;
    if (WaitForSingleObject(panelProcess, 0) == WAIT_TIMEOUT) return true;
    CloseHandle(panelProcess);
    panelProcess = nullptr;
    panel = nullptr;
    return false;
}

void activatePanel() {
    if (!panel) return;
    SetForegroundWindow(panel);
    if (pending) PostMessageW(panel, SelectLimit, pending, 0);
    pending = 0;
}

void requestPanel() {
    // A simultaneous logon launch may own the mutex before its tray window exists.
    for (int attempt = 0; attempt < 20; ++attempt) {
        if (HWND existing = FindWindowW(TrayClass, nullptr)) {
            DWORD pid = 0;
            GetWindowThreadProcessId(existing, &pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(existing, ShowPanel, 0, 0);
            return;
        }
        Sleep(50);
    }
}

void openPanel(int selection = 0) {
    pending = selection;
    if (panelRunning()) {
        activatePanel();
        return;
    }

    const auto path = executablePath();
    STARTUPINFOW start{};
    start.cb = sizeof(start);
    PROCESS_INFORMATION process{};
    wchar_t command[] = L"ChargeLimit.exe --panel";
    if (path.empty() ||
        !CreateProcessW(path.c_str(), command, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &process)) {
        MessageBoxW(nullptr, L"无法打开充电设置面板", Title, MB_ICONERROR);
        return;
    }
    panelProcess = process.hProcess;
    CloseHandle(process.hThread);
    AllowSetForegroundWindow(process.dwProcessId);
}

void showMenu(HWND window, POINT point) {
    refresh();
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    const auto status = L"电量 " + Battery(state).percent + L"   ·   " + limitText(state);
    AppendMenuW(menu, MF_GRAYED, 0, status.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    for (int percent : charge::choices) {
        const auto label = std::to_wstring(percent) + (percent == 100 ? L"%（取消限充）" : L"%");
        UINT flags = state.limit < 0 ? MF_GRAYED : MF_STRING;
        if (state.selected() == percent) flags |= MF_CHECKED;
        AppendMenuW(menu, flags, percent, label.c_str());
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, Open, L"打开面板");
    AppendMenuW(menu, MF_STRING, Refresh, L"刷新状态");
    AppendMenuW(menu, MF_STRING, Quit, L"退出");

    if (point.x == -1 && point.y == -1) GetCursorPos(&point);
    SetForegroundWindow(window);
    const int id = TrackPopupMenuEx(menu, TPM_RIGHTALIGN | TPM_BOTTOMALIGN | TPM_RETURNCMD |
                                    TPM_RIGHTBUTTON, point.x, point.y, window, nullptr);
    DestroyMenu(menu);
    PostMessageW(window, WM_NULL, 0, 0);
    if (id == Refresh) {
        if (panelRunning() && panel) PostMessageW(panel, SelectLimit, 0, 0);
        else refresh();
    } else if (id == Quit) {
        PostMessageW(window, WM_CLOSE, 0, 0);
    } else if (id == Open || id >= 50) {
        openPanel(id == Open ? 0 : id);
    }
}

LRESULT CALLBACK trayProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == taskbarCreated && taskbarCreated != 0) {
        addIcon(window);
        return 0;
    }
    switch (message) {
    case WM_CREATE:
        icon.cbSize = sizeof(icon);
        icon.hWnd = window;
        icon.uID = 1;
        icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
        icon.uCallbackMessage = TrayEvent;
        icon.hIcon = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1),
            IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
        addIcon(window);
        refresh();
        batteryEvents = RegisterPowerSettingNotification(window, &GUID_BATTERY_PERCENTAGE_REMAINING,
                                                         DEVICE_NOTIFY_WINDOW_HANDLE);
        return 0;
    case WM_TIMER:
        if (wparam == RetryIcon) addIcon(window);
        if (wparam == WaitForPanel) {
            if (!panelRunning()) DestroyWindow(window);
            else if (panel) PostMessageW(panel, WM_CLOSE, 0, 0);
        }
        return 0;
    case TrayEvent:
        switch (LOWORD(lparam)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
            openPanel();
            break;
        case WM_CONTEXTMENU:
            showMenu(window, {GET_X_LPARAM(wparam), GET_Y_LPARAM(wparam)});
            break;
        }
        return 0;
    case ShowPanel:
        openPanel();
        return 0;
    case PanelReady: {
        const auto child = reinterpret_cast<HWND>(wparam);
        DWORD childPid = 0;
        GetWindowThreadProcessId(child, &childPid);
        if (panelRunning() && childPid == GetProcessId(panelProcess)) {
            panel = child;
            activatePanel();
        }
        return 0;
    }
    case RefreshTray:
        refresh();
        return 0;
    case WM_POWERBROADCAST:
        if (wparam == PBT_APMPOWERSTATUSCHANGE || wparam == PBT_POWERSETTINGCHANGE ||
            wparam == PBT_APMRESUMEAUTOMATIC) {
            refresh(wparam == PBT_APMRESUMEAUTOMATIC);
            if (panelRunning() && panel) PostMessageW(panel, PowerChanged, wparam, 0);
        }
        return TRUE;
    case WM_CLOSE:
        if (panelRunning()) {
            if (panel) PostMessageW(panel, WM_CLOSE, 0, 0);
            // Let the panel finish any in-flight EC restore before exiting.
            SetTimer(window, WaitForPanel, 200, nullptr);
            return 0;
        }
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        if (batteryEvents) UnregisterPowerSettingNotification(batteryEvents);
        Shell_NotifyIconW(NIM_DELETE, &icon);
        if (panelProcess) CloseHandle(panelProcess);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    const wchar_t* args = __argc == 2 ? __wargv[1] : L"";
    if (wcscmp(args, L"--panel") == 0) {
        HWND existing = FindWindowW(TrayClass, nullptr);
        if (!existing) return 1;
        HANDLE lock = CreateMutexW(nullptr, FALSE, L"Local\\Mechrevo.ChargeLimit.Panel");
        if (!lock) return 1;
        const int result = GetLastError() == ERROR_ALREADY_EXISTS ? 0 : runPanel(existing);
        CloseHandle(lock);
        return result;
    }
    const bool trayOnly = wcscmp(args, L"--tray") == 0;
    HANDLE lock = CreateMutexW(nullptr, FALSE, L"Local\\Mechrevo.ChargeLimit.Tray");
    if (!lock) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(lock);
        if (!trayOnly) requestPanel();
        return 0;
    }
    WNDCLASSW cls{};
    cls.hInstance = instance;
    cls.lpszClassName = TrayClass;
    cls.lpfnWndProc = trayProc;
    if (!RegisterClassW(&cls)) return 1;
    HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, TrayClass, Title, WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    if (!trayOnly) openPanel();
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    CloseHandle(lock);
    return 0;
}
