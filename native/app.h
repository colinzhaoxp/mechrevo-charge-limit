#pragma once

#include "charge.h"
#include <string>

inline constexpr wchar_t TrayClass[] = L"Mechrevo.ChargeLimit.Tray";
inline constexpr wchar_t Title[] = L"电池充电上限";
inline constexpr UINT ShowPanel = WM_APP + 101;
inline constexpr UINT PanelReady = WM_APP + 102;
inline constexpr UINT RefreshTray = WM_APP + 103;
inline constexpr UINT SelectLimit = WM_APP + 104;
inline constexpr UINT PowerChanged = WM_APP + 105;

int runPanel(HWND tray);

inline std::wstring executablePath() {
    wchar_t path[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return {};
    return {path, length};
}

struct Battery {
    std::wstring percent = L"—";
    std::wstring status = L"电源状态未知";
    int level = -1;

    explicit Battery(const charge::State& state) {
        SYSTEM_POWER_STATUS power{};
        if (!GetSystemPowerStatus(&power)) return;
        if (power.BatteryLifePercent <= 100) {
            level = power.BatteryLifePercent;
            percent = std::to_wstring(level) + L"%";
        }
        if (power.ACLineStatus == 0) {
            status = L"正在使用电池";
        } else if (power.ACLineStatus == 1) {
            if (power.BatteryFlag == 255) status = L"已接通电源";
            else if (power.BatteryFlag & 8) status = L"正在充电";
            else if (level == 100) status = L"已充满";
            else if (state.active && state.limit > 0 && level >= state.limit)
                status = L"已达上限，停止充电";
            else status = L"已接通电源，未充电";
        }
    }
};

inline std::wstring limitText(const charge::State& state) {
    if (state.limit < 0) return L"无法读取充电上限";
    if (state.limit == 0) return L"未限制充电";
    if (!state.active) return L"限充未生效";
    return L"当前上限 " + std::to_wstring(state.limit) + L"%";
}
