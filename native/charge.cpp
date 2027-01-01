#include "charge.h"

namespace charge {
namespace {

constexpr DWORD ReadEc = 0x9C40A488;
constexpr DWORD WriteEc = 0x9C40A48C;
constexpr DWORD Limit = 0x07B9;
constexpr DWORD Gate = 0x0742;
constexpr DWORD Platform = 0x07C3;
constexpr DWORD RomId = 0x0770;

class Device {
    HANDLE handle = INVALID_HANDLE_VALUE;

public:
    Device() {
        const wchar_t* paths[] = {LR"(\\.\ACPIDriver)", LR"(\\.\ACPIH)"};
        for (auto path : paths) {
            handle = CreateFileW(path, GENERIC_READ | GENERIC_WRITE,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                 OPEN_EXISTING, 0, nullptr);
            if (handle != INVALID_HANDLE_VALUE) break;
        }
    }

    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    ~Device() {
        if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle);
    }

    bool read(DWORD address, BYTE& value) const {
        DWORD result = 0, bytes = 0;
        if (handle == INVALID_HANDLE_VALUE ||
            !DeviceIoControl(handle, ReadEc, &address, sizeof(address),
                             &result, sizeof(result), &bytes, nullptr) || bytes == 0) {
            return false;
        }
        value = static_cast<BYTE>(result);
        return true;
    }

    bool write(DWORD address, DWORD value) const {
        DWORD input[] = {address, value};
        DWORD result = 0, bytes = 0;
        return DeviceIoControl(handle, WriteEc, input, sizeof(input),
                               &result, sizeof(result), &bytes, nullptr) != FALSE;
    }

    State snapshot() const {
        State state;
        BYTE limit, gate;
        if (!read(Limit, limit) || !read(Gate, gate) ||
            !read(Platform, state.platform) || !read(RomId, state.romId) ||
            (limit & 0x7f) > 100 || gate == 0xff || state.platform == 0xff) {
            return {};
        }
        state.limit = limit & 0x7f;  // Bit 7 is the firmware's REACHED flag.
        state.active = (gate & 4) != 0;
        return state;
    }
};

// See docs/FINDINGS.md §4. Never leave the temporary platform value in
// place on an I/O error, even if the first write reported failure.
const wchar_t* triggerStorage(const Device& device, BYTE original) {
    if (original == 4 || original == 5) return nullptr;
    const bool triggered = device.write(Platform, 4);
    if (triggered) Sleep(2500);

    for (int attempt = 0; attempt < 2; ++attempt) {
        device.write(Platform, original);
        Sleep(attempt == 0 ? 300 : 500);
        BYTE restored;
        if (device.read(Platform, restored) && restored == original) {
            return triggered ? nullptr : L"固件保存失败，请刷新检查上限";
        }
    }
    return L"平台值 0x07C3 恢复异常，请检查设备";
}

}  // namespace

State readState() {
    return Device().snapshot();
}

const wchar_t* apply(int percent, const State& expected) {
    if (percent < 50 || percent > 100 || percent % 10 != 0) return L"无效的充电上限";
    Device device;
    const State before = device.snapshot();
    if (before.limit < 0) return L"无法读取 EC，请检查驱动";
    if (before.limit != expected.limit || before.active != expected.active ||
        before.platform != expected.platform || before.romId != expected.romId) {
        return L"设备状态已变化，请重新选择";
    }
    if (before.selected() == percent) return nullptr;

    // Clearing also requires a storage cycle, or charging can stay blocked.
    const int target = percent == 100 ? 0 : percent;
    BYTE live;
    if (!device.write(Limit, target) || !device.read(Limit, live) || (live & 0x7f) != target) {
        return L"写入失败，请刷新检查上限";
    }
    if (auto error = triggerStorage(device, before.platform)) return error;

    Sleep(7000);  // The controller updates the gate asynchronously.
    const State after = device.snapshot();
    if (after.limit != target || after.active != (target != 0)) {
        return L"未确认设置生效，请刷新检查";
    }
    return nullptr;
}

}  // namespace charge
