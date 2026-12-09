#pragma once

namespace session_brightness_runner {

enum Result {
    ResultApplied = 0,
    ResultNoOp = 1,
    ResultMainAppRunning = 2,
    ResultDisplayUnavailable = 3,
    ResultApplyFailed = 4
};

Result Run();

}  // namespace session_brightness_runner
