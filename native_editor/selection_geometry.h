#pragma once
#include <windows.h>
namespace editor {
// Per-monitor-v2 uses physical pixels: never divide the origin or image by DPI.
inline bool SelectionGeometryMatches(const RECT& monitor, unsigned width, unsigned height) {
    return monitor.right > monitor.left && monitor.bottom > monitor.top &&
        static_cast<unsigned>(monitor.right - monitor.left) == width &&
        static_cast<unsigned>(monitor.bottom - monitor.top) == height;
}
}  // namespace editor
