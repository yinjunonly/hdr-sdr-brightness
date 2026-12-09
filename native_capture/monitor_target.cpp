#include "monitor_target.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>
namespace native_capture {
namespace {
struct Search { const std::wstring* name; HMONITOR monitor = nullptr; };
BOOL CALLBACK FindMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM parameter) {
    auto* search = reinterpret_cast<Search*>(parameter);
    MONITORINFOEXW info{}; info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info) && _wcsicmp(info.szDevice, search->name->c_str()) == 0) {
        search->monitor = monitor; return FALSE;
    }
    return TRUE;
}
template <typename Function>
Function LoadFunction(HMODULE module, const char* name) {
    FARPROC address = GetProcAddress(module, name);
    Function result = nullptr;
    static_assert(sizeof(result) == sizeof(address), "Windows function pointer size");
    std::memcpy(&result, &address, sizeof(result));
    return result;
}
bool ReadColorContext(MonitorTarget* target) {
    HMODULE user = GetModuleHandleW(L"user32.dll");
    auto sizes = LoadFunction<decltype(&GetDisplayConfigBufferSizes)>(user, "GetDisplayConfigBufferSizes");
    auto query = LoadFunction<decltype(&QueryDisplayConfig)>(user, "QueryDisplayConfig");
    auto info = LoadFunction<decltype(&DisplayConfigGetDeviceInfo)>(user, "DisplayConfigGetDeviceInfo");
    if (!sizes || !query || !info) return false;
    for (int attempt = 0; attempt < 3; ++attempt) {
        UINT32 pathCount = 0, modeCount = 0;
        if (sizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) return false;
        std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
        std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
        LONG result = query(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr);
        if (result == ERROR_INSUFFICIENT_BUFFER) continue;
        if (result != ERROR_SUCCESS) return false;
        bool found = false;
        for (UINT32 i = 0; i < pathCount; ++i) {
            const auto& path = paths[i];
            DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
            source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source), path.sourceInfo.adapterId, path.sourceInfo.id};
            if (info(&source.header) != ERROR_SUCCESS || _wcsicmp(source.viewGdiDeviceName, target->deviceName.c_str()) != 0) continue;
            // New Windows can enable ACM for SDR/WCG too; prefer the explicit active mode.
            struct AdvancedColorInfo2 {
                DISPLAYCONFIG_DEVICE_INFO_HEADER header;
                UINT32 value, colorEncoding, bitsPerColorChannel, activeColorMode;
            } color2{};
            color2.header = {static_cast<DISPLAYCONFIG_DEVICE_INFO_TYPE>(15), sizeof(color2), path.targetInfo.adapterId, path.targetInfo.id};
            bool modernColor = info(&color2.header) == ERROR_SUCCESS;
            DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO color{};
            color.header = {DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO, sizeof(color), path.targetInfo.adapterId, path.targetInfo.id};
            if (!modernColor && info(&color.header) != ERROR_SUCCESS) return false;
            bool hdr = modernColor ? color2.activeColorMode == 2 : color.advancedColorEnabled != 0;
            float white = 1.0f;
            if (hdr) {
                DISPLAYCONFIG_SDR_WHITE_LEVEL level{};
                level.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL, sizeof(level), path.targetInfo.adapterId, path.targetInfo.id};
                white = info(&level.header) == ERROR_SUCCESS && level.SDRWhiteLevel != 0
                    ? std::clamp(level.SDRWhiteLevel / 1000.0f, .1f, 10.0f) : 0.f;
            }
            // A cloned GDI source with conflicting output color states is ambiguous.
            if (found && (target->hdr != hdr || target->sdrWhite != white)) return false;
            target->hdr = hdr; target->sdrWhite = white; found = true;
        }
        return found;
    }
    return false;
}
}
bool ResolveMonitorTarget(const std::wstring& deviceName, MonitorTarget* target) {
    if (!target) return false;
    *target = {};
    if (deviceName.empty()) {
        POINT cursor{};
        if (!GetCursorPos(&cursor)) return false;
        target->monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONULL);
    } else {
        Search search{&deviceName};
        EnumDisplayMonitors(nullptr, nullptr, FindMonitor, reinterpret_cast<LPARAM>(&search));
        target->monitor = search.monitor;
    }
    MONITORINFOEXW monitor{}; monitor.cbSize = sizeof(monitor);
    if (!target->monitor || !GetMonitorInfoW(target->monitor, &monitor)) return false;
    target->deviceName = monitor.szDevice; target->bounds = monitor.rcMonitor;
    if (!ReadColorContext(target)) {
        // Keep the original FP16 path if color APIs are unavailable; never change identity.
        target->hdr = true; target->sdrWhite = 0.f;
        std::fprintf(stderr, "Target color context unavailable; using legacy FP16 mapping.\n");
    }
    return true;
}
bool SameMonitorTarget(const MonitorTarget& left, const MonitorTarget& right) {
    return left.monitor == right.monitor && _wcsicmp(left.deviceName.c_str(), right.deviceName.c_str()) == 0 &&
        EqualRect(&left.bounds, &right.bounds) && left.hdr == right.hdr && left.sdrWhite == right.sdrWhite;
}
}
