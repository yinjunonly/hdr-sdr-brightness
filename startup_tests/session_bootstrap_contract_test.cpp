#include <cstdio>
#include <cwchar>

#include "session_bootstrap_contract.h"

namespace {

bool Expect(bool condition, const char* message) {
    if (condition) return true;
    std::fprintf(stderr, "FAIL: %s\n", message);
    return false;
}

}  // namespace

int main() {
    using namespace session_bootstrap_contract;

    if (!Expect(ClassifyArgument(L"--register") == CommandRegister,
                "--register must select registration")) return 1;
    if (!Expect(ClassifyArgument(L"--unregister") == CommandUnregister,
                "--unregister must select unregistration")) return 1;
    if (!Expect(ClassifyArgument(L"--status") == CommandStatus,
                "--status must select status")) return 1;
    if (!Expect(ClassifyArgument(L"--background-task-server") == CommandBackgroundTaskServer,
                "COM activation argument must select server mode")) return 1;
    if (!Expect(ClassifyArgument(L"--unknown") == CommandInvalid,
                "unknown arguments must be rejected")) return 1;

    if (!Expect(!IsSupportedWindowsBuild(18363) && IsSupportedWindowsBuild(19041),
                "Win32 COM background tasks require Windows build 19041")) return 1;
    if (!Expect(std::wcscmp(kTaskName, L"HdrSdrBrightnessSessionConnected") == 0,
                "background task name must remain stable")) return 1;
    if (!Expect(std::wcscmp(kTaskClassIdText,
                            L"10692D22-0705-460D-8168-6AA96E947C8D") == 0,
                "background task CLSID must match the manifest")) return 1;

    if (!Expect(RegistrationAction(false, false) == ActionNone,
                "disabled and absent registration requires no work")) return 1;
    if (!Expect(RegistrationAction(false, true) == ActionUnregister,
                "disabled startup must remove a stale registration")) return 1;
    if (!Expect(RegistrationAction(true, false) == ActionRegister,
                "enabled startup must add a missing registration")) return 1;
    if (!Expect(RegistrationAction(true, true) == ActionNone,
                "enabled and registered state requires no work")) return 1;

    std::puts("PASS: SessionConnected bootstrap contract.");
    return 0;
}
