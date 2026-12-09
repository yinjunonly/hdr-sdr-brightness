#pragma once
#include <windows.h>
#include <string>
namespace native_capture {
struct MonitorTarget {
    HMONITOR monitor = nullptr;
    std::wstring deviceName;
    RECT bounds{};
    bool hdr = false;
    float sdrWhite = 0.0f; // Zero means use the compatible caller/default white level.
};
// An explicit missing device is an error; only an empty name samples the cursor.
bool ResolveMonitorTarget(const std::wstring& deviceName, MonitorTarget* target);
bool SameMonitorTarget(const MonitorTarget& left, const MonitorTarget& right);
}
