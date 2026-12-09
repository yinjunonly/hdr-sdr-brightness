#include <cstdio>

#include "session_brightness_policy.h"

namespace {

bool Expect(bool condition, const char* message) {
    if (condition) return true;
    std::fprintf(stderr, "FAIL: %s\n", message);
    return false;
}

session_brightness_policy::StoredSettings ReadySettings() {
    session_brightness_policy::StoredSettings settings = {};
    settings.startupEnabled = true;
    settings.initialized = true;
    settings.hasDay = true;
    settings.dayBrightness = 65;
    settings.hasNight = true;
    settings.nightBrightness = 18;
    return settings;
}

}  // namespace

int main() {
    using session_brightness_policy::Decision;
    using session_brightness_policy::Evaluate;
    using session_brightness_policy::StoredSettings;

    {
        StoredSettings settings = ReadySettings();
        settings.startupEnabled = false;
        Decision result = Evaluate(settings, false, true, 20);
        if (!Expect(!result.shouldApply, "disabled startup must be a no-op")) return 1;
    }
    {
        StoredSettings settings = ReadySettings();
        settings.initialized = false;
        Decision result = Evaluate(settings, false, true, 20);
        if (!Expect(!result.shouldApply, "uninitialized brightness must be a no-op")) return 1;
    }
    {
        StoredSettings settings = ReadySettings();
        settings.hasNight = false;
        Decision result = Evaluate(settings, true, true, 20);
        if (!Expect(!result.shouldApply, "a missing selected value must be a no-op")) return 1;
    }
    {
        StoredSettings settings = ReadySettings();
        Decision day = Evaluate(settings, false, true, 20);
        Decision night = Evaluate(settings, true, true, 20);
        if (!Expect(day.shouldApply && day.targetBrightness == 65,
                    "day mode must select the day brightness")) return 1;
        if (!Expect(night.shouldApply && night.targetBrightness == 18,
                    "night mode must select the night brightness")) return 1;
    }
    {
        StoredSettings settings = ReadySettings();
        settings.dayBrightness = 150;
        Decision result = Evaluate(settings, false, false, 0);
        if (!Expect(result.shouldApply && result.targetBrightness == 100,
                    "stored brightness must be clamped")) return 1;
    }
    {
        StoredSettings settings = ReadySettings();
        Decision result = Evaluate(settings, false, true, 65);
        if (!Expect(!result.shouldApply && result.targetBrightness == 65,
                    "an already matching brightness must be a no-op")) return 1;
    }

    std::puts("PASS: SessionConnected brightness policy.");
    return 0;
}
