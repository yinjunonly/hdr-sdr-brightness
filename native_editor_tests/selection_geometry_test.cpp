#include "../native_editor/selection_geometry.h"
#include <cstdio>
#include <initializer_list>
int main() {
    // Physical rects at mixed 100/150/200 percent scales, left/right/above primary.
    for (const auto& rect : {RECT{-3840, -300, 0, 1860}, RECT{3440, 0, 6000, 1440},
                             RECT{0, -2160, 3840, 0}}) {
        if (!editor::SelectionGeometryMatches(rect, rect.right - rect.left, rect.bottom - rect.top)) return 1;
        if (editor::SelectionGeometryMatches(rect, (rect.right - rect.left) / 2, (rect.bottom - rect.top) / 2)) return 2;
    }
    if (editor::SelectionGeometryMatches(RECT{0, 0, 0, 0}, 0, 0)) return 3;
    std::puts("PASS: physical selection geometry handles signed origins and rejects scaled/stale dimensions.");
}
