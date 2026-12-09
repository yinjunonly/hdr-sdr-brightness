#include "session_bootstrap_contract.h"

#include <cwchar>

namespace session_bootstrap_contract {

const wchar_t kTaskName[] = L"HdrSdrBrightnessSessionConnected";
const wchar_t kTaskClassIdText[] = L"10692D22-0705-460D-8168-6AA96E947C8D";

Command ClassifyArgument(const wchar_t* argument) {
    if (!argument) return CommandInvalid;
    if (_wcsicmp(argument, L"--register") == 0) return CommandRegister;
    if (_wcsicmp(argument, L"--unregister") == 0) return CommandUnregister;
    if (_wcsicmp(argument, L"--status") == 0) return CommandStatus;
    if (_wcsicmp(argument, L"--background-task-server") == 0) {
        return CommandBackgroundTaskServer;
    }
    return CommandInvalid;
}

bool IsSupportedWindowsBuild(unsigned long buildNumber) {
    return buildNumber >= 19041;
}

ReconcileAction RegistrationAction(bool shouldBeRegistered, bool isRegistered) {
    if (shouldBeRegistered == isRegistered) return ActionNone;
    return shouldBeRegistered ? ActionRegister : ActionUnregister;
}

}  // namespace session_bootstrap_contract
