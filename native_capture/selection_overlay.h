#pragma once

#include <windows.h>

namespace native_capture {

bool SelectMonitorRegion(const RECT& monitorBounds, UINT previewWidth, UINT previewHeight, const BYTE* previewBgra, RECT* region);

}  // namespace native_capture
