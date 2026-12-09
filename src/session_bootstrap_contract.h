#pragma once

namespace session_bootstrap_contract {

extern const wchar_t kTaskName[];
extern const wchar_t kTaskClassIdText[];

enum Command {
    CommandInvalid = 0,
    CommandRegister,
    CommandUnregister,
    CommandStatus,
    CommandBackgroundTaskServer
};

enum ReconcileAction {
    ActionNone = 0,
    ActionRegister,
    ActionUnregister
};

Command ClassifyArgument(const wchar_t* argument);
bool IsSupportedWindowsBuild(unsigned long buildNumber);
ReconcileAction RegistrationAction(bool shouldBeRegistered, bool isRegistered);

}  // namespace session_bootstrap_contract
