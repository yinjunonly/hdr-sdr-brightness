#include "../native_editor/editor_options.h"
#include <cstdio>
int main(int argc, char**) {
    editor::EditorOptions options;
    std::wstring error;
    bool parsed = editor::ParseEditorOptions(&options, &error);
    if (!parsed) return 2;
    if (argc == 5 && options.targetDeviceName != L"\\\\.\\DISPLAY2") return 3;
    std::puts("PASS: editor monitor option parses while legacy invocation remains valid.");
    return 0;
}
