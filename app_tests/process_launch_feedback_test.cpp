#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <string>

namespace {

DWORD startupFlags = 0;
DWORD creationFlags = 0;
WORD showWindow = 0;
BOOL inheritHandles = TRUE;
std::wstring launchedCommand;
std::wstring workingDirectory;
bool failCreation = false;
HANDLE childProcess = nullptr;
HANDLE childThread = nullptr;
int failures = 0;

BOOL WINAPI RecordCreateProcessW(LPCWSTR, LPWSTR command, LPSECURITY_ATTRIBUTES,
                               LPSECURITY_ATTRIBUTES, BOOL inherit, DWORD flags,
                               LPVOID, LPCWSTR directory, LPSTARTUPINFOW startup,
                               LPPROCESS_INFORMATION process) {
    startupFlags = startup->dwFlags;
    showWindow = startup->wShowWindow;
    creationFlags = flags;
    inheritHandles = inherit;
    launchedCommand = command;
    workingDirectory = directory ? directory : L"";
    if (failCreation) return FALSE;
    childProcess = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    childThread = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    process->hProcess = childProcess;
    process->hThread = childThread;
    return childProcess && childThread;
}

void Check(bool condition, const char* message) {
    if (condition) return;
    std::fprintf(stderr, "FAIL: %s\n", message);
    ++failures;
}

bool IsClosed(HANDLE handle) {
    DWORD flags = 0;
    return !GetHandleInformation(handle, &flags) && GetLastError() == ERROR_INVALID_HANDLE;
}

}

// Exercise the real launcher bodies while observing their Windows API boundary.
// No child process or interactive capture is started by this test.
#define CreateProcessW RecordCreateProcessW
#include "../src/process_util.cpp"
#undef CreateProcessW

int main() {
    const std::wstring command = L"\"C:\\test path\\editor.exe\" --select";
    const std::wstring directory = L"C:\\test path";

    Check(LaunchDetached(command, directory), "visible launch should succeed");
    Check((startupFlags & STARTF_FORCEOFFFEEDBACK) != 0,
          "visible editor launch must suppress Windows startup busy cursor");
    Check((startupFlags & STARTF_FORCEONFEEDBACK) == 0,
          "visible editor launch must not force startup feedback");
    Check((startupFlags & STARTF_USESHOWWINDOW) == 0,
          "visible editor must retain its normal window visibility");
    Check(creationFlags == 0, "visible launch must retain normal creation flags");
    Check(!inheritHandles, "visible launch must not inherit handles");
    Check(launchedCommand == command && workingDirectory == directory,
          "visible launch must preserve command and working directory");
    Check(IsClosed(childProcess) && IsClosed(childThread),
          "visible launch must close both child handles");

    Check(LaunchDetachedHidden(command, directory), "hidden launch should succeed");
    Check((startupFlags & STARTF_FORCEOFFFEEDBACK) != 0,
          "hidden warmup must suppress Windows startup busy cursor");
    Check((startupFlags & STARTF_USESHOWWINDOW) != 0 && showWindow == SW_HIDE,
          "hidden warmup must preserve hidden startup state");
    Check(creationFlags == CREATE_NO_WINDOW,
          "hidden warmup must retain console suppression");
    Check(!inheritHandles, "hidden launch must not inherit handles");
    Check(launchedCommand == command && workingDirectory == directory,
          "hidden launch must preserve command and working directory");
    Check(IsClosed(childProcess) && IsClosed(childThread),
          "hidden launch must close both child handles");

    failCreation = true;
    Check(!LaunchDetached(command, L""), "visible creation failure must propagate");
    Check(workingDirectory.empty(), "empty working directory must stay empty");
    Check(!LaunchDetachedHidden(command, L""), "hidden creation failure must propagate");

    if (failures) return 1;
    std::puts("PASS: detached capture/editor launch suppresses startup feedback and preserves launch behavior.");
    return 0;
}
