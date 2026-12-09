#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601

#include "session_brightness_runner.h"

#include <windows.h>

#include "display_brightness.h"
#include "night_mode.h"
#include "registry_util.h"
#include "session_brightness_policy.h"

namespace session_brightness_runner {
namespace {

const wchar_t kConfigKey[] = L"Software\\OledHdrSdrSync";
const wchar_t kMainAppMutex[] = L"Local\\OledHdrSdrSyncMutex";
const DWORD kMaximumApplyMs = 2500;
const DWORD kTransitionDelayMs = 45;
const UINT32 kTransitionStepLevel = 50;

bool IsMainApplicationRunning() {
    HANDLE mutex = OpenMutexW(SYNCHRONIZE, FALSE, kMainAppMutex);
    if (!mutex) return false;
    CloseHandle(mutex);
    return true;
}

int ClampDword(DWORD value, int minimum, int maximum) {
    int converted = static_cast<int>(value);
    if (converted < minimum) return minimum;
    if (converted > maximum) return maximum;
    return converted;
}

bool ReadSettings(session_brightness_policy::StoredSettings* settings,
                  night_mode::Schedule* schedule) {
    if (!settings || !schedule) return false;
    *settings = session_brightness_policy::StoredSettings();
    *schedule = night_mode::Schedule{true, 18, 0, 8, 0};

    DWORD value = 0;
    settings->startupEnabled =
        ReadDwordValue(HKEY_CURRENT_USER, kConfigKey, L"StartWithWindows", &value) && value != 0;
    settings->initialized =
        ReadDwordValue(HKEY_CURRENT_USER, kConfigKey, L"BrightnessDefaultsInitialized", &value) &&
        value != 0;

    settings->hasDay = ReadDwordValue(HKEY_CURRENT_USER, kConfigKey, L"DayBrightness", &value);
    settings->dayBrightness = settings->hasDay ? ClampDword(value, 0, 100) : 0;
    settings->hasNight = ReadDwordValue(HKEY_CURRENT_USER, kConfigKey, L"NightBrightness", &value);
    settings->nightBrightness = settings->hasNight ? ClampDword(value, 0, 100) : 0;

    if (ReadDwordValue(HKEY_CURRENT_USER, kConfigKey, L"FollowNightLight", &value)) {
        schedule->followWindowsNightLight = value != 0;
    }
    if (ReadDwordValue(HKEY_CURRENT_USER, kConfigKey, L"NightStartHour", &value)) {
        schedule->nightStartHour = ClampDword(value, 0, 23);
    }
    if (ReadDwordValue(HKEY_CURRENT_USER, kConfigKey, L"NightStartMinute", &value)) {
        schedule->nightStartMinute = ClampDword(value, 0, 59);
    }
    if (ReadDwordValue(HKEY_CURRENT_USER, kConfigKey, L"DayStartHour", &value)) {
        schedule->dayStartHour = ClampDword(value, 0, 23);
    }
    if (ReadDwordValue(HKEY_CURRENT_USER, kConfigKey, L"DayStartMinute", &value)) {
        schedule->dayStartMinute = ClampDword(value, 0, 59);
    }
    return true;
}

}  // namespace

Result Run() {
    if (IsMainApplicationRunning()) return ResultMainAppRunning;

    session_brightness_policy::StoredSettings settings = {};
    night_mode::Schedule schedule = {};
    if (!ReadSettings(&settings, &schedule)) return ResultNoOp;

    int currentBrightness = 0;
    bool hasCurrentBrightness = ReadCurrentSdrBrightness(&currentBrightness);
    night_mode::Decision night = night_mode::Decide(schedule);
    session_brightness_policy::Decision decision = session_brightness_policy::Evaluate(
        settings, night.night, hasCurrentBrightness, currentBrightness);
    if (!decision.shouldApply) return ResultNoOp;

    UINT32 targetLevel = BrightnessPercentToSdrLevel(decision.targetBrightness);
    UINT32 currentLevel = BrightnessPercentToSdrLevel(
        hasCurrentBrightness ? currentBrightness : decision.targetBrightness);
    DWORD started = GetTickCount();
    ApplyResult applied;

    do {
        applied = ApplySdrLevelStep(targetLevel, true, currentLevel, kTransitionStepLevel);
        if (!applied.ok) return ResultApplyFailed;
        currentLevel = applied.appliedLevel;
        if (applied.complete) return ResultApplied;
        Sleep(kTransitionDelayMs);
    } while (GetTickCount() - started < kMaximumApplyMs);

    applied = ApplySdrLevelStep(targetLevel, false, currentLevel, kTransitionStepLevel);
    if (!applied.ok) return ResultApplyFailed;
    return applied.complete ? ResultApplied : ResultDisplayUnavailable;
}

}  // namespace session_brightness_runner
